// Include
#include "threatcheck.h"
#include "behaviorrunner.h"

#include "damageevents.h"
#include "enemydrops.h"
#include "instance.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"
#include "octree.h"
#include "passivemodifiers.h"

#include "utils/functions.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <utility>

namespace {
	// Notices at 15 units and hears an ally at 17.
	constexpr const char* mobNoun = "NomadWithDrone.Noun";
	constexpr uint8_t heroTeam = 1;
	constexpr uint8_t mobTeam = 2;

	constexpr uint32_t blitzBasicAttack = 868969257;

	// An AI thinks every 250 ms.
	constexpr int oneThought = 400;

	// What the tutorial starts with, in the order it is made.
	struct Placed {
		const char* noun;
		glm::vec3 position;
	};
	const std::vector<Placed> tutorialObjects {
		{ "PC_EL_Rogue.Noun", { 0.0f, 0.0f, 0.0f } },
		{ "PC_LF_Mage.Noun", { 0.0f, 0.0f, 0.0f } },
		{ "PC_TE_Tank2.Noun", { 0.0f, 0.0f, 0.0f } },
		{ "prefab_boss_obelisk.Noun", { 191.9f, 22.7f, 29.8f } },
		{ "prefab_health_obelisk.Noun", { -353.9f, -192.5f, 10.1f } },
		{ "prefab_health_obelisk.Noun", { -340.4f, -248.9f, 10.1f } },
		{ "BossSecurityTeleporter.Noun", { 260.8f, 232.8f, 20.2f } },
		{ "prefab_boss_obelisk.Noun", { 313.7f, 152.1f, 25.1f } },
		{ "prefab_boss_obelisk.Noun", { 289.4f, 252.7f, 20.1f } },
		{ "TutorialSpecialOne.Noun", { 268.7f, 231.5f, 20.4f } },
		{ "TutorialBasicPoison.Noun", { 266.8f, 238.1f, 20.1f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 218.5f, -137.1f, 9.6f } },
		{ "TutorialBasicRanged.Noun", { 302.0f, 144.4f, 25.1f } },
		{ "TutorialBasicRanged.Noun", { 296.9f, 149.3f, 25.1f } },
		{ "TutorialBasicDiseased.Noun", { 86.1f, -76.2f, 15.0f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 233.2f, -116.1f, 9.9f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 94.8f, -67.1f, 15.0f } },
		{ "TutorialBasicDiseased.Noun", { 156.3f, 20.5f, 25.1f } },
		{ "TutorialBasicPoison.Noun", { 146.2f, 20.4f, 25.1f } },
		{ "TutorialBasicRanged.Noun", { 288.8f, 149.4f, 25.1f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 89.6f, -83.3f, 15.0f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 177.6f, -93.5f, 15.0f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 197.7f, -162.1f, 0.2f } },
		{ "TutorialBasicPoison.Noun", { 266.9f, 228.8f, 20.1f } },
		{ "TutorialBasicRanged.Noun", { 268.0f, 235.4f, 19.9f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 92.2f, -75.9f, 15.0f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 176.3f, -86.0f, 15.0f } },
		{ "TutorialSpecialOne.Noun", { 294.8f, 142.8f, 25.1f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 227.8f, -121.5f, 9.9f } },
		{ "TutorialBasicPoison.Noun", { 138.7f, 25.1f, 25.1f } },
		{ "TutorialBasicRanged.Noun", { 264.0f, 226.9f, 20.1f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 183.7f, -83.0f, 15.0f } },
		{ "TutorialBasicDiseased.Noun", { 88.8f, -67.4f, 15.0f } },
		{ "TutorialBasicPoisonNoOrbs.Noun", { 170.9f, -79.9f, 15.0f } },
		{ "TutorialBasicRanged.Noun", { 268.9f, 108.6f, 25.1f } },
		{ "TutorialSpecialOne_Intro.Noun", { 259.3f, 81.4f, 25.1f } },
		{ "ManaOrbPlaced.Noun", { 97.5f, 6.2f, 21.1f } },
		{ "ManaOrbPlaced.Noun", { 300.2f, 215.8f, 20.8f } },
		{ "HealthOrbPlaced.Noun", { 304.3f, 201.3f, 22.7f } },
		{ "HealthOrbPlaced.Noun", { 297.7f, 174.7f, 25.6f } },
		{ "ManaOrbPlaced.Noun", { 302.4f, 188.1f, 24.3f } },
		{ "HealthOrbPlaced.Noun", { 86.1f, -11.4f, 20.4f } },
		{ "HealthOrbPlaced.Noun", { 73.0f, -30.7f, 20.4f } },
		{ "ManaOrbPlaced.Noun", { 120.1f, 13.8f, 25.6f } },
	};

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
				CheckShooterMeetsHero(11000);
				CheckBusyHeroWaits(12000);
				CheckRunsInAFight(13000);
				CheckSummonsDrop(14000);
				CheckBossDevours(15000);
				CheckFleesFromNobody(16000);
				CheckMovesBetweenAttacks(17000);
				CheckTaunt("titan", 18000, "Modifier_TCShieldedSentinelActive_Taunt");
				CheckTaunt("goliath", 19000, "ChargedFistTaunt");
				CheckTaunt("pipe-bomb", 20000, "TauntModifier");
				CheckTutorialIsFound();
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

			// Everything the tutorial starts with is found where it stands, however much of it was there on the
			// first step. The five enemies by the red teleporter were not: it stayed open, and no area attack
			// touched them.
			void CheckTutorialIsFound() {
				std::vector<Game::ObjectPtr> objects;
				for (const auto& [noun, position] : tutorialObjects) {
					objects.push_back(Spawn(mobTeam, 0, noun));
					objects.back()->SetPosition(position);
				}
				size_t lost = 0;
				for (size_t first = 0; first <= objects.size(); ++first) {
					lost += CountLost(objects, first);
				}
				mReport << "THREAT tutorial-is-found" << (lost == 0 ? " good" : " wrong") << " lost=" << lost << std::endl;
			}

			static size_t CountLost(const std::vector<Game::ObjectPtr>& objects, size_t first) {
				Game::OctTree tree;
				for (size_t i = 0; i < objects.size(); ++i) {
					if (i == first) {
						tree.Update();
					}
					objects[i]->SetDirty(true);
					tree.Enqueue(objects[i]);
				}
				tree.Update();
				tree.Update();
				return std::ranges::count_if(objects, [&](const Game::ObjectPtr& object) {
					const auto found = tree.GetObjectsInRadius(Game::BoundingSphere(object->GetPosition(), 1), {});
					return std::ranges::find(found, object) == found.end();
				});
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

			// A taunt beats any damage, and once it is over the mob goes back to whom it hated most: also when the taunting
			// hero left the field meanwhile (docs/balance.md).
			void CheckTaunt(const std::string& name, float x, const char* taunt) {
				const auto fighter = Spawn(heroTeam, x);
				const auto taunter = Spawn(heroTeam, x + 1);
				const auto substitute = Spawn(heroTeam, x + 2);
				const auto mob = Spawn(mobTeam, x + 30);
				Hit(mob, fighter, 50000);
				Hit(mob, taunter, 10);
				Expect((name + "-before-the-taunt").c_str(), mob, fighter);

				const sol::protected_function request = sol::state_view(mGame.GetLua().GetState())["nModifier"]["RequestModifier"];
				const auto start = [&] { // As the ability's script does
					const sol::protected_function_result id = request(mob->GetId(), taunter->GetId(), utils::hash_id(taunt));
					return id.valid() && id.get<uint32_t>() != 0;
				};
				mReport << "THREAT " << name << "-taunt-starts" << (start() ? " good" : " wrong") << std::endl;
				Expect((name + "-taunted").c_str(), mob, taunter);
				Hit(mob, fighter, 50000);
				Expect((name + "-taunted-and-hurt").c_str(), mob, taunter);
				mGame.GetModifiers().EndAll(mob->GetId());
				Wait(oneThought);
				Expect((name + "-after-the-taunt").c_str(), mob, fighter);

				start();
				mob->GetAI()->ReplaceTarget(taunter->GetId(), substitute->GetId());
				Expect((name + "-taunted-then-swapped").c_str(), mob, substitute);
				mGame.GetModifiers().EndAll(mob->GetId());
				Wait(oneThought);
				Expect((name + "-after-the-swap").c_str(), mob, fighter);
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

			// A hero that runs at a Quadra still on its way is shot as soon as it is in range. It walked on, away from
			// the hero, and was hit for seconds before it fired.
			void CheckShooterMeetsHero(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto mob = Spawn(mobTeam, x + 24, "TutorialSpecialOne.Noun");
				const auto burst = utils::hash_id("BurstShot");
				const auto fires = [&] { return !mGame.GetLua().GetRunningCasts().Of(mob->GetId()).empty(); };
				const auto getGap = [&] {
					return glm::distance(hero->GetPosition(), mob->GetPosition()) - hero->GetFootprintRadius() - mob->GetFootprintRadius();
				};
				Hit(mob, hero, 10);
				for (int i = 0; i < 200 && mob->GetLocomotionData()->GetWalkDistanceLeft() <= 0; ++i) {
					Wait(20);
				}
				const bool isWalking = mob->GetLocomotionData()->GetWalkDistanceLeft() > 0;

				const float range = mGame.GetLua().GetAbility(burst)->GetRange(mob->GetNPCRank());
				int inRangeMs = 0;
				bool walksAway = false;
				for (int i = 0; i < 200 && !fires(); ++i) {
					const auto before = getGap();
					Wait(20);
					walksAway = walksAway || getGap() > before + 0.01f;
					inRangeMs += getGap() <= range ? 20 : 0;
					hero->SetPosition(hero->GetPosition() + glm::vec3(0.12f, 0, 0));
				}
				mReport << "THREAT shooter-fires-once-in-range" << (isWalking && fires() && !walksAway && inRangeMs <= oneThought ? " good" : " wrong")
					<< " walking=" << isWalking << " fires=" << fires() << " walks_away=" << walksAway << " in_range_ms=" << inRangeMs << std::endl;
			}

			// A click on a far enemy in the middle of a swing waits for the swing; only then is the hero sent
			// walking, and it still knows the enemy on arrival. Told to walk in the swing, the hero froze for 3 s.
			void CheckBusyHeroWaits(float x) {
				const auto hero = Spawn(heroTeam, x, "PC_EL_Rogue.Noun");
				const auto near = Spawn(mobTeam, x + 2);
				const auto far = Spawn(mobTeam, x + 14);
				RakNet::CombatData click {};
				click.abilityId = blitzBasicAttack;
				click.abilityRank = 1;
				const auto pursues = [&](uint32_t targetId) {
					click.targetId = targetId;
					return mGame.PursueBeforeCast(hero, click);
				};

				const bool swings = !pursues(near->GetId()) && mGame.UseAbility(hero, click);
				const bool isBusy = !mGame.IsCastReady(hero, click.abilityId, click.abilityRank);
				const bool walksBusy = pursues(far->GetId());
				for (int i = 0; i < 200 && !mGame.IsCastReady(hero, click.abilityId, click.abilityRank); ++i) {
					Wait(20);
				}
				const bool walksFree = pursues(far->GetId());
				const bool runsOnArrival = !pursues(0) && click.targetId == far->GetId();
				mReport << "THREAT busy-hero-waits" << (swings && isBusy && !walksBusy && walksFree && runsOnArrival ? " good" : " wrong")
					<< " swings=" << swings << " busy=" << isBusy << " walks_busy=" << walksBusy
					<< " walks_free=" << walksFree << " runs_on_arrival=" << runsOnArrival << std::endl;
			}

			// Calm, an enemy walks at one speed of its class; once it fights, at the other.
			void CheckRunsInAFight(float x) {
				const auto mob = Spawn(mobTeam, x);
				Wait(oneThought);
				const bool wasCalm = !mob->IsInCombat() && mob->GetWalkingSpeed() == mob->GetAttributeValue(Game::AttributeType::NonCombatSpeed);
				const auto enemy = Spawn(heroTeam, x + 5);
				Wait(1500);
				const bool fights = mob->IsInCombat() && mob->GetWalkingSpeed() == mob->GetAttributeValue(Game::AttributeType::CombatSpeed);
				enemy->SetHealth(0);
				mGame.OnObjectDeath(enemy);
				Wait(oneThought);
				mReport << "THREAT runs-in-a-fight" << (wasCalm && fights && !mob->IsInCombat() ? " good" : " wrong") << " calm=" << wasCalm
					<< " fights=" << fights << " calm_again=" << !mob->IsInCombat() << " speed=" << mob->GetAttributeValue(Game::AttributeType::NonCombatSpeed)
					<< "/" << mob->GetAttributeValue(Game::AttributeType::CombatSpeed) << std::endl;
			}

			// Its behavior asks for the best target until it gets one, without a wait: woken right after the last hero
			// fell, before the AI's next thought, it held up the server for good.
			void CheckFleesFromNobody(float x) {
				const auto mob = Spawn(mobTeam, x);
				const auto hero = Spawn(heroTeam, x + 60); // Far enough for the behavior to wait half a second
				Hit(mob, hero, 10);
				Wait(oneThought);
				Game::BehaviorRunner behavior(*mob);
				behavior.Run("nBehavior_FleeFacing");
				const bool isFleeing = mob->IsInCombat() && mob->GetAI()->GetBestTarget() == hero;

				std::this_thread::sleep_for(std::chrono::milliseconds(700));
				hero->SetHealth(0);
				const auto start = std::chrono::steady_clock::now();
				mGame.GetLua().Update();
				const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
				behavior.Exit();
				mReport << "THREAT flees-from-nobody" << (isFleeing && took < 20 ? " good" : " wrong") << " fleeing=" << isFleeing << " ms=" << took << std::endl;
			}

			// Between its attacks a Mending Tanglid runs about, however close the hero is, and still attacks. It stood still.
			void CheckMovesBetweenAttacks(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto mob = Spawn(mobTeam, x + 4, "VerdanthSpecialTwo.Noun");
				Hit(mob, hero, 1);
				mob->GetAI()->SkipOpening();
				float moved = 0.f;
				bool hasCast = false;
				auto last = mob->GetPosition();
				for (int i = 0; i < 500 && (moved <= 3.f || !hasCast); ++i) { // Its Entangle alone takes four seconds
					Wait(20);
					moved += glm::distance(last, mob->GetPosition());
					last = mob->GetPosition();
					hasCast = hasCast || !mGame.GetLua().GetRunningCasts().Of(mob->GetId()).empty();
				}
				hero->SetHealth(0);
				mReport << "THREAT moves-between-attacks" << (moved > 3.f && hasCast ? " good" : " wrong") << " moved=" << moved << " cast=" << hasCast << std::endl;
			}

			// An enemy's summons leave orbs, as their data says, and a hero's own leave nothing.
			void CheckSummonsDrop(float x) {
				const auto dropsOfWellFrom = [&](const Game::ObjectPtr& owner) {
					const auto well = Spawn(owner->GetTeam(), x, "ZelemGravityOrb.Noun");
					well->SetOwnerObject(owner);
					return Game::EnemyDrops::TypesFrom(*well);
				};
				const auto fromEnemy = dropsOfWellFrom(Spawn(mobTeam, x, "ZelemBoss.Noun")); // It has a player class as well
				const auto fromHero = dropsOfWellFrom(Spawn(heroTeam, x + 500, "PC_EL_Rogue.Noun"));
				const bool good = fromEnemy == std::to_underlying(Game::DropType::Orbs) && fromHero == 0;
				mReport << "THREAT summons-drop" << (good ? " good" : " wrong") << " enemy=" << fromEnemy << " hero=" << fromHero << std::endl;
			}

			// The Verdanth boss cannot be pushed, and at 75 percent of his health calls his spawns to devour them,
			// when no stun holds him either.
			// His data came garbled from the installer, and he had one phase, no passive and no opening.
			void CheckBossDevours(float x) {
				const auto hero = Spawn(heroTeam, x);
				const auto boss = Spawn(mobTeam, x + 10, "VerdanthBoss.Noun");
				const auto isDevouring = [&] { return boss->GetAttributeValue(Game::AttributeType::ImmuneToStunned) > 0; };
				Game::PassiveModifiers(mGame.GetLua()).Start(boss); // As a level does once he is placed
				Hit(boss, hero, 10);
				boss->GetAI()->SkipOpening();
				Wait(oneThought);
				const bool isSteady = boss->GetAttributeValue(Game::AttributeType::ImmuneToKnockback) > 0;
				const bool startsEarly = isDevouring();

				boss->SetHealth(boss->GetMaxHealth() * 0.74f);
				for (int i = 0; i < 500 && !isDevouring(); ++i) {
					Wait(20);
				}
				mReport << "THREAT boss-devours" << (isSteady && !startsEarly && isDevouring() ? " good" : " wrong")
					<< " steady=" << isSteady << " early=" << startsEarly << " devours=" << isDevouring() << std::endl;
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
