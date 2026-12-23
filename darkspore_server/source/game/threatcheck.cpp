// Include
#include "threatcheck.h"

#include "damageevents.h"
#include "instance.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"

#include "utils/functions.h"

#include <chrono>
#include <fstream>
#include <string>
#include <thread>

namespace {
	// Notices at 15 units and hears an ally at 17.
	constexpr const char* mobNoun = "NomadWithDrone.Noun";
	constexpr uint8_t heroTeam = 1;
	constexpr uint8_t mobTeam = 2;

	// An AI thinks every 250 ms.
	constexpr int oneThought = 400;

	class Checks {
		public:
			Checks(Game::Instance& game, const std::filesystem::path& reportPath) : mGame(game), mReport(reportPath) {}

			// Each check has a place of its own, far from the others.
			void RunAll() {
				CheckCallsAllies(1000);
				CheckHurtFromAfar(2000);
				CheckMostHatedFirst(3000);
				CheckSwappedHero(4000);
				CheckDelegate(5000);
				CheckForgetsTheDead(6000);
				CheckStunned(7000);
				CheckRepaired("minion-repaired-twice", 8000, "ZelemBasicRepair.Noun", 2, true);
				CheckRepaired("special-repaired-twice", 9000, mobNoun, 2, false);
				CheckRepaired("special-repaired-past-six", 10000, mobNoun, 7, true);
			}

		private:
			Game::ObjectPtr Spawn(uint8_t team, float x, const char* noun = mobNoun) {
				auto object = mGame.GetObjectManager().Create(utils::hash_id(noun));
				constexpr float health = 100000;
				object->SetAttributeValue(Game::AttributeType::MaxHealth, health);
				object->SetHealth(health);
				object->SetTeam(team);
				object->SetPosition({ x, 0, 0 });
				return object;
			}

			void Wait(int milliseconds) {
				const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(milliseconds);
				while (std::chrono::steady_clock::now() < end) {
					mGame.Update();
					std::this_thread::sleep_for(std::chrono::milliseconds(20));
				}
			}

			void Hit(const Game::ObjectPtr& victim, const Game::ObjectPtr& attacker, float amount) {
				Game::DamageReport hit;
				hit.victim = victim->GetId();
				hit.attacker = attacker->GetId();
				hit.amount = amount;
				mGame.ReportDamage(hit);
			}

			// The check is good when the mob fights this one, or nobody for nullptr.
			void Expect(const char* name, const Game::ObjectPtr& mob, const Game::ObjectPtr& expected) {
				const auto target = mob->GetAI()->GetBestTarget();
				mReport << "THREAT " << name << (target == expected ? " good" : " wrong")
					<< " target=" << (target ? target->GetId() : 0) << " expected=" << (expected ? expected->GetId() : 0) << std::endl;
			}

			void CheckCallsAllies(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto near = Spawn(mobTeam, x + 10);
				const auto friendly = Spawn(mobTeam, x + 24);
				const auto stranger = Spawn(mobTeam, x + 60);
				Wait(oneThought);
				Expect("notices-who-is-near", near, hero);
				Expect("calls-an-ally", friendly, hero);
				Expect("out-of-earshot", stranger, nullptr);
			}

			void CheckHurtFromAfar(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto mob = Spawn(mobTeam, x + 30);
				Wait(oneThought);
				Expect("too-far-to-notice", mob, nullptr);
				Hit(mob, hero, 10);
				Expect("hurt-from-afar", mob, hero);
			}

			void CheckMostHatedFirst(float x) {
				const auto first = Spawn(heroTeam, x);
				const auto second = Spawn(heroTeam, x + 40);
				const auto mob = Spawn(mobTeam, x + 20);
				Hit(mob, first, 10);
				Hit(mob, second, 5);
				Expect("hates-who-hurt-more", mob, first);
				Hit(mob, second, 6);
				Expect("changes-its-mind", mob, second);
			}

			void CheckSwappedHero(float x) {
				const auto out = Spawn(heroTeam, x);
				const auto in = Spawn(heroTeam, x + 1);
				const auto mob = Spawn(mobTeam, x + 30);
				Hit(mob, out, 10);
				mob->GetAI()->ReplaceTarget(out->GetId(), in->GetId());
				Expect("follows-a-swap", mob, in);
			}

			void CheckDelegate(float x) {
				const auto owner = Spawn(heroTeam, x);
				const auto trap = Spawn(heroTeam, x + 1);
				const auto mob = Spawn(mobTeam, x + 30);
				trap->SetAggroDelegate(owner->GetId());
				Hit(mob, trap, 10);
				Expect("hates-the-trap's-owner", mob, owner);
			}

			void CheckForgetsTheDead(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto mob = Spawn(mobTeam, x + 30);
				Hit(mob, hero, 10);
				hero->SetHealth(0);
				Wait(oneThought);
				Expect("forgets-the-dead", mob, nullptr);
			}

			// It opens on whoever hurt it, but not while a stun controls it.
			void CheckStunned(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto mob = Spawn(mobTeam, x + 30);
				const auto expectCast = [&](const char* name, bool expected) {
					const bool casts = !mGame.GetLua().GetRunningCasts().Of(mob->GetId()).empty();
					mReport << "THREAT " << name << (casts == expected ? " good" : " wrong") << " casts=" << casts << std::endl;
				};

				const bool isStunned = mGame.GetModifiers().RequestByGuid(utils::hash_id("StunModifier"), mob->GetId(), {}) != 0;
				mReport << "THREAT stun-starts" << (isStunned ? " good" : " wrong") << std::endl;
				Hit(mob, hero, 10);
				Wait(oneThought);
				expectCast("stunned-does-nothing", false);

				mGame.GetModifiers().EndAll(mob->GetId());
				Wait(oneThought);
				expectCast("goes-on-after-the-stun", true);
			}

			// What a repair robot leaves on a fallen one brings it back to life: a minion with the second
			// repair, another kind only once six are not enough.
			void CheckRepaired(const char* name, float x, const char* noun, int repairs, bool getsUp) {
				const auto fallen = Spawn(mobTeam, x, noun);
				fallen->SetHealth(0);
				mGame.OnObjectDeath(fallen);
				Wait(oneThought);
				for (int i = 0; i < repairs; ++i) {
					mGame.GetModifiers().RequestByGuid(utils::hash_id("BeingRepairedModifier"), fallen->GetId(), {});
					Wait(oneThought);
				}
				mReport << "THREAT " << name << (fallen->IsDead() == getsUp ? " wrong" : " good") << " health=" << fallen->GetHealth() << std::endl;
			}

		private:
			Game::Instance& mGame;
			std::ofstream mReport;
	};
}

// Game
namespace Game {
	void ThreatCheck::Run(Instance& game, const std::filesystem::path& reportPath) {
		Checks(game, reportPath).RunAll();
	}
}
