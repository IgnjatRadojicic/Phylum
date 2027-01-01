
// Include
#include "itemmeasures.h"

#include "facing.h"
#include "instance.h"
#include "itempowers.h"
#include "locomotion.h"
#include "lua.h"
#include "modifiersystem.h"
#include "noun.h"
#include "object.h"
#include "objectmanager.h"
#include "passivemodifiers.h"

#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <map>
#include <thread>

// Game
namespace Game {
	namespace {
		constexpr const char* mob = "ZelemBasicHybrid.Noun";
		constexpr float durable = 100000;
		constexpr float spotSpacing = 200;
		constexpr int step = 20; // Milliseconds, as all times here

		constexpr int readyAfter = 4000;
		constexpr int castEvery = 40; // One scene after the other
		constexpr int watched = 11000;
		constexpr int strikesEvery = 400;
		constexpr int deathsEvery = 250;
		constexpr int lateDeathsEvery = 800;
		constexpr int looksEvery = 100;
		constexpr int againEvery = 1600;
		constexpr int castsAgain = 5;
		constexpr uint32_t deaths = 6;

		enum class Kind { Plain, Effects, Strikes, Deaths, Critical, Again };
		constexpr std::array<std::pair<Kind, int>, 6> kinds {{ { Kind::Plain, 6 }, { Kind::Effects, 2 }, { Kind::Strikes, 3 }, { Kind::Deaths, 2 }, { Kind::Critical, 3 }, { Kind::Again, 2 } }};
		constexpr std::array kindNames { "plain", "effects", "strikes", "deaths", "critical", "again" };

		// Around the target, away from the way to it
		constexpr std::array<float, 9> ring { 2.f, 3.5f, 5.f, 6.5f, 8.f, 9.5f, 11.f, 13.f, 16.f };

		constexpr std::array<std::pair<AttributeType, const char*>, 12> shown {{
			{ AttributeType::MaxHealth, "MaxHealth" }, { AttributeType::Strength, "Strength" }, { AttributeType::Dexterity, "Dexterity" }, { AttributeType::Mind, "Mind" },
			{ AttributeType::DamageReduction, "DamageReduction" }, { AttributeType::DamageBuff, "DamageBuff" }, { AttributeType::PhysicalDamageIncrease, "PhysicalDamageIncrease" },
			{ AttributeType::EnergyDamageIncrease, "EnergyDamageIncrease" }, { AttributeType::MovementSpeedBuff, "MovementSpeedBuff" }, { AttributeType::AttackSpeedScale, "AttackSpeedScale" },
			{ AttributeType::CooldownScale, "CooldownScale" }, { AttributeType::PetDamage, "PetDamage" }
		}};

		constexpr const char* helpers = R"lua(
			ItemMeasures = {}
			function ItemMeasures.Strike(striker, from, to, amount, isEnergy) -- As if a script of theirs did it
				local caster = nAbility.GetCaster
				nAbility.GetCaster = function() return striker end
				nGameObject.TakeDamage(nGameObject.GetAttributeSnapshot(from), to, { amount, amount }, nDamageTypes.Technology,
					isEnergy and nDamageSources.Energy or nDamageSources.Physical, 0, isEnergy and nDescriptors.IsEnergyDamage or nDescriptors.IsPhysicalDamage)
				nAbility.GetCaster = caster
			end
		)lua";

		struct Scene {
			Kind kind;
			int32_t rank;
			glm::vec3 spot;
			ObjectPtr hero, target, friendBehind, friendNear, friendFar;
			std::vector<ObjectPtr> others, doomed;
			int castAt = 0;
		};

		class Measures {
			public:
				Measures(Instance& game, Lua& lua, const std::string& className) : mGame(game), mLua(lua), mClassName(className) {
					mGame.StartOffline(std::make_shared<SporeNet::User>("items"), [](std::string_view) {});
					mGame.GetCheats().enemiesAreFrozen = true;
					mGame.GetCheats().castsAreFree = true;
					mLua.LoadBuffer(helpers);
				}

				void Run() {
					const auto noun = NounDatabase::Instance().Get(utils::hash_id(mClassName + ".Noun"));
					const auto playerClass = noun ? noun->GetPlayerClassData() : nullptr;
					if (!playerClass) {
						mLua.Trace("ERROR no such hero: " + mClassName);
						return;
					}
					mPlayerClass = playerClass.get();
					mAbility = playerClass->GetAbility(PlayerAbility::Passive);
					std::vector<int32_t> ranks { 0 };
					for (const auto rank : ItemRanks(mAbility)) {
						ranks.push_back(static_cast<int32_t>(rank));
					}
					for (const auto& [kind, times] : kinds) {
						for (const auto rank : ranks) {
							for (int i = 0; i < times; ++i) {
								Build(kind, rank);
							}
						}
					}
					const int end = readyAfter + castEvery * static_cast<int>(mScenes.size()) + watched;
					for (mNow = 0; mNow < end; mNow += step) {
						std::this_thread::sleep_for(std::chrono::milliseconds(step));
						mGame.Update();
						for (auto& scene : mScenes) {
							Play(scene);
						}
					}
				}

			private:
				ObjectPtr Create(const std::string& noun, uint8_t team, const glm::vec3& position, float health = durable) {
					auto object = mGame.GetObjectManager().Create(utils::hash_id(noun));
					object->SetAttributeValue(AttributeType::MaxHealth, health);
					object->SetAttributeValue(AttributeType::MaxMana, durable);
					object->SetHealth(health);
					object->SetMana(durable);
					object->SetTeam(team);
					object->SetPosition(position);
					return object;
				}

				void Build(Kind kind, int32_t rank) {
					Scene scene { .kind = kind, .rank = rank };
					const auto index = static_cast<int>(mScenes.size());
					scene.spot = { -2000.f + spotSpacing * static_cast<float>(index % 20), -2000.f + spotSpacing * static_cast<float>(index / 20), 0.f };
					scene.castAt = readyAfter + castEvery * index;

					scene.hero = Create(mClassName + ".Noun", 1, scene.spot);
					scene.hero->SetPlayerIndex(0);
					if (const auto& attributes = scene.hero->GetAttributeData()) {
						attributes->SetWeaponDamage(10, 10);
					}
					// Chance stays out of it, except where it is what we look at
					scene.hero->SetAttributeValue(AttributeType::CriticalRating, kind == Kind::Critical ? 1000000.f : -1000000.f);
					PassiveModifiers(mLua).Start(scene.hero);

					float distance = 6;
					const auto ability = mLua.GetAbility(mAbility);
					scene.target = Create(mob, 2, scene.spot + glm::vec3(distance, 0, 0));
					if (const float range = ability->GetRange(rank); range > 0) {
						distance = std::min(distance, (range + scene.hero->GetFootprintRadius() + scene.target->GetFootprintRadius()) * .9f);
						scene.target->SetPosition(scene.spot + glm::vec3(distance, 0, 0));
					}
					const auto& at = scene.target->GetPosition();
					// In this scene Goliath's enemies stand too far apart for his usual arc, and Char's have less to fear from rocks
					const bool isSparse = kind == Kind::Critical && mClassName == "PC_TE_Tank2";
					if (kind == Kind::Critical && mClassName == "PC_EL_Mage") {
						scene.target->SetAttributeValue(AttributeType::PhysicalDamageReduction, .5f);
					}
					for (size_t i = 0; i < ring.size(); ++i) {
						if (isSparse) {
							if (i < 3) {
								scene.others.push_back(Create(mob, 2, at + glm::vec3(11.f * static_cast<float>(i + 1), 0, 0)));
							}
							continue;
						}
						const float angle = (i % 2 == 0 ? 1.f : -1.f) * glm::radians(25.f + 9.f * static_cast<float>(i));
						scene.others.push_back(Create(mob, 2, at + ring[i] * glm::vec3(std::cos(angle), std::sin(angle), 0)));
					}
					scene.friendBehind = Create(mob, 1, scene.spot + glm::vec3(-4, 0, 0));
					// Tork's cloud is around him, everything else around the target
					scene.friendNear = Create(mob, 1, mClassName == "PC_LF_shroomTempest" ? scene.spot + glm::vec3(0, 11, 0) : at + glm::vec3(0, 7, 0));
					scene.friendFar = Create(mob, 1, at + glm::vec3(0, -14, 0));
					for (const auto& friendly : { scene.hero, scene.friendBehind, scene.friendNear, scene.friendFar }) {
						friendly->SetHealth(durable / 2); // So that heals show
					}
					if (kind == Kind::Deaths) {
						for (uint32_t i = 0; i < 2 * deaths; ++i) {
							scene.doomed.push_back(Create(mob, 2, scene.spot + glm::vec3(-2, i % 2 == 0 ? 3 : -3, 0), 10));
						}
					}
					std::string who = std::format("SCENE {} rank={} hero={} target={} behind={} near={} far={} castAt={}", kindNames[static_cast<size_t>(kind)], rank, scene.hero->GetId(),
						scene.target->GetId(), scene.friendBehind->GetId(), scene.friendNear->GetId(), scene.friendFar->GetId(), scene.castAt);
					mLua.Trace(who);
					for (const auto& enemy : scene.others) {
						enemy->SetAttributeValue(AttributeType::Immobilized, 1);
						Place(scene, *enemy);
					}
					Place(scene, *scene.target);
					mScenes.push_back(std::move(scene));
				}

				void Place(const Scene& scene, const Object& object) {
					mLua.Trace(std::format("PLACE object={} of={} fromHero={:.2f} fromTarget={:.2f} radius={:.2f}", object.GetId(), scene.hero->GetId(),
						glm::distance(object.GetPosition(), scene.spot), glm::distance(object.GetPosition(), scene.target->GetPosition()), object.GetFootprintRadius()));
				}

				void Use(const Scene& scene, uint32_t ability, int32_t rank, const ObjectPtr& target) {
					RakNet::CombatData cast {};
					cast.abilityId = ability;
					cast.abilityRank = rank;
					cast.targetId = target->GetId();
					cast.cursorPosition = target->GetPosition();
					cast.targetPosition = target->GetPosition();
					if (const auto& locomotion = scene.hero->GetLocomotionData()) {
						locomotion->SetFacing(target->GetPosition());
						scene.hero->SetOrientation(OrientationFromDirection(locomotion->GetFacing()).value_or(scene.hero->GetOrientation()));
					}
					mGame.UseAbility(scene.hero, cast);
				}

				void Strike(const ObjectPtr& from, const ObjectPtr& to, bool isEnergy, float amount = 100) {
					mLua.Trace(std::format("STRIKE object={} by={} energy={} amount={:.0f}", to->GetId(), from->GetId(), isEnergy, amount));
					sol::state_view state(mLua.GetState());
					const sol::protected_function strike = state["ItemMeasures"]["Strike"];
					if (const auto result = strike(from, from->GetId(), to->GetId(), amount, isEnergy); !result.valid()) {
						const sol::error error = result;
						mLua.Trace(std::format("ERROR strike: {}", error.what()));
					}
				}

				void Play(Scene& scene) {
					const int since = mNow - scene.castAt;
					// Pets that an item speaks of
					if (mClassName == "PC_EL_Tank" && (since == -3600 || since == -1800)) {
						Use(scene, mPlayerClass->GetAbility(since < -3000 ? PlayerAbility::Special2 : PlayerAbility::Special3), 1, scene.target);
					}
					if (scene.kind == Kind::Deaths) {
						const int early = since + deathsEvery * static_cast<int>(deaths + 1);
						if (early >= 0 && early % deathsEvery == 0 && early / deathsEvery < static_cast<int>(deaths)) {
							Strike(scene.hero, scene.doomed[early / deathsEvery], false, 1000);
						} else if (since > 0 && since % lateDeathsEvery == 0 && since / lateDeathsEvery <= static_cast<int>(deaths)) {
							Strike(scene.hero, scene.doomed[deaths + since / lateDeathsEvery - 1], false, 1000);
						}
					}
					if (scene.kind == Kind::Effects) {
						if (since == -600 || since == -300) {
							for (const auto& friendly : { scene.hero, scene.friendBehind, scene.friendNear, scene.friendFar }) {
								Put(since == -600 ? "RocketSlow" : "ScopeDebuff", *friendly);
							}
							Put(since == -600 ? "LightSpeedHaste" : "EnrageModifier", *scene.target);
						}
					}
					if (scene.kind == Kind::Strikes && since > -2 * strikesEvery && since % strikesEvery == 0) {
						for (const bool isEnergy : { false, true }) {
							Strike(scene.target, scene.hero, isEnergy);
							Strike(scene.target, scene.friendBehind, isEnergy);
							Strike(scene.hero, scene.target, isEnergy);
						}
					}
					if (scene.kind == Kind::Critical && since > 0 && since % strikesEvery == 0) {
						Strike(scene.hero, scene.target, false);
					}
					if (since == 0 || (scene.kind == Kind::Again && since > 0 && since % againEvery == 0 && since / againEvery <= castsAgain)) {
						Use(scene, mAbility, scene.rank, mClassName == "PC_TE_Mage" ? scene.friendBehind : scene.target);
					}
					if (since > -looksEvery && since % looksEvery == 0) {
						Look(scene);
					}
				}

				void Put(const char* modifier, const Object& on) {
					const bool isOn = mGame.GetModifiers().RequestByGuid(utils::hash_id(modifier), on.GetId(), {}) != 0;
					mLua.Trace(std::format("PUT {} on={} {}", modifier, on.GetId(), isOn));
				}

				// What changed of everybody in the scene since the last look
				void Look(const Scene& scene) {
					for (const auto& object : mGame.GetObjectManager().GetObjectsInRadius(BoundingSphere(scene.spot, spotSpacing / 3), {})) {
						if (object->IsMarkedForDeletion() || !object->GetAttributeData()) {
							continue;
						}
						for (const auto& [attribute, name] : shown) {
							const float value = object->GetAttributeValue(attribute);
							auto [known, isNew] = mKnown.try_emplace({ object->GetId(), attribute }, value);
							if (isNew || std::abs(known->second - value) > .001f) {
								known->second = value;
								mLua.Trace(std::format("VALUE object={} of={} {}={:.3f}", object->GetId(), scene.hero->GetId(), name, value));
							}
						}
						const float health = object->GetHealth();
						auto [before, isFirst] = mHealth.try_emplace(object->GetId(), health);
						if (health > before->second + .5f) {
							mLua.Trace(std::format("HEALED object={} of={} by={:.1f}", object->GetId(), scene.hero->GetId(), health - before->second));
						}
						before->second = health;
						const auto& at = object->GetPosition();
						auto [known, isNew] = mPlaces.try_emplace(object->GetId(), at);
						if (isNew || glm::distance(known->second, at) > .5f) {
							known->second = at;
							mLua.Trace(std::format("AT object={} of={} fromHero={:.2f} fromSpot={:.2f} health={:.0f}", object->GetId(), scene.hero->GetId(),
								glm::distance(at, scene.hero->GetPosition()), glm::distance(at, scene.spot), object->GetHealth()));
						}
					}
				}

				Instance& mGame;
				Lua& mLua;
				std::string mClassName;
				const PlayerClass* mPlayerClass = nullptr;
				uint32_t mAbility = 0;
				std::vector<Scene> mScenes;
				std::map<std::pair<uint32_t, AttributeType>, float> mKnown;
				std::map<uint32_t, glm::vec3> mPlaces;
				std::map<uint32_t, float> mHealth;
				int mNow = 0;
		};
	}

	void ItemMeasures::Run(Instance& game, Lua& lua, const std::string& className) {
		Measures(game, lua, className).Run();
	}
}
