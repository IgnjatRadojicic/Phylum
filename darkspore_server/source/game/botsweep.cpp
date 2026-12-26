
// Include
#include "botsweep.h"

#include "config.h"
#include "gamemanager.h"
#include "instance.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "player.h"

#include "sporenet/instance.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <fstream>
#include <map>
#include <memory>
#include <regex>
#include <span>
#include <sstream>
#include <thread>
#include <vector>

// Game
namespace Game {
	namespace {
		constexpr size_t inSquad = SporeNet::Squad::places;
		constexpr size_t inMatch = inSquad * 2;
		constexpr uint64_t stepFor = 20;       // ms
		constexpr uint64_t eachFor = 15000;    // ms
		constexpr uint64_t longWait = 4000;    // ms, for a bot that has somebody to fight
		constexpr uint64_t startWithin = 30000; // ms
		constexpr float hardlyMoved = 0.05f;
		constexpr float refillBelow = 0.4f;    // So that nobody dies, but some get hurt enough to heal

		struct Deeds {
			std::string name;
			std::map<std::string, int> casts;
			int hits = 0;
			glm::vec3 place {};
			uint64_t lastSign = 0;
			uint64_t longestWait = 0;
			std::string waitedAfter;
			std::string lastCast = "nothing";
		};

		// One match: two bots with three heroes each.
		class Match {
			public:
				explicit Match(std::span<const SporeNet::TemplateCreaturePtr> heroes, size_t number = 0) : mGame(GameManager::CreateOfflineGame()) {
					std::map<std::string, std::string> teams;
					std::vector<int64_t> ids;
					for (size_t i = 0; i < 2; ++i) {
						const auto user = SporeNet::Get().GetUserManager().AddBot(std::format("Sweep{}", number * 2 + i));
						user->ResetSquads();
						for (size_t place = 0; place < inSquad; ++place) {
							const auto& hero = heroes[(i * inSquad + place) % heroes.size()];
							user->GetSquadById(1)->SetCreatureId(static_cast<uint8_t>(place), user->get_creatures().Add(hero->GetNoun()));
						}
						ids.push_back(user->get_id());
						teams.emplace(std::format("CustomTeam{}1", i + 1), std::to_string(user->get_id()));
						mUsers[i] = user;
					}
					mGame->ChooseArena(*ArenaTeams::Read(teams, ids));
					mGame->CreateWorld();
					auto& lua = mGame->GetLua();
					lua.SetTracePath(number == 0 ? "script-bots-trace.txt" : std::format("script-bots-trace-{}.txt", number + 1));
					lua.SetTraceObserver([this](const std::string& line) { Hear(line); });
					for (uint8_t i = 0; i < 2; ++i) {
						mPlayers[i] = mGame->AddPlayer(mUsers[i], i);
						mPlayers[i]->SetSquad(mUsers[i]->GetSquadById(1));
						mGame->SetBot(mPlayers[i], BotBrain::Skill::Hard);
					}
				}

				~Match() {
					mGame->GetLua().SetTraceObserver(nullptr);
					const auto id = mGame->GetId();
					mPlayers = {};
					mGame.reset();
					GameManager::RemoveGame(id);
				}

				void Run(std::ostream& report) {
					mGame->OnPartyStart();
					for (const auto& player : mPlayers) {
						mGame->SwapCharacter(player, 0);
					}
					for (uint64_t waited = 0; !mGame->GetArena()->IsFighting(); waited += stepFor) {
						if (waited > startWithin) {
							report << "ERROR the fight never began\n";
							return;
						}
						Step();
					}
					for (uint32_t place = 0; place < inSquad; ++place) {
						for (const auto& player : mPlayers) {
							if (player->GetCurrentDeckIndex() != place) {
								mGame->SwapCharacter(player, place);
							}
						}
						for (uint64_t fought = 0; fought < eachFor; fought += stepFor) {
							Step();
							Watch();
						}
					}
					Tell(report);
				}

			private:
				void Step() {
					std::this_thread::sleep_for(std::chrono::milliseconds(stepFor));
					mGame->Update();
				}

				// A sign of life is a cast or a step. Who is held by a modifier has nothing to show.
				void Watch() {
					const auto now = mGame->GetTime();
					for (const auto& player : mPlayers) {
						for (uint32_t i = 0; i < inSquad; ++i) {
							const auto hero = player->GetCharacterObject(i);
							if (!hero) {
								continue;
							}
							if (hero->GetHealth() < hero->GetMaxHealth() * refillBelow) {
								hero->SetHealth(hero->GetMaxHealth());
							}
							auto& deeds = mDeeds[hero->GetId()];
							if (deeds.name.empty()) {
								deeds.name = hero->GetNoun()->GetName();
							}
							const bool isMoving = glm::distance(deeds.place, hero->GetPosition()) > hardlyMoved;
							const bool isHeld = mGame->GetModifiers().GetManager().GetController(hero->GetId()) != 0 ||
								mGame->GetLua().HasChannelledCast(hero->GetId()) || !HasFoe(player);
							if (hero != player->GetDeployedCharacterObject() || hero->IsDead() || isMoving || isHeld) {
								deeds.lastSign = now;
								deeds.place = hero->GetPosition();
							} else if (now - deeds.lastSign > deeds.longestWait) {
								deeds.longestWait = now - deeds.lastSign;
								deeds.waitedAfter = deeds.lastCast;
							}
						}
					}
				}

				// One who is banished cannot be fought.
				bool HasFoe(const PlayerPtr& player) const {
					const auto& foe = mPlayers[player == mPlayers[0] ? 1 : 0]->GetDeployedCharacterObject();
					return foe && !foe->IsDead() && foe->IsTargetable() && foe->GetAttributeValue(AttributeType::Intangible) <= 0;
				}

				void Hear(const std::string& line) {
					static const std::regex cast(R"(CAST ability=(\d+) object=(\d+))"), hit(R"(\bHIT object=\d+ by=(\d+))");
					std::smatch found;
					if (std::regex_search(line, found, cast)) {
						auto& deeds = mDeeds[static_cast<uint32_t>(std::stoul(found[2]))];
						const auto ability = mGame->GetLua().GetAbility(static_cast<uint32_t>(std::stoul(found[1])));
						deeds.lastCast = ability ? ability->GetName() : found[1].str();
						deeds.lastSign = mGame->GetTime();
						++deeds.casts[deeds.lastCast];
					} else if (std::regex_search(line, found, hit)) {
						++mDeeds[static_cast<uint32_t>(std::stoul(found[1]))].hits;
					} else if (line.find("ERROR") != std::string::npos) {
						++mErrors[line.substr(line.find("ERROR"))];
					}
				}

				void Tell(std::ostream& report) const {
					for (const auto& [_, deeds] : mDeeds) {
						if (deeds.name.empty()) {
							continue; // A pet or a trap
						}
						const char* verdict = deeds.longestWait > longWait ? "WAITS" : deeds.casts.empty() ? "IDLE" : deeds.hits == 0 ? "HARMLESS" : "OK";
						report << std::format("{} {} hits={} longest={}ms after={} casts:", verdict, deeds.name, deeds.hits, deeds.longestWait, deeds.waitedAfter);
						for (const auto& [ability, count] : deeds.casts) {
							report << std::format(" {}={}", ability, count);
						}
						report << "\n";
					}
					for (const auto& [error, count] : mErrors) {
						report << count << "x " << error << "\n";
					}
					report.flush();
				}

			private:
				InstancePtr mGame;
				std::array<SporeNet::UserPtr, 2> mUsers;
				std::array<PlayerPtr, 2> mPlayers;
				std::map<uint32_t, Deeds> mDeeds;
				std::map<std::string, int> mErrors;
		};
	}

	void BotSweep::WriteReport(const std::filesystem::path& reportPath, size_t share, size_t of) {
		auto heroes = SporeNet::Get().GetTemplateDatabase().List();
		std::ranges::sort(heroes, {}, [](const auto& hero) { return hero->GetNoun(); }); // The same order in every server
		std::ofstream report(reportPath);
		const std::span<const SporeNet::TemplateCreaturePtr> all(heroes);
		for (size_t first = share * inMatch; first < all.size(); first += of * inMatch) {
			Match(all.subspan(first, std::min(inMatch, all.size() - first))).Run(report);
		}
		report << "done\n";
	}

	void BotSweep::WriteSideBySide(const std::filesystem::path& reportPath, size_t matches, size_t first) {
		auto heroes = SporeNet::Get().GetTemplateDatabase().List();
		std::ranges::sort(heroes, {}, [](const auto& hero) { return hero->GetNoun(); });
		std::ofstream report(reportPath);
		// Nothing listens in this check, but each level takes a port
		std::string ports;
		for (size_t i = 1; i <= matches; ++i) {
			ports += std::to_string(i) + ",";
		}
		Config::Set(CONFIG_SERVER_LEVEL_PORTS, ports);
		// Set up one after the other, as the thread that talks to the clients does it
		std::vector<std::unique_ptr<Match>> all;
		std::ranges::rotate(heroes, heroes.begin() + first * inMatch % heroes.size());
		for (size_t i = 0; i < matches; ++i) {
			all.push_back(std::make_unique<Match>(heroes, first + i));
			std::ranges::rotate(heroes, heroes.begin() + inMatch % heroes.size());
		}
		std::vector<std::ostringstream> told(matches);
		{
			std::vector<std::jthread> threads;
			for (size_t i = 0; i < matches; ++i) {
				threads.emplace_back([&match = *all[i], &out = told[i], seed = static_cast<uint32_t>(first + i)] {
					utils::random::seed(seed);
					match.Run(out);
				});
			}
		}
		for (const auto& one : told) {
			report << one.str();
		}
		report << "done\n";
	}
}
