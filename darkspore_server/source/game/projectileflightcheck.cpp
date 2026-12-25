
// Include
#include "projectileflightcheck.h"

#include "instance.h"
#include "lua.h"
#include "object.h"
#include "objectmanager.h"
#include "rewarddrops.h"

#include "sporenet/user.h"

#include "utils/functions.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

namespace {
	// Follows the loop the game's own projectile script uses: wait, take a hit, and go on with
	// the range left if the shot pierces.
	constexpr const char* fireShot = R"lua(
		function FlightCheckLob(agent, projectile, x, y, z, height, flightTime, landing, ...)
			local rest = { ... }
			nThread.Create(projectile, function()
				landing.x, landing.y, landing.z = nThread.WaitForLobbedProjectile(agent, projectile, x, y, z, height, flightTime, 0, unpack(rest))
				landing.done = true
			end)
		end

		function FlightCheckFire(agent, projectile, piercing, speed, range, hits)
			nThread.Create(projectile, function()
				local remaining = range
				repeat
					local hit, hasHit, x, y, z, left = nThread.WaitForProjectile(agent, projectile, {
						mDirection = { 1, 0, 0 },
						mSpeed = speed,
						mRange = remaining,
						mPiercing = piercing
					})
					if hit ~= kObjIDNone then
						hits[#hits + 1] = hit
					end
					-- The thorn rings go by this alone: a creature counts, the end of the range does not.
					if hasHit ~= (hit ~= kObjIDNone or left > 0) then
						hits.wrongAnswer = true
					end
					remaining = left
				until hit == kObjIDNone or not piercing
				hits.done = true
			end)
		end

		function FlightCheckMiss(agent, projectile, x, y, speed, range, ended)
			nThread.Create(projectile, function()
				nThread.WaitForProjectile(agent, projectile, { mDirection = { x, y, 0 }, mSpeed = speed, mRange = range })
				ended[#ended + 1] = projectile
			end)
		end

		-- As Andromeda's repulsion wave does to an enemy's shot, and SRS-42's rockets.
		function FlightCheckTurn(projectile, team, speed)
			nGameObject.SetLinearVelocity(projectile, -speed, 0, 0)
			nGameObject.SetInitialDirection(projectile, -1, 0, 0)
			nGameObject.SetTeam(projectile, team)
			nPhysics.ForceClientUpdate(projectile)
		end

		function FlightCheckShootDown(projectile)
			nGameObject.TriggerFalseCollision(projectile)
		end
	)lua";

	constexpr float tickSeconds = 0.05f;
	constexpr int maximumTicks = 600;
	constexpr float laneSpacing = 100.f;
	constexpr uint8_t shooterTeam = 1;
	constexpr uint8_t enemyTeam = 2;

	struct Mob {
		glm::vec2 position;
		uint8_t team = enemyTeam;
		// A shot passes a mob that wins a roll against Incorporeal, or has Intangible (0xa2f7f0).
		float incorporeal = 0;
		float intangible = 0;
		// A squad hero that is not deployed.
		bool isInReserve = false;
	};

	// What happens to a shot in flight, a quarter of a second after it starts.
	enum class Fate { Flies, IsTurned, IsShotDown };

	struct Shot {
		std::string name;
		bool piercing = false;
		float speed = 20;
		float range = 30;
		std::vector<Mob> mobs;
		// Indexes into mobs, in the order they should be hit.
		std::vector<size_t> expected;
		Fate fate = Fate::Flies;
		// Where the shooter stands; mobs are not relative to it.
		glm::vec2 from {};
	};

	std::vector<Shot> GetShots() {
		const glm::vec2 stack(10, 0);
		return {
			{ "stacked-normal-hits-one", false, 20, 30, { { stack }, { stack }, { stack } }, { 0 } },
			{ "stacked-piercing-hits-all-once", true, 20, 30, { { stack }, { stack }, { stack } }, { 0, 1, 2 } },
			{ "line-piercing-nearest-first", true, 20, 30, { { { 21, 0 } }, { { 7, 0 } }, { { 14, 0 } } }, { 1, 2, 0 } },
			{ "nearest-wins-for-normal-shot", false, 20, 30, { { { 21, 0 } }, { { 7, 0 } } }, { 1 } },
			{ "fast-shot-cannot-skip-a-mob", false, 600, 90, { { { 10, 0 } } }, { 0 } },
			{ "mob-beside-path-is-missed", false, 20, 30, { { { 10, 20 } } }, {} },
			{ "mob-past-range-is-missed", false, 20, 8, { { { 25, 0 } } }, {} },
			{ "ally-is-not-hit", false, 20, 30, { { stack, shooterTeam } }, {} },
			{ "intangible-mob-is-passed", false, 20, 30, { { { 7, 0 }, enemyTeam, 0, 1 }, { { 14, 0 } } }, { 1 } },
			{ "incorporeal-mob-is-passed", false, 20, 30, { { { 7, 0 }, enemyTeam, 1, 0 }, { { 14, 0 } } }, { 1 } },
			{ "hero-in-reserve-is-passed", false, 20, 30, { { { 7, 0 }, enemyTeam, 0, 0, true }, { { 14, 0 } } }, { 1 } },
			{ "turned-shot-hits-its-own-side", false, 20, 30, { { { 14, 0 } }, { { 2, 0 }, shooterTeam } }, { 1 }, Fate::IsTurned },
			{ "downed-shot-hits-nobody", false, 20, 30, { { { 14, 0 } } }, {}, Fate::IsShotDown },
			// 1-2 and 2-3 have ground this far out, where nothing used to be found.
			{ "mob-far-out-is-hit", false, 20, 30, { { { -3990, 0 } } }, { 0 }, Fate::Flies, { -4000, 0 } }
		};
	}

	void Wait(Game::Instance& game, int milliseconds) {
		for (int waited = 0; waited < milliseconds; waited += 20) {
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
			game.Update();
		}
	}

	// A finished thread goes back to the pool, so its object must let go of it, or the object
	// could be refused a cast by a thread that now belongs to something else.
	void CheckThreadsAreReleased(Game::Instance& game, Game::Lua& lua, uint32_t mobNoun, std::ostream& report) {
		sol::state_view state(lua.GetState());
		lua.LoadBuffer(R"lua(
			function FlightCheckShortThread(object)
				nThread.CreateThreadForObject(object, function()
					nThread.WaitForXSeconds(0.1)
				end)
			end
		)lua");
		sol::protected_function start = state["FlightCheckShortThread"];

		// More at once than the pool keeps, so some threads are deleted, not reused.
		constexpr size_t threadCount = 300;
		std::vector<Game::ObjectPtr> mobs;
		for (size_t index = 0; index < threadCount; ++index) {
			auto mob = game.GetObjectManager().Create(mobNoun);
			mob->SetPosition(glm::vec3(index * 3.f, -3000, 0));
			mobs.push_back(mob);
			start(mob->GetId());
		}

		const auto waiting = std::count_if(mobs.begin(), mobs.end(), [](const auto& mob) { return mob->GetLuaThread() != nullptr; });
		Wait(game, 400);
		const auto leftOver = std::count_if(mobs.begin(), mobs.end(), [](const auto& mob) { return mob->GetLuaThread() != nullptr; });

		// Every mob can use a thread again, so none points at a deleted one.
		for (const auto& mob : mobs) {
			start(mob->GetId());
		}
		Wait(game, 400);

		const bool good = waiting == threadCount && leftOver == 0;
		report << "FLIGHT threads-released-from-objects " << (good ? "good" : "wrong")
			<< " waiting=" << waiting << " leftOver=" << leftOver << "\n";
	}

	// Far from the middle of the map and in odd directions the distance flown is a rounding off the range. Up to half of
	// such misses used to hang at the end of their flight.
	void CheckMissesEnd(Game::Instance& game, Game::Lua& lua, uint32_t shooterNoun, uint32_t projectileNoun, std::ostream& report) {
		constexpr size_t shotCount = 64;
		constexpr float speed = 12;
		constexpr float range = 15;
		constexpr int ticksNeeded = static_cast<int>(range / speed / tickSeconds) + 5;

		auto& objects = game.GetObjectManager();
		sol::state_view state(lua.GetState());
		sol::protected_function fire = state["FlightCheckMiss"];
		sol::table ended = state.create_table();

		const auto shooter = objects.Create(shooterNoun);
		shooter->SetPosition(glm::vec3(-1260.7f, 491.8f, 37.2f));
		shooter->SetTeam(shooterTeam);
		for (size_t index = 0; index < shotCount; ++index) {
			const auto projectile = objects.Create(projectileNoun);
			projectile->SetPosition(shooter->GetPosition());
			projectile->SetTeam(shooterTeam);
			projectile->SetOwnerObject(shooter);
			const auto angle = static_cast<float>(index) * 0.1f;
			fire(shooter->GetId(), projectile->GetId(), std::cos(angle), std::sin(angle), speed, range, ended);
		}
		for (int ticks = 0; ticks < ticksNeeded; ++ticks) {
			objects.Update(tickSeconds);
			lua.Update();
		}
		report << "FLIGHT every-miss-ends " << (ended.size() == shotCount ? "good" : "wrong")
			<< " ended=" << ended.size() << " of=" << shotCount << "\n";
	}

	// The game's own script finds where a shot meets a target that walks on, so the server must say how it walks.
	void CheckAimsAhead(Game::Instance& game, Game::Lua& lua, uint32_t mobNoun, std::ostream& report) {
		constexpr float shotSpeed = 20;
		const glm::vec3 from(0, -5200, 0);
		const auto spawn = [&](const glm::vec3& place) {
			const auto object = game.GetObjectManager().Create(mobNoun);
			object->SetPosition(place);
			return object;
		};
		const auto shooter = spawn(from);
		const auto target = spawn(from + glm::vec3(10, 0, 0));

		sol::state_view state(lua.GetState());
		lua.LoadBuffer(R"lua(require("Lua!TargetUtils.lua"))lua");
		sol::protected_function intercept = state["nTargetUtils"]["InterceptPoint"];
		const auto aim = [&] {
			const std::tuple<bool, float, float, float> meets = intercept(shooter->GetId(), target->GetId(), shotSpeed);
			return glm::vec3(std::get<1>(meets), std::get<2>(meets), std::get<3>(meets));
		};
		const auto standing = aim();
		const auto start = target->GetPosition();
		target->GetLocomotionData()->StartWalk({ start + glm::vec3(0, 50, 0) });
		const auto walking = aim();

		const float shotTime = glm::distance(from, walking) / shotSpeed;
		const float walkTime = glm::distance(start, walking) / target->GetWalkingSpeed();
		const bool good = standing == start && walking.y > start.y + 1 && std::abs(shotTime - walkTime) < 0.01f;
		report << "FLIGHT aims-ahead-of-a-walk " << (good ? "good" : "wrong") << " ahead=" << walking.y - start.y
			<< " shot=" << shotTime << " walk=" << walkTime << "\n";

		// Too fast to be met: the shot goes the greatest angle ahead of it, to the side it walks to.
		constexpr float slowShot = 1, greatestAngle = 20;
		sol::protected_function interceptWithin = state["nTargetUtils"]["InterceptPointMaxAngle"];
		shooter->SetOrientation(glm::angleAxis(glm::radians(-90.f), glm::vec3(0, 0, 1))); // Forward is +Y, the target at +X
		const auto aimAside = [&](float side) {
			target->SetPosition(start);
			target->GetLocomotionData()->StartWalk({ start + glm::vec3(0, side * 50, 0) });
			const std::tuple<float, float, float> meets = interceptWithin(shooter->GetId(), target->GetId(), slowShot, greatestAngle);
			// Only the way there counts: EA's script measures the distance from the middle of the map (nVector.len with six numbers).
			return glm::degrees(std::atan2(std::get<1>(meets) - from.y, std::get<0>(meets) - from.x));
		};
		const float left = aimAside(1), right = aimAside(-1);
		report << "FLIGHT aims-to-the-side-it-walks-to " << (std::abs(left - greatestAngle) < 0.01f && std::abs(right + greatestAngle) < 0.01f ? "good" : "wrong")
			<< " left=" << left << " right=" << right << "\n";
	}

	// Thrown 12 far, 4 high, past or into a mob. Which of them meet it, and how far they bounce, is the client's rule
	// (0xa091c0, 0xa30d60).
	void CheckThrows(Game::Instance& game, Game::Lua& lua, uint32_t mobNoun, uint32_t projectileNoun, std::ostream& report) {
		struct Throw {
			const char* name;
			float mobAt;
			std::vector<sol::object> rest;
			float leastX;
			float mostX;
		};
		sol::state_view state(lua.GetState());
		const auto say = [&state](auto value) { return sol::make_object(state, value); };
		const std::vector<sol::object> bouncing { say(true), say(4), say(0.4f), say(true) };
		const std::vector<Throw> throws {
			{ "throw-stops-at-a-mob", 10, {}, 7, 11.5f },
			{ "throw-at-the-ground-passes-a-mob", 10, { say(true) }, 12, 12 },
			{ "throw-bounces-once-less-than-told", 60, bouncing, 19.4f, 19.6f },
			{ "throw-stops-bouncing-at-a-mob", 14, bouncing, 16.7f, 16.9f },
			{ "throw-that-met-a-mob-does-not-bounce", 10, bouncing, 12, 12 }
		};

		auto& objects = game.GetObjectManager();
		float lane = -6000;
		for (const auto& thrown : throws) {
			lane -= laneSpacing;
			const auto spawn = [&](uint32_t noun, float x, uint8_t team) {
				auto object = objects.Create(noun);
				object->SetPosition(glm::vec3(x, lane, 0));
				object->SetTeam(team);
				return object;
			};
			const auto thrower = spawn(mobNoun, 0, shooterTeam);
			const auto shell = spawn(projectileNoun, 0, shooterTeam);
			shell->SetOwnerObject(thrower);
			spawn(mobNoun, thrown.mobAt, enemyTeam);

			sol::table landing = state.create_table();
			sol::protected_function lob = state["FlightCheckLob"];
			const auto started = lob(thrower->GetId(), shell->GetId(), 12, lane, 0, 4, 1, landing, sol::as_args(thrown.rest));
			for (int ticks = 0; started.valid() && ticks < maximumTicks && !landing.get_or("done", false); ++ticks) {
				objects.Update(tickSeconds);
				lua.Update();
			}
			const float x = landing.get_or("x", -1.f);
			const bool good = x > thrown.leastX - 0.01f && x < thrown.mostX + 0.01f;
			report << "FLIGHT " << thrown.name << (good ? " good" : " wrong") << " landedX=" << x << "\n";
		}
	}

	// The client draws several pictures between two ticks, and one that is thrown without a flight is lost in the first.
	bool HasCreateWithoutFlight(const std::vector<std::string>& packets) {
		const auto created = std::find(packets.begin(), packets.end(), "ObjectCreate");
		return created != packets.end() && std::find(created, packets.end(), "LocomotionDataUpdate") == packets.end();
	}

	// As an obelisk's script drops it: between two ticks.
	void CheckDropsFlyAtOnce(Game::Instance& game, uint32_t mobNoun, const std::vector<std::string>& packets,
		const std::function<void()>& clearPackets, std::ostream& report) {
		const auto source = game.GetObjectManager().Create(mobNoun);
		source->SetPosition(glm::vec3(0, -4200, 0));
		for (const auto& [name, type] : { std::pair("item", Game::DropType::Loot), std::pair("crystal", Game::DropType::Catalysts), std::pair("dna", Game::DropType::DNA) }) {
			clearPackets();
			game.GetRewardDrops().DropOne(*source, type);
			const bool isCreated = std::find(packets.begin(), packets.end(), "ObjectCreate") != packets.end();
			report << "FLIGHT dropped-" << name << "-flies-at-once " << (isCreated && !HasCreateWithoutFlight(packets) ? "good" : "wrong") << "\n";
		}
	}

	// The client flies a shot itself, so this order is what makes it visible and moving.
	void CheckPacketOrder(Game::Instance& game, Game::Lua& lua, const char* abilityName, float lane, uint32_t mobNoun,
		const std::vector<std::string>& packets, const std::function<void()>& clearPackets, std::ostream& report) {
		const auto& ability = lua.GetAbility(abilityName);
		auto& objects = game.GetObjectManager();

		auto caster = objects.Create(mobNoun);
		auto target = objects.Create(mobNoun);
		caster->SetPosition(glm::vec3(0, lane, 0));
		caster->SetTeam(shooterTeam);
		caster->SetAttributeValue(Game::AttributeType::CooldownScale, 1);
		target->SetPosition(glm::vec3(10, lane, 0));
		target->SetTeam(enemyTeam);

		Wait(game, 200);
		clearPackets();

		const float startingHealth = target->GetHealth();
		ability->Tick(caster, target, target->GetPosition(), 1);
		bool isLate = false;
		for (int ticks = 0; ticks < 300 && target->GetHealth() >= startingHealth; ++ticks) {
			Wait(game, 20);
			isLate |= HasCreateWithoutFlight(packets);
		}
		Wait(game, 600);

		const auto find = [&](const char* name, size_t from) {
			return std::find(packets.begin() + std::min(from, packets.size()), packets.end(), name) - packets.begin();
		};
		const size_t created = find("ObjectCreate", 0);
		const size_t effect = find("ServerEvent", created);
		const size_t motion = find("LocomotionDataUpdate", effect);
		const size_t deleted = find("ObjectDelete", motion);
		const auto teleports = std::count(packets.begin(), packets.end(), "ObjectTeleport");

		const bool good = deleted < packets.size() && teleports == 0 && !isLate;
		report << "FLIGHT packets-" << abilityName << (good ? " good" : " wrong") << " teleports=" << teleports << " late=" << isLate << " sent=";
		for (const auto& packet : packets) {
			report << packet << " ";
		}
		report << "\n";
	}
}

// Game
namespace Game {
	// ProjectileFlightCheck
	void ProjectileFlightCheck::Run(Instance& game, Lua& lua, const std::filesystem::path& reportPath) {
		std::ofstream report(reportPath);

		lua.LoadBuffer(fireShot);
		sol::state_view state(lua.GetState());
		sol::protected_function fire = state["FlightCheckFire"];

		auto& objects = game.GetObjectManager();
		const uint32_t mobNoun = utils::hash_id("ZelemBasicHybrid.Noun");
		const uint32_t projectileNoun = utils::hash_id("Ability_Fireball.Noun");

		// The game's own script, from the cast to the hit. Its waits follow the real clock.
		float scriptLane = -500;
		for (const char* abilityName : { "Fireball", "Frostbolt", "HomingFireball", "FireToss", "Trapper_Grenade", "CitadelGrenadeRoll", "VoodooTempestBasic" }) {
			scriptLane -= laneSpacing;
			const auto& ability = lua.GetAbility(abilityName);
			if (!ability) {
				report << "FLIGHT script-" << abilityName << " wrong not found\n";
				continue;
			}

			auto caster = objects.Create(mobNoun);
			auto target = objects.Create(mobNoun);
			caster->SetPosition(glm::vec3(0, scriptLane, 0));
			caster->SetTeam(shooterTeam);
			caster->SetAttributeValue(AttributeType::CooldownScale, 1);
			caster->GetAttributeData()->SetWeaponDamage(6, 12);
			target->SetPosition(glm::vec3(10, scriptLane, 0));
			target->SetTeam(enemyTeam);

			const float startingHealth = target->GetHealth();
			// A second cast while this one runs is allowed since d0348b7, so only
			// the cast itself and the hit are checked.
			const bool cast = ability->Tick(caster, target, target->GetPosition(), 1);
			for (int ticks = 0; ticks < 300 && target->GetHealth() >= startingHealth; ++ticks) {
				std::this_thread::sleep_for(std::chrono::milliseconds(20));
				game.Update();
			}

			const bool good = cast && target->GetHealth() < startingHealth;
			report << "FLIGHT script-" << abilityName << (good ? " good" : " wrong") << " cast=" << cast
				<< " health=" << startingHealth << "->" << target->GetHealth() << "\n";
		}

		// A real lob through the adapter: lands where it was aimed, after its flight time.
		{
			auto thrower = objects.Create(mobNoun);
			auto shell = objects.Create(projectileNoun);
			thrower->SetPosition(glm::vec3(0, -2000, 0));
			shell->SetPosition(glm::vec3(0, -2000, 0));

			sol::table landing = state.create_table();
			sol::protected_function lob = state["FlightCheckLob"];
			auto lobbed = lob(thrower->GetId(), shell->GetId(), 12, -2000, 0, 4, 1, landing);
			if (!lobbed.valid()) {
				sol::error error = lobbed;
				report << "FLIGHT lob-lands-on-target wrong " << error.what() << "\n";
			} else {
				int ticks = 0;
				float highest = 0;
				for (; ticks < maximumTicks && !landing.get_or("done", false); ++ticks) {
					objects.Update(tickSeconds);
					lua.Update();
					highest = std::max(highest, shell->GetPosition().z);
				}

				const float landedX = landing.get_or("x", 0.f);
				const bool good = landing.get_or("done", false) && landedX == 12 && highest > 3.5f && highest < 4.5f && ticks >= 19 && ticks <= 22;
				report << "FLIGHT lob-lands-on-target " << (good ? "good" : "wrong") << " ticks=" << ticks
					<< " landedX=" << landedX << " highest=" << highest << "\n";
			}
		}

		CheckAimsAhead(game, lua, mobNoun, report);

		float lane = 0;
		for (const auto& shot : GetShots()) {
			lane += laneSpacing;

			const auto spawn = [&](uint32_t noun, const glm::vec2& at, uint8_t team) {
				auto object = objects.Create(noun);
				if (object) {
					object->SetPosition(glm::vec3(at.x, at.y + lane, 0));
					object->SetTeam(team);
				}
				return object;
			};

			auto shooter = spawn(mobNoun, shot.from, shooterTeam);
			auto projectile = spawn(projectileNoun, shot.from, shooterTeam);
			if (!shooter || !projectile || !projectile->HasLocomotionData()) {
				report << "FLIGHT " << shot.name << " wrong could not create objects\n";
				continue;
			}
			projectile->SetOwnerObject(shooter);

			std::vector<uint32_t> expected;
			std::vector<uint32_t> mobIds;
			for (const auto& mob : shot.mobs) {
				auto object = spawn(mobNoun, mob.position, mob.team);
				if (object) {
					object->SetAttributeValue(Game::AttributeType::Incorporeal, mob.incorporeal);
					object->SetAttributeValue(Game::AttributeType::Intangible, mob.intangible);
					object->SetInSquadReserve(mob.isInReserve);
				}
				mobIds.push_back(object ? object->GetId() : 0);
			}
			for (size_t index : shot.expected) {
				expected.push_back(mobIds[index]);
			}

			sol::table hits = state.create_table();
			auto fired = fire(shooter->GetId(), projectile->GetId(), shot.piercing, shot.speed, shot.range, hits);
			if (!fired.valid()) {
				sol::error error = fired;
				report << "FLIGHT " << shot.name << " wrong " << error.what() << "\n";
				continue;
			}

			const auto strike = [&](const sol::protected_function_result& result) {
				if (!result.valid()) {
					const sol::error error = result;
					report << "FLIGHT " << shot.name << " wrong " << error.what() << "\n";
				}
			};

			int ticks = 0;
			for (; ticks < maximumTicks && !hits.get_or("done", false); ++ticks) {
				if (ticks == 5 && shot.fate == Fate::IsTurned) {
					strike(sol::protected_function(state["FlightCheckTurn"])(projectile->GetId(), enemyTeam, shot.speed));
				} else if (ticks == 5 && shot.fate == Fate::IsShotDown) {
					strike(sol::protected_function(state["FlightCheckShootDown"])(projectile->GetId()));
				}
				objects.Update(tickSeconds);
				lua.Update();
			}

			std::vector<uint32_t> actual;
			for (size_t index = 1; index <= hits.size(); ++index) {
				actual.push_back(hits.get<uint32_t>(index));
			}

			const bool finished = hits.get_or("done", false) && !hits.get_or("wrongAnswer", false);
			report << "FLIGHT " << shot.name << (finished && actual == expected ? " good" : " wrong")
				<< " ticks=" << ticks << " finished=" << finished << " stoppedAtX=" << projectile->GetPosition().x << " hits=";
			for (uint32_t id : actual) {
				report << id << " ";
			}
			report << "expected=";
			for (uint32_t id : expected) {
				report << id << " ";
			}
			report << "\n";
		}

		CheckThrows(game, lua, mobNoun, projectileNoun, report);
		CheckMissesEnd(game, lua, mobNoun, projectileNoun, report);
		CheckThreadsAreReleased(game, lua, mobNoun, report);

		// The observer outlives this check, so it shares the list instead of borrowing it.
		auto packets = std::make_shared<std::vector<std::string>>();
		game.StartOffline(std::make_shared<SporeNet::User>("offline"), [packets](std::string_view packet) {
			packets->emplace_back(packet);
		});

		const auto clearPackets = [packets] { packets->clear(); };
		CheckPacketOrder(game, lua, "Fireball", -4000, mobNoun, *packets, clearPackets, report);
		CheckPacketOrder(game, lua, "FireToss", -4100, mobNoun, *packets, clearPackets, report);
		CheckDropsFlyAtOnce(game, mobNoun, *packets, clearPackets, report);
	}
}
