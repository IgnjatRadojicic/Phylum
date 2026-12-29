
// Include
#include "packetcheck.h"

#include "gamemanager.h"
#include "instance.h"
#include "newplayer.h"
#include "object.h"
#include "player.h"

#include "blaze/client.h"
#include "blaze/tdf.h"
#include "raknet/server.h"
#include "sporenet/authtoken.h"
#include "sporenet/instance.h"
#include "sporenet/user.h"
#include "utils/functions.h"

#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <limits>
#include <random>
#include <string>
#include <thread>
#include <vector>

// Game
namespace Game {
	namespace {
		using Bytes = std::vector<uint8_t>;

		// Where the check is. Written before each packet, so that it is still there after a crash.
		class Diary {
			public:
				explicit Diary(const std::filesystem::path& path) : mFile(path, std::ios::trunc) {}

				void Now(std::string_view where, size_t round, std::string_view packet) {
					mFile.seekp(0);
					const auto text = std::format("{} {} {}", where, round, packet.substr(0, 4000));
					mFile << text << std::string(mLast > text.size() ? mLast - text.size() : 0, ' ') << std::flush;
					mLast = text.size();
				}

				void Done(const std::string& line) {
					mLast = 0;
					mFile.seekp(0, std::ios::end);
					mDone += line + "\n";
				}

				void Close() {
					mFile.seekp(0);
					mFile << mDone << std::string(4100, ' ') << "\n";
				}

			private:
				std::ofstream mFile;
				std::string mDone;
				size_t mLast = 0;
		};

		class Dice {
			public:
				explicit Dice(size_t seed) : mEngine(seed) {}

				uint64_t Any() { return mEngine(); }
				size_t Below(size_t count) { return static_cast<size_t>(mEngine() % std::max<size_t>(count, 1)); }
				bool OneIn(size_t count) { return Below(count) == 0; }

				// Small ones, those at the edges, or anything.
				uint64_t Number() {
					static constexpr std::array<uint64_t, 14> edges { 0, 1, 2, 3, 0x7F, 0x80, 0xFF, 0x100, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x100000000, 0x7FFFFFFFFFFFFFFF, 0xFFFFFFFFFFFFFFFF };
					switch (Below(3)) {
						case 0: return Below(20);
						case 1: return edges[Below(edges.size())];
						default: return Any() >> Below(64);
					}
				}

				float Length(float usual) {
					static const std::array<float, 8> odd { 0.f, -0.f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
						std::numeric_limits<float>::max(), std::numeric_limits<float>::denorm_min(), 99999.f };
					return OneIn(40) ? odd[Below(odd.size())] : usual + static_cast<float>(Below(4000)) / 100.f - 20.f;
				}

				std::string Text() {
					std::string text;
					switch (Below(6)) {
						case 0: return {};
						case 1: return std::to_string(Number());
						case 2: return "-" + std::to_string(Number());
						case 3: return std::string(Below(5000), 'A');
						case 4: return std::array<std::string, 6> { "../../user/x", "%s%n%x", "<x>&y;\"'", "a;b;c,1,2", "{\"a\":[1,", "1e999" }[Below(6)];
						default:
							for (size_t left = Below(40); left > 0; --left) {
								text += static_cast<char>(Below(256));
							}
							return text;
					}
				}

				void Spoil(Bytes& bytes) {
					if (OneIn(4)) {
						bytes.resize(Below(bytes.size() + 1));
					}
					if (OneIn(4)) {
						for (size_t left = 1 + Below(4); left > 0 && !bytes.empty(); --left) {
							bytes[Below(bytes.size())] = static_cast<uint8_t>(Any());
						}
					}
					if (OneIn(20)) {
						bytes.resize(bytes.size() + Below(2000), static_cast<uint8_t>(Any()));
					}
				}

			private:
				std::mt19937_64 mEngine;
		};

		std::string InHex(const Bytes& bytes) {
			std::string text;
			for (const auto byte : bytes) {
				text += std::format("{:02x}", byte);
			}
			return text;
		}

		template<typename T>
		void Append(Bytes& bytes, const T& value) {
			const auto* raw = reinterpret_cast<const uint8_t*>(&value);
			bytes.insert(bytes.end(), raw, raw + sizeof value);
		}

		// What came of it, over all levels of a kind.
		struct Tally {
			size_t packets = 0;
			size_t withHero = 0; // While there was a living hero. The others run into nothing
			size_t leftOut = 0;
			bool isWrong = false;
		};

		// Everything that a game sends while it is in a level.
		void CheckLevel(Diary& diary, Dice& dice, const SporeNet::UserPtr& user, uint32_t level, size_t rounds, Tally& tally) {
			const auto game = GameManager::CreateOfflineGame();
			if (level == 0) {
				const auto foe = SporeNet::Get().GetUserManager().AddBot("Broken");
				game->ChooseArena(*ArenaTeams::Read({ { "CustomTeam11", std::to_string(user->get_id()) }, { "CustomTeam21", std::to_string(foe->get_id()) } }, std::vector<int64_t> { user->get_id(), foe->get_id() }));
			} else {
				game->ChooseLevel(level);
			}
			game->CreateWorld();
			game->GetLua().SetTracePath("packet-check-trace.txt");
			game->LoadLevel();
			game->StartOffline(user, [](std::string_view) {});
			const auto player = game->GetPlayer(user->get_id());
			player->SetSquad(user->GetSquadById(1));
			game->OnPartyStart();
			game->SwapCharacter(player, 0);

			auto& server = game->GetServer();
			const auto start = player->GetDeployedCharacterObject() ? player->GetDeployedCharacterObject()->GetPosition() : glm::vec3(0.f);
			for (size_t round = 0; round < rounds; ++round) {
				const auto& hero = player->GetDeployedCharacterObject();
				++tally.packets;
				tally.withHero += hero && !hero->IsDead() ? 1 : 0;
				const auto place = hero ? hero->GetPosition() : glm::vec3(0.f);
				const auto someObject = [&] { return dice.OneIn(3) ? static_cast<uint32_t>(dice.Number()) : static_cast<uint32_t>(dice.Below(400)); };
				const auto somePlace = [&](Bytes& bytes) {
					for (const float usual : { place.x, place.y, place.z }) {
						Append(bytes, dice.Length(usual));
					}
				};

				static constexpr std::array<uint8_t, 9> kinds { 0x7F, 0x88, 0xAC, 0xB3, 0xC2, 0xCB, 0xCC, 0x9C, 0x9C };
				Bytes bytes { dice.OneIn(50) ? static_cast<uint8_t>(dice.Any()) : dice.OneIn(3) ? kinds[dice.Below(kinds.size())] : uint8_t { 0x9C } };
				if (bytes[0] == 0x9C) {
					bytes.push_back(static_cast<uint8_t>(dice.OneIn(20) ? dice.Any() : 3 + dice.Below(11)));
					for (int i = 0; i < 3; ++i) {
						bytes.push_back(static_cast<uint8_t>(dice.Any()));
					}
					Append(bytes, hero && !dice.OneIn(20) ? hero->GetInputSyncStamp() : static_cast<uint32_t>(dice.Number()));
					Append(bytes, hero && !dice.OneIn(10) ? hero->GetId() : someObject());
					somePlace(bytes);
					for (size_t i = sizeof(RakNet::WireQuaternion); i > 0; --i) {
						bytes.push_back(static_cast<uint8_t>(dice.Any()));
					}
					Append(bytes, someObject()); // The target, or the first number of a movement
					somePlace(bytes);
					somePlace(bytes);
					for (int i = 0; i < 4; ++i) {
						Append(bytes, static_cast<uint32_t>(dice.OneIn(3) ? dice.Number() : dice.Below(10)));
					}
				} else {
					for (size_t numbers = dice.Below(9); numbers > 0; --numbers) {
						const auto number = static_cast<uint32_t>(dice.Number());
						for (int shift = 24; shift >= 0; shift -= 8) {
							bytes.push_back(static_cast<uint8_t>(number >> shift));
						}
					}
				}
				dice.Spoil(bytes);
				if (bytes.empty()) {
					bytes.push_back(0);
				}
				if (bytes.size() >= 5 && bytes[0] == 0x88 && bytes[4] == 0x20) {
					++tally.leftOut; // This one leaves the mission, and then there is nothing left to check
					continue;
				}
				diary.Now(std::format("level {}", level), round, InHex(bytes));
				server.ReceiveOffline(bytes);
				if (round % 8 == 0) {
					(void)game->Update();
				}
				if (hero && round % 100 == 0) {
					hero->SetHealth(hero->GetMaxHealth());
					hero->SetPositionSimulated(start); // Back among the enemies: far away there is nothing to break
				}
				if (round % 1000 == 0) {
					std::this_thread::sleep_for(std::chrono::milliseconds(20)); // So that something of what was ordered really happens
				}
			}
			const auto& hero = player->GetDeployedCharacterObject();
			const auto place = hero ? hero->GetPosition() : glm::vec3(0.f);
			tally.isWrong |= !std::isfinite(place.x + place.y + place.z);
			GameManager::RemoveGame(game->GetId());
		}

		// What the game says on its connection for signing in, for parties, matches and the chat.
		void CheckBlaze(Diary& diary, Dice& dice, const SporeNet::UserPtr& user, size_t rounds) {
			using namespace Blaze;
			static constexpr std::array<const char*, 62> tags { "ADDR", "ALOC", "ATTR", "AUTH", "BLID", "BTPL", "BZID", "CDAT", "CINF", "DATA", "DSNM", "DVID", "FLAG", "FLGS", "GCTR", "GID", "GNAM", "GSET",
				"GTYP", "GURL", "HNET", "ID", "IGNO", "IITO", "IP", "LANG", "LAST", "MAIL", "MAXS", "MINS", "MSID", "NAME", "NRES", "NTOP", "PASS", "PCAP", "PGID", "PGSC", "PID", "PLAT", "PMAX", "PNAM", "PORT",
				"PRES", "QCAP", "REAS", "RGID", "RMID", "SLOT", "STAS", "STAT", "SVCN", "TAG", "TARG", "TCAP", "TIDX", "TOKN", "TYPE", "UPDT", "VALU", "VWID", "XREF" };
			static constexpr std::array<uint16_t, 10> components { 0x01, 0x04, 0x05, 0x06, 0x09, 0x0F, 0x15, 0x19, 0x7802, 0x07 };

			boost::asio::io_context network; // Never runs: nobody is at the other end
			boost::asio::ssl::context keys(boost::asio::ssl::context::tls);
			auto client = std::make_unique<Client>(network, keys);
			size_t refused = 0;

			const auto fill = [&](auto&& self, TDF::Packet& packet, int depth) -> void {
				for (size_t left = dice.Below(depth == 0 ? 8 : 4); left > 0; --left) {
					const std::string tag = tags[dice.Below(tags.size())];
					switch (dice.Below(depth > 6 ? 3 : 8)) {
						case 0: packet.put_integer(tag, dice.Number()); break;
						case 1: packet.put_string(tag, dice.Text()); break;
						case 2: packet.put_object_id(tag, static_cast<uint16_t>(dice.Number()), static_cast<uint16_t>(dice.Number()), dice.Number()); break;
						case 3: packet.push_struct(tag); self(self, packet, depth + 1); packet.pop(); break;
						case 4: packet.push_union(tag, static_cast<uint32_t>(dice.Below(5))); self(self, packet, depth + 1); packet.pop(); break;
						case 5: packet.push_map(tag, TDF::Type::String, TDF::Type::String);
							for (size_t entries = dice.Below(4); entries > 0; --entries) {
								packet.put_string(dice.OneIn(2) ? "SelectedDifficulty" : "GameType", dice.Text());
							}
							packet.pop();
							break;
						default: packet.put_blob(tag, reinterpret_cast<const uint8_t*>("\0\1\2\3\4\5\6\7"), dice.Below(9)); break;
					}
				}
			};

			for (size_t round = 0; round < rounds; ++round) {
				if (round % 500 == 0) {
					client->set_user(user);
				}
				Bytes body;
				if (dice.OneIn(6)) {
					for (size_t left = dice.Below(200); left > 0; --left) {
						body.push_back(static_cast<uint8_t>(dice.Any()));
					}
				} else {
					TDF::Packet packet;
					fill(fill, packet, 0);
					DataBuffer buffer;
					packet.Write(buffer);
					body.assign(buffer.data(), buffer.data() + buffer.size());
				}
				dice.Spoil(body);
				body.resize(std::min<size_t>(body.size(), 0xFFFF));
				const auto component = components[dice.Below(components.size())];
				const auto command = static_cast<uint16_t>(dice.OneIn(10) ? dice.Number() : dice.Below(256));
				Bytes bytes;
				for (const auto number : { static_cast<uint16_t>(body.size()), component, command, uint16_t { 0 }, uint16_t { 0 }, static_cast<uint16_t>(round) }) {
					bytes.push_back(static_cast<uint8_t>(number >> 8));
					bytes.push_back(static_cast<uint8_t>(number));
				}
				bytes.insert(bytes.end(), body.begin(), body.end());
				diary.Now("blaze", round, InHex(bytes));
				try {
					client->Receive(bytes);
				} catch (const std::exception&) {
					// The connection ends by that, and no other
					++refused;
					client = std::make_unique<Client>(network, keys);
					client->set_user(user);
				}
			}
			client->set_user(nullptr);
			client.reset();
			GameManager::RemoveAllGames();
			diary.Done(std::format("blaze: {} messages, {} of them ended their connection", rounds, refused));
		}

		// The pages that the game asks for, for heroes, items and settings.
		void CheckWeb(Diary& diary, Dice& dice, boost::asio::io_context& network, uint16_t port, const SporeNet::UserPtr& user, size_t rounds) {
			static constexpr std::array<const char*, 31> methods { "api.account.auth", "api.account.getAccount", "api.account.logout", "api.account.searchAccounts", "api.account.setNewPlayerStats", "api.account.setSettings",
				"api.account.unlock", "api.config.getConfigs", "api.creature.getCreature", "api.creature.getTemplate", "api.creature.resetCreature", "api.creature.unlockCreature", "api.creature.updateCreature",
				"api.deck.updateDecks", "api.game.exitGame", "api.game.getGame", "api.game.getRandomGame", "api.game.log", "api.game.registration", "api.game.status", "api.inventory.getPartList",
				"api.inventory.getPartOfferList", "api.inventory.updatePartStatus", "api.inventory.vendorParts", "api.leaderboard.getLeaderboard", "api.panel.getUserInfo", "api.panel.listUsers", "api.panel.setUserInfo",
				"api.status.getBroadcastList", "api.status.getStatus", "api.survey.getSurveyList" };
			static constexpr std::array<const char*, 36> names { "id", "ids", "creature_id", "template_id", "parts", "gear", "stats", "stats_ability_keyvalues", "large", "large_crc", "thumb", "thumb_crc", "png", "cost", "points", "new_player_progress",
				"new_player_inventory", "key", "value", "name", "username", "filter", "count", "start", "transactions", "status", "decks", "pve_active_slot", "pvp_active_slot", "pve_creatures", "pvp_creatures", "unlock_id", "include_creatures", "text", "varient", "sort" };
			static constexpr std::array<const char*, 12> paths { "/game/api", "/bootstrap/api", "/recap/api", "/survey/api", "/qos/qos", "/qos/firewall", "/qos/firetype", "/game/service/png", "/creature_png/", "/template_png/", "/telemetryevent", "/api" };

			const auto escape = [](const std::string& text) {
				std::string escaped;
				for (const auto letter : text) {
					escaped += std::isalnum(static_cast<unsigned char>(letter)) ? std::string(1, letter) : std::format("%{:02X}", static_cast<uint8_t>(letter));
				}
				return escaped;
			};
			network.restart();
			std::thread answering([&] { network.run(); });
			size_t answered = 0;
			for (size_t round = 0; round < rounds; ++round) {
				std::string query = std::string("method=") + methods[dice.Below(methods.size())] + "&version=1";
				if (!dice.OneIn(10)) {
					query += "&token=" + escape(user->get_auth_token());
				}
				for (size_t left = dice.Below(8); left > 0; --left) {
					query += std::string("&") + names[dice.Below(names.size())] + "=" + (dice.OneIn(20) ? dice.Text() : escape(dice.Text()));
				}
				const bool isPost = dice.OneIn(2);
				std::string target = dice.OneIn(2) ? paths[0] : paths[dice.Below(paths.size())];
				if (target.ends_with('/')) {
					target += escape(dice.Text());
				}
				Bytes request;
				const auto add = [&](std::string_view text) { request.insert(request.end(), text.begin(), text.end()); };
				add((isPost ? "POST " : "GET ") + target + (isPost ? "" : "?" + query) + " HTTP/1.1\r\nHost: x\r\nConnection: close\r\n");
				if (isPost) {
					const bool isParts = dice.OneIn(3);
					const std::string body = isParts ? "--b\r\nContent-Disposition: form-data; name=\"" + std::string(names[dice.Below(names.size())]) + "\"\r\n\r\n" + dice.Text() + "\r\n--b--\r\n" : query;
					add(std::format("Content-Type: {}\r\nContent-Length: {}\r\n", isParts ? "multipart/form-data; boundary=b" : "application/x-www-form-urlencoded",
						dice.OneIn(20) ? dice.Number() : body.size()));
					add("\r\n" + body);
				} else {
					add("\r\n");
				}
				if (dice.OneIn(5)) {
					dice.Spoil(request);
				}
				diary.Now("web", round, std::string_view(reinterpret_cast<const char*>(request.data()), request.size()));

				boost::asio::io_context here;
				boost::asio::ip::tcp::socket socket(here);
				boost::system::error_code error;
				socket.connect({ boost::asio::ip::address_v4::loopback(), port }, error);
				boost::asio::write(socket, boost::asio::buffer(request), error);
				socket.shutdown(boost::asio::ip::tcp::socket::shutdown_send, error);
				std::array<char, 4096> page;
				size_t length = 0;
				while (!error) {
					length += socket.read_some(boost::asio::buffer(page), error);
				}
				answered += length > 0 ? 1 : 0;
			}
			network.stop();
			answering.join();
			diary.Done(std::format("web: {} requests, {} answered", rounds, answered));
		}
	}

	void PacketCheck::Run(boost::asio::io_context& network, uint16_t webPort, const std::filesystem::path& reportPath, size_t rounds, size_t dice) {
		Diary diary(reportPath);
		Dice roll(dice);
		const auto user = NewPlayer::Register("Fuzz", std::format("fuzz{}@example.com", utils::get_unix_time()), "x");
		user->set_auth_token(SporeNet::MakeAuthToken());

		CheckBlaze(diary, roll, user, rounds);
		CheckWeb(diary, roll, network, webPort, user, rounds / 10);
		for (const uint32_t level : { 1u, 6u, 0u }) {
			constexpr size_t inOneLevel = 500; // A hero does not live long under this
			Tally tally;
			for (size_t left = rounds; left > 0; left -= std::min(left, inOneLevel)) {
				CheckLevel(diary, roll, user, level, std::min(left, inOneLevel), tally);
			}
			diary.Done(std::format("level {}: {} packets, {} of them with a living hero, {} left out{}", level, tally.packets, tally.withHero, tally.leftOut,
				tally.isWrong ? ", and a hero stands at no place: WRONG" : ""));
		}
		diary.Close();
	}
}
