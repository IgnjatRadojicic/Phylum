
// Include
#include "main.h"
#include "hostchanges.h"
#include "launcherorder.h"
#include "crashreport.h"
#include "scheduler.h"
#include "version.h"

#include "sporenet/instance.h"
#include "sporenet/user.h"

#include "http/uri.h"
#include "qos/port.h"

#include "game/botsweep.h"
#include "game/packetcheck.h"
#include "game/config.h"
#include "game/gamemanager.h"
#include "game/instance.h"
#include "game/noun.h"
#include "game/lua.h"
#include "game/scriptcheck.h"

#include "blaze/component/gamemanagercomponent.h"
#include "blaze/component/messagingcomponent.h"
#include "blaze/onlineclients.h"

#include "utils/functions.h"
#include "utils/net.h"

#include "installer.h"

#include <boost/system/system_error.hpp>

#include <iostream>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <string>
#include <algorithm>
#include <cctype>

/*

127.0.0.1 321915-prodmydb007.spore.rspc-iad.ea.com
127.0.0.1 beta-sn.darkspore.ea.com

*/

// Application
Application* Application::sApplication = nullptr;

bool Application::sVerboseTimestamps = false;
bool Application::sCheckScripts = false;
std::string Application::sCheckPart;
bool Application::sCheckHeroes = false;
std::string Application::sHeroFilter;
std::string Application::sItemHero;
std::optional<std::pair<size_t, size_t>> Application::sBotShare;
std::optional<std::pair<size_t, size_t>> Application::sLevelsAtOnce;
std::optional<std::pair<size_t, size_t>> Application::sBrokenPackets;

std::string Application::darksporeInstallPath = "../..";
std::string Application::darksporeInstallVersion = "5.3.0.127";

Application::Application() : mIoService(), mSignals(mIoService, SIGINT, SIGTERM) {
	mSignals.async_wait([&](auto, auto) { mIoService.stop(); });
}

Application& Application::InitApp(int argc, char* argv[]) {
	if (!sApplication) {
		std::optional<LauncherPipe> launcher;
        for (int i = 1; i < argc; i++) {
            if (strcmp(argv[i], "--timestamps") == 0 ||
                strcmp(argv[i], "-ts") == 0) {
                sVerboseTimestamps = true;
            } else if (strcmp(argv[i], "--version") == 0 ||
                strcmp(argv[i], "-v") == 0) {
                std::cout << RECAP_VERSION_STRING << std::endl;
                exit(0);
            } else if (strcmp(argv[i], "--check-scripts") == 0) {
                sCheckScripts = true;
                // An optional part runs only that one.
                if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                    sCheckPart = argv[++i];
                }
            } else if (strcmp(argv[i], "--check-heroes") == 0) {
                sCheckHeroes = true;
                // An optional name part runs only the hero classes that have it.
                if (i + 1 < argc && strncmp(argv[i + 1], "--", 2) != 0) {
                    sHeroFilter = argv[++i];
                }
            } else if (strcmp(argv[i], "--check-items") == 0 && i + 1 < argc) {
                sItemHero = argv[++i];
            } else if (strcmp(argv[i], "--check-bots") == 0) {
                size_t share = 0, of = 1;
                if (i + 1 < argc && std::sscanf(argv[i + 1], "%zu/%zu", &share, &of) == 2) {
                    i++;
                }
                sBotShare.emplace(share, std::max<size_t>(of, 1));
            } else if (strcmp(argv[i], "--check-levels") == 0) {
                sLevelsAtOnce.emplace(4, 0);
                if (i + 1 < argc && std::sscanf(argv[i + 1], "%zu/%zu", &sLevelsAtOnce->first, &sLevelsAtOnce->second) >= 1) {
                    i++;
                }
            } else if (strcmp(argv[i], "--check-packets") == 0) {
                // How many of each kind, and with which dice.
                sBrokenPackets.emplace(20000, 1);
                if (i + 1 < argc && std::sscanf(argv[i + 1], "%zu/%zu", &sBrokenPackets->first, &sBrokenPackets->second) >= 1) {
                    i++;
                }
            } else if (strcmp(argv[i], "--darkspore-path") == 0) {
                i++;
                darksporeInstallPath = std::string(argv[i]);
            } else if (strcmp(argv[i], "--launcher") == 0) {
                launcher.emplace();
            } else if (strcmp(argv[i], "--help") == 0 ||
                       strcmp(argv[i], "-h") == 0) {
                std::cout << "Usage: " << argv[0] << " [options]\n";
                std::cout << "Options:\n";
                std::cout << "  --timestamps, -ts    Timestamp log\n";
                std::cout << "  --version, -v        Display server version\n";
                std::cout << "  --check-scripts [part]  Check every ability script (flight, modifiers, abilities, loot or threat; default all but the last) and exit\n";
                std::cout << "  --launcher           Take tickets and the order to stop from standard input (docs/signin.md)\n";
                std::cout << "  --help, -h           Shows this help\n";
                exit(0);
            }
        }
        
        sApplication = new Application;
        sApplication->mLauncher = launcher;
#ifdef _WIN32
		/*
		SetConsoleCtrlHandler([](DWORD) -> BOOL {
			// TODO: proper shutdown when closing
			ExitThread(0);
		}, 1);
		*/
#endif
	}
	return *sApplication;
}

Application& Application::GetApp() {
	return *sApplication;
}

bool Application::OnInit() {
	setlocale(LC_ALL, "C");

#ifdef _WIN32
	// The launcher keeps the log itself: no window of its own then.
	if (!mLauncher) {
		AllocConsole();
		(void)freopen("CONOUT$", "w", stdout);
		(void)freopen("CONOUT$", "w", stderr);
		SetConsoleOutputCP(CP_UTF8);
	}
#endif

	std::cout << "Starting recap server v" << RECAP_VERSION_STRING << std::endl;

	// Loading Darkspore version and path
	LoadDarksporeVersionAndPath();

	// Config
	Game::Config::Load("config.xml");

	if (sCheckScripts) {
		utils::random::seed(std::mt19937::default_seed); // The checks roll the same every time
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::ScriptCheck::WriteReport("script-report.txt", sCheckPart);
		Game::GlobalLua::Instance().Shutdown();
		exit(0);
	}

	if (sCheckHeroes) {
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::ScriptCheck::WriteHeroReport("script-heroes.txt", sHeroFilter);
		Game::GlobalLua::Instance().Shutdown();
		exit(0);
	}

	if (!sItemHero.empty()) {
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::ScriptCheck::WriteItemTrace("script-items.txt", sItemHero);
		Game::GlobalLua::Instance().Shutdown();
		exit(0);
	}

	// Scheduler
	mScheduler = std::make_unique<Scheduler>();

	// SporeNet
	mSporeNet = std::make_unique<SporeNet::Instance>();

	if (sBotShare) {
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::BotSweep::WriteReport("script-bots.txt", sBotShare->first, sBotShare->second);
		Game::GlobalLua::Instance().Shutdown();
		exit(0);
	}

	if (sLevelsAtOnce) {
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::BotSweep::WriteSideBySide("script-levels.txt", sLevelsAtOnce->first, sLevelsAtOnce->second);
		Game::GlobalLua::Instance().Shutdown();
		exit(0);
	}

	// Game
	mGameAPI = std::make_unique<Game::API>(darksporeInstallVersion);

	const auto host = Game::Config::Get(Game::ConfigKey::CONFIG_SERVER_HOST);
	const auto redirector_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_REDIRECTOR_PORT);
	const auto blaze_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_BLAZE_PORT);
	const auto pss_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_PSS_PORT);
	const auto tick_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_TICK_PORT);
	const auto telemetry_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_TELEMETRY_PORT);
	const auto qos_port = QoS::PortBesideLevel(Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_QOS_PORT));
	const auto http_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_HTTP_PORT);
	const auto http_telemetry_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_HTTP_TELEMETRY_PORT);
	const auto http_qos_port = Game::Config::GetU16(Game::ConfigKey::CONFIG_SERVER_HTTP_QOS_PORT);

	const auto ip = utils::net::resolve_ip(host, http_port);
	mHostAddress = ip.to_string();

	// A port that is already taken throws here; usually another recap_server is still running.
	try {
		// Blaze
		mRedirectorServer = std::make_unique<Blaze::Server>(mIoService, ip, redirector_port);
		mBlazeServer = std::make_unique<Blaze::Server>(mIoService, ip, blaze_port);

		mPssServer = std::make_unique<Blaze::Server>(mIoService, ip, pss_port);
		mTickServer = std::make_unique<Blaze::Server>(mIoService, ip, tick_port);
		mTelemetryServer = std::make_unique<Blaze::Server>(mIoService, ip, telemetry_port);

		// QoS
		mQosServer = std::make_unique<QoS::Server>(mIoService, ip, qos_port);

		// HTTP
		mHttpServer = std::make_unique<HTTP::Server>(mIoService, ip, http_port);
		mHttpTelemetryServer = std::make_unique<HTTP::Server>(mIoService, ip, http_telemetry_port);
		mHttpQosServer = std::make_unique<HTTP::Server>(mIoService, ip, http_qos_port);
	} catch (const boost::system::system_error& e) {
		std::cout << "Could not open the server ports: " << e.what() << std::endl;
		std::cout << "Is another recap_server already running? Close it and start again." << std::endl;
		return false;
	}

	const auto& router = mHttpServer->get_router();
	mHttpTelemetryServer->set_router(router);
	mHttpQosServer->set_router(router);

	//
	mGameAPI->setup();

	if (sBrokenPackets) {
		(void)Game::NounDatabase::Instance();
		Game::GlobalLua::Instance().Initialize();
		Game::PacketCheck::Run(mIoService, http_port, "packet-check.txt", sBrokenPackets->first, sBrokenPackets->second);
		OnExit();
		exit(0);
	}

	if (mLauncher) {
		ObeyLauncher();
	}

	// Preparing the data folder
	std::thread t([this]() {
		if (!darksporeInstallPath.empty())
		{
			Installer::LoadDarksporeData(darksporeInstallPath, darksporeInstallVersion);
		}

		// Load noun files
		(void)Game::NounDatabase::Instance();

		// Load scripts
		Game::GlobalLua::Instance().Initialize();
	});
	t.detach();

	return true;
}

int Application::OnExit() {
	// The games tick on threads of their own, and their scripts' timers run on the scheduler's. Both stop before
	// anything they use goes. A game that ends still cancels its timers, so the scheduler itself goes last.
	if (mScheduler) {
		mScheduler->Shutdown();
	}
	Game::GameManager::RemoveAllGames();

	// What was earned in a level that was still running is saved at its end or at the sign-out, and neither comes now.
	if (mSporeNet) {
		for (const auto& user : mSporeNet->GetUserManager().GetUsers()) {
			user->Save();
		}
	}

	mGameAPI.reset();
	mRedirectorServer.reset();
	mBlazeServer.reset();
	mHttpServer.reset();
	mQosServer.reset();
	mSporeNet.reset();
	mScheduler.reset();

	Game::GlobalLua::Instance().Shutdown();
	return 0;
}

void Application::ObeyLauncher() {
	// Carried out between the network's own work, not on the thread that reads.
	mLauncher->Listen([this](std::string line) {
		boost::asio::post(mIoService, [this, line = std::move(line)] {
			const auto order = ParseLauncherOrder(line);
			if (!order) {
				std::cout << "The launcher sent a line that was not understood." << std::endl;
			} else if (const auto* ticket = std::get_if<SporeNet::SignInTicket>(&*order)) {
				mSporeNet->GetUserManager().AddTicket(*ticket);
			} else if (const auto* picture = std::get_if<PictureOrder>(&*order)) {
				mSporeNet->GetUserManager().SetPicture(picture->account, picture->picture);
			} else if (const auto* release = std::get_if<ReleaseOrder>(&*order)) {
				Release(release->account, release->answer);
			} else if (const auto* items = std::get_if<NewItemsOrder>(&*order)) {
				mSporeNet->GetUserManager().SetShowsNewItems(items->account, items->areShown);
			} else if (const auto* mute = std::get_if<MuteOrder>(&*order)) {
				const auto until = mute->seconds == 0 ? 0 : utils::get_milliseconds() + uint64_t { mute->seconds } * 1000;
				Blaze::MessagingComponent::GetChatGuard().Mute(mute->account, until);
			} else if (const auto* say = std::get_if<SayOrder>(&*order)) {
				for (const auto userId : Blaze::OnlineClients::Instance().GetUsers()) {
					Blaze::MessagingComponent::Say(userId, say->text);
				}
			} else if (const auto* change = std::get_if<ChangeOrder>(&*order)) {
				if (const auto answer = HostChanges::Apply(*change)) {
					Answer(change->answer, SporeNet::ToString(*answer));
				}
			} else {
				mIoService.stop();
			}
		});
	});
}

void Application::Answer(const std::string& name, std::string_view text) {
	const auto folder = Game::Config::Get(Game::CONFIG_STORAGE_PATH) + "released/";
	std::error_code error;
	std::filesystem::create_directories(folder, error);
	std::ofstream(folder + name + ".new") << text << '\n';
	std::filesystem::rename(folder + name + ".new", folder + name, error); // Whole as soon as it is there
}

void Application::Release(const std::string& account, const std::string& answer) {
	const auto letGo = [this, account, answer] {
		if (const auto user = mSporeNet->GetUserManager().GetUserByEmail(account); user && !user->Logout()) {
			std::cout << "Could not save " << account << std::endl;
			return; // No answer: the launcher must not take the old file for what the player has now
		}
		Answer(answer, "");
	};
	const auto user = mSporeNet->GetUserManager().GetUserByEmail(account);
	const auto game = user ? Game::GameManager::GetGame(user->get_game() ? user->get_game()->GetId() : user->GetKeptGame()) : nullptr;
	if (!game) {
		letGo();
		return;
	}
	// Out of their level first, also when their place is being kept. The level has a thread of its own, and may still give them something.
	const auto gameId = game->GetId();
	Blaze::GameManagerComponent::LeaveGame(user->get_id(), gameId);
	Blaze::GameManagerComponent::TellPlayerRemoved(game->GetRoster().GetUsers(), gameId, user->get_id(), Blaze::PlayerRemovedReason::PlayerLeft);
	if (Game::GameManager::GetGame(gameId) && game->HasStarted()) {
		game->AddServerTask([this, letGo] { boost::asio::post(mIoService, letGo); });
	} else {
		letGo(); // It was the last one there, and the level is gone
	}
}

bool Application::IsRunByLauncher() const {
	return mLauncher.has_value();
}

const std::string& Application::GetHostAddress() const {
	return mHostAddress;
}

void Application::Run() {
	try {
		mIoService.run();
	} catch (std::exception& e) {
		std::cerr << e.what() << std::endl;
	}
}

void Application::LoadDarksporeVersionAndPath()
{
	darksporeInstallPath = std::filesystem::absolute(darksporeInstallPath).string();
	std::string newDarksporeInstallVersion = LoadVersionFromDarksporeInstall();
	if (!newDarksporeInstallVersion.empty()) {
		darksporeInstallVersion = newDarksporeInstallVersion;
	} else {
		darksporeInstallPath = "";
	}

	std::cout << "Darkspore version: " << darksporeInstallVersion << std::endl;
	if (!darksporeInstallPath.empty()) {
		std::cout << "Darkspore install path: " << darksporeInstallPath << std::endl;
	}
}

std::string Application::LoadVersionFromDarksporeInstall()
{
	std::filesystem::path darksporeInstall(darksporeInstallPath);
	std::filesystem::path appended = darksporeInstall / "DarksporeBin" / "version_bin.txt";
	std::ifstream file(appended.string(), std::ios::in | std::ios::binary);
	if (!file) return "";
	std::string version;
	file >> version;
	return version;
}

boost::asio::io_context& Application::get_io_service() {
	return mIoService;
}

Scheduler& Application::GetScheduler() const {
	return *mScheduler;
}

SporeNet::Instance& Application::GetSporeNet() const {
	return *mSporeNet;
}

Game::API* Application::get_game_api() const {
	return mGameAPI.get();
}

Blaze::Server* Application::get_redirector_server() const {
	return mRedirectorServer.get();
}

Blaze::Server* Application::get_blaze_server() const {
	return mBlazeServer.get();
}

Blaze::Server* Application::get_pss_server() const {
	return mPssServer.get();
}

Blaze::Server* Application::get_tick_server() const {
	return mTickServer.get();
}

Blaze::Server* Application::get_telemetry_server() const {
	return mTelemetryServer.get();
}

HTTP::Server* Application::get_http_server() const {
	return mHttpServer.get();
}

HTTP::Server* Application::get_http_qos_server() const {
	return mHttpQosServer.get();
}

QoS::Server* Application::get_qos_server() const {
	return mQosServer.get();
}

// main
int main(int argc, char* argv[]) {
	CrashReport::Install();

	Application& app = Application::InitApp(argc, argv);
	if (!app.OnInit()) {
		app.OnExit();
		return 1;
	}

	app.Run();
	return app.OnExit();
}
