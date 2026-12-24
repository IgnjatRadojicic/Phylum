
// Include
#include "lua.h"

#include "instance.h"
#include "squadoverdrive.h"
#include "nearbyspot.h"
#include "objectmanager.h"
#include "projectilemotion.h"
#include "castpayment.h"
#include "damageevents.h"
#include "damagesteal.h"
#include "actionevents.h"
#include "serverevent.h"
#include "scripttriggervolumes.h"
#include "finitevector.h"
#include "gamefile.h"

#include "sporenet/user.h"
#include "utils/functions.h"
#include "utils/log.h"

#include <glm/gtc/constants.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/compatibility.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <filesystem>

// Helpers
namespace {
	auto& LuaGetGame(sol::this_state L) {
		Game::Instance& game = sol::state_view(L)["Game"]["Instance"];
		return game;
	}

	// A cast's thread has its ability in its own globals. A raw read, so a thread with none
	// (a modifier's) is not counted as a missing script function.
	Game::Ability* LuaGetAbility(sol::this_state L) {
		sol::optional<Game::Ability*> ability = sol::state_view(L).globals().raw_get<sol::optional<Game::Ability*>>("_ABILITY");
		return ability.value_or(nullptr);
	}

	auto LuaGetPlayer(const Game::Instance& instance, sol::object& value) {
		Game::PlayerPtr result;
		if (value.valid()) {
			// Scripts can pass a pointer or an id, and an unchecked cast of the wrong one crashes.
			if (value.is<Game::PlayerPtr>()) {
				result = value.as<Game::PlayerPtr>();
			} else if (value.is<uint8_t>()) {
				result = instance.GetPlayerByIndex(value.as<uint8_t>());
			}
		}
		return result;
	}

	auto LuaGetObject(const Game::ObjectManager& objectManager, sol::object& value) {
		Game::ObjectPtr result;
		if (value.valid()) {
			// Scripts can pass a pointer or an id, and an unchecked cast of the wrong one crashes.
			if (value.is<Game::ObjectPtr>()) {
				result = value.as<Game::ObjectPtr>();
			} else if (value.is<uint32_t>()) {
				result = objectManager.Get(value.as<uint32_t>());
			}
		}
		return result;
	}

	// Scripts give a point as a vector or as a plain list of three numbers (the targeted AOE template
	// notifies its aoeEffect at {x, y, z}). Anything else leaves the point as it was.
	void LuaReadPoint(const sol::object& value, glm::vec3& point) {
		if (value.is<glm::vec3>()) {
			point = value.as<glm::vec3>();
		} else if (value.get_type() == sol::type::table) {
			const auto list = value.as<sol::table>();
			const sol::optional<float> x = list[1], y = list[2], z = list[3];
			if (x && y && z) {
				point = glm::vec3(*x, *y, *z);
			}
		}
	}

	// The scripts write an event's object fields both as "objectId" and as "objectID" (the shared nova,
	// targeted AOE and instant cast templates do), so both spellings count.
	uint32_t LuaReadEventObject(const sol::table& event, const char* name, const char* otherSpelling) {
		if (const sol::optional<uint32_t> id = event[name]) {
			return *id;
		}
		const sol::optional<uint32_t> id = event[otherSpelling];
		return id.value_or(0);
	}

	auto LuaGetServerEvent(const Game::ObjectManager& objectManager, const sol::table& value) {
		Game::ServerEvent serverEvent;
		serverEvent.mServerEventDef = value.get_or<uint32_t>("asset", 0);
		serverEvent.mObjectId = LuaReadEventObject(value, "objectId", "objectID");
		serverEvent.mSimpleSwarmEffectId = value.get_or<uint32_t>("simpleSwarmEffectID", 0);

		LuaReadPoint(value["position"], serverEvent.mPosition);
		LuaReadPoint(value["facing"], serverEvent.mFacing);
		LuaReadPoint(value["targetPoint"], serverEvent.mTargetPoint);

		const auto& object = objectManager.Get(serverEvent.mObjectId);
		if (object) {
			serverEvent.mSecondaryObjectId = LuaReadEventObject(value, "secondaryObjectId", "secondaryObjectID");
			serverEvent.mAttackerId = value.get_or<uint32_t>("attackerId", 0);

			serverEvent.mRemove = value.get_or<bool>("remove", 0);
			serverEvent.mHardStop = value.get_or<bool>("hardStop", 0);
			serverEvent.mForceAttach = value.get_or<bool>("bForceAttach", 0);
			serverEvent.mCritical = value.get_or<bool>("bCritical", 0);
		} else {
			serverEvent.mObjectId = 0;
		}

		return serverEvent;
	}

	auto LuaGetProjectileParameters(const sol::table& value) {
		Game::ProjectileParameters parameters;

		// Scripts give a direction as a plain list of three numbers
		if (sol::optional<sol::table> direction = value["mDirection"]; direction) {
			parameters.mDirection = glm::vec3(direction->get_or<float>(1, 0), direction->get_or<float>(2, 0), direction->get_or<float>(3, 0));
		}

		parameters.mJinkInfo = value.get_or<uint32_t>("mJinkInfo", 0);

		parameters.mSpeed = value.get_or<float>("mSpeed", 0);
		parameters.mAcceleration = value.get_or<float>("mAcceleration", 0);
		parameters.mRange = value.get_or<float>("mRange", 0);
		parameters.mSpinRate = value.get_or<float>("mSpinRate", 0);
		parameters.mHomingDelay = value.get_or<float>("mHomingDelay", 0);
		parameters.mTurnRate = value.get_or<float>("mTurnRate", 0);
		parameters.mTurnAcceleration = value.get_or<float>("mTurnAcceleration", 0);
		parameters.mEccentricity = value.get_or<float>("mEccentricity", 0);
		parameters.mCombatantSweepHeight = value.get_or<float>("mCombatantSweepHeight", 0);

		parameters.mProjectileFlags = value.get_or<uint8_t>("mProjectileFlags", 0);

		parameters.mPiercing = value.get_or<bool>("mPiercing", 0);
		parameters.mIgnoreGroundCollide = value.get_or<bool>("mIgnoreGroundCollide", 0);
		parameters.mIgnoreCreatureCollide = value.get_or<bool>("mIgnoreCreatureCollide", 0);

		return parameters;
	}
}

// LuaFunction
namespace LuaFunction {
	// nMathUtil
	namespace nMathUtil {
		auto TransformVector(const glm::vec3& v, const glm::quat& q) {
			return q * v;
		}

		auto RotateVectorByAxisAngle(const glm::vec3& v, const glm::vec3& axis, float angle) {
			return v * glm::angleAxis(angle, axis);
		}

		auto CircleIntersectsArc(const glm::vec3& position, float radius, float arcX, float arcY, float arcFacingX, float arcFacingY, float arcLength, float arcAngle) {
			const auto somefunc = [](const glm::vec2& position, const glm::vec2& arc_position, glm::vec2 other) {
				auto delta = other - arc_position;
				auto something = (position - arc_position) * delta;

				auto var = something.x + something.y;
				auto var2 = glm::length2(something);
				if (var >= 0 && var2 >= var) {
					var /= var2;
					other = delta * var + arc_position;
				}

				return glm::length(position - other);
			};

			auto arcPosition = glm::vec2(arcX, arcY);
			auto delta = glm::vec2(position) - arcPosition;
			auto value = glm::length(delta);
			if (value < (arcLength + radius)) {

				delta = (1.f / value) * delta;
				delta.x *= arcFacingX;
				delta.y *= arcFacingY;

				arcAngle *= 0.5f;
				if (arcAngle <= glm::acos(delta.x + delta.y)) {
					glm::vec2 facingLength = glm::vec2(arcFacingX, arcFacingY) * arcLength;

					float arcCos = glm::cos(arcAngle);
					float arcSin = glm::sin(arcAngle);
					if (position.z <= somefunc(position, arcPosition, {
						(arcCos * facingLength.x) - (arcSin * facingLength.y) + arcX,
						(arcCos * facingLength.y) + (arcSin * facingLength.x) + arcY
					})) {
						float arcCosNeg = glm::cos(-arcAngle);
						float arcSinNeg = glm::sin(-arcAngle);
						if (position.z <= somefunc(position, arcPosition, {
							(arcCosNeg * facingLength.x) - (arcSinNeg * facingLength.y) + arcX,
							(arcCosNeg * facingLength.y) + (arcSinNeg * facingLength.x) + arcY
						})) {
							return false;
						}
					}
				}
				return true;

			}
			return false;
		}
	}

	// nObjectManager
	auto nObjectManager_GetObject(sol::this_state L, uint32_t id) {
		auto& game = LuaGetGame(L);
		return game.GetObjectManager().Get(id);
	}

	auto nObjectManager_CreateObject(sol::this_state L, uint32_t noun, glm::vec3 position) {
		auto& game = LuaGetGame(L);

		auto object = game.GetObjectManager().Create(noun);
		if (object) {
			object->SetPosition(position);
			game.SendObjectUpdate(object); // create and update the object
			game.GetLua().Trace(std::format("OBJECT object={} noun={:#010x} at={:.1f},{:.1f},{:.1f} by script",
				object->GetId(), noun, position.x, position.y, position.z));
		}

		return object;
	}

	// Trigger volumes for scripts (ScriptTriggerVolumes). A missing callback comes as false.
	Game::ScriptTriggerCallbacks LuaTriggerCallbacks(const sol::object& enter, const sol::object& exit, const sol::object& stay) {
		auto callback = [](const sol::object& value) {
			return value.is<sol::function>() ? sol::main_function(value.as<sol::function>()) : sol::main_function();
		};
		return { callback(enter), callback(exit), callback(stay) };
	}

	uint32_t AddTriggerVolume(sol::this_state L, const Game::TriggerArea& shape, Game::ScriptTriggerCallbacks callbacks, uint32_t ownerId = 0) {
		auto* volumes = LuaGetGame(L).GetTriggerVolumes();
		return volumes ? volumes->Add(shape, std::move(callbacks), ownerId) : 0u;
	}

	// The volume's handle, or 0 when there is no such object.
	auto nObjectManager_AttachTriggerVolume(sol::this_state L, uint32_t ownerId, float radius, sol::object enter, sol::object exit, sol::object stay) {
		const auto owner = LuaGetGame(L).GetObjectManager().Get(ownerId);
		if (!owner) {
			return 0u;
		}
		const auto shape = Game::TriggerArea::Sphere(owner->GetPosition(), radius);
		return AddTriggerVolume(L, shape, LuaTriggerCallbacks(enter, exit, stay), ownerId);
	}

	auto nObjectManager_CreateTriggerVolume(sol::this_state L, glm::vec3 position, float radius, sol::object enter, sol::object exit, sol::object stay) {
		return AddTriggerVolume(L, Game::TriggerArea::Sphere(position, radius), LuaTriggerCallbacks(enter, exit, stay));
	}

	auto nObjectManager_CreateTriggerVolumeBox(sol::this_state L, glm::vec3 position, glm::vec3 halfSize, glm::vec3 facing, sol::object enter, sol::object exit, sol::object stay) {
		return AddTriggerVolume(L, Game::TriggerArea::Box(position, halfSize, facing), LuaTriggerCallbacks(enter, exit, stay));
	}

	auto nObjectManager_DestroyTriggerVolume(sol::this_state L, uint32_t volume) {
		auto* volumes = LuaGetGame(L).GetTriggerVolumes();
		return volumes && volumes->Remove(volume);
	}

	auto nObjectManager_GetObjectsInRadius(sol::this_state L, glm::vec3 position, float radius, sol::table objectTypes) {
		auto& game = LuaGetGame(L);

		std::vector<Game::NounType> types;
		for (const auto& entry : objectTypes) {
			types.push_back(static_cast<Game::NounType>(entry.second.as<uint32_t>()));
		}

		auto objects = game.GetObjectManager().GetObjectsInRadius(Game::BoundingSphere(position, radius), types);
		auto objectCount = static_cast<int>(objects.size());

		auto result = sol::state_view(L).create_table(objectCount, 0);
		for (int i = 0; i < objectCount; ++i) {
			result[i + 1] = objects[i];
		}

		return result;
	}

	// Nearest first, so a beam that stops at the first hit can take the first entry.
	auto nObjectManager_GetObjectsAlongLine(sol::this_state L, glm::vec3 from, glm::vec3 to, float radius, sol::table objectTypes) {
		auto& game = LuaGetGame(L);
		const auto& objectManager = game.GetObjectManager();

		std::vector<Game::NounType> types;
		for (const auto& entry : objectTypes) {
			types.push_back(static_cast<Game::NounType>(entry.second.as<uint32_t>()));
		}

		const auto hits = objectManager.SweepObjects(from, to, glm::vec3(std::max(0.f, radius)), types, 0, nullptr);
		auto result = sol::state_view(L).create_table(static_cast<int>(hits.size()), 0);
		int index = 0;
		for (const auto& hit : hits) {
			if (auto object = objectManager.Get(hit.id)) {
				result[++index] = object;
			}
		}

		return result;
	}

	// The new creature's id, or 0. A direction turns it to face that way, taking +Y as forward
	// (approximate); without one it keeps the default orientation.
	auto nObjectManager_CreateCreature(sol::this_state L, uint32_t nounId, glm::vec3 position, sol::optional<glm::vec3> direction) {
		auto& game = LuaGetGame(L);

		glm::quat orientation = glm::identity<glm::quat>();
		if (direction) {
			const glm::vec3 flat(direction->x, direction->y, 0.f);
			if (glm::length(flat) > 0.0001f) {
				orientation = glm::rotation(glm::vec3(0.f, 1.f, 0.f), glm::normalize(flat));
			}
		}

		const auto object = game.SpawnCreature(nounId, position, orientation);
		return object ? object->GetId() : 0u;
	}

	auto nObjectManager_GetObjectsInRadius_SortedByDistance(sol::this_state L, glm::vec3 position, float radius, sol::table objectTypes) {
		auto& game = LuaGetGame(L);

		std::vector<Game::NounType> types;
		for (const auto& entry : objectTypes) {
			types.push_back(static_cast<Game::NounType>(entry.second.as<uint32_t>()));
		}

		auto objects = game.GetObjectManager().GetObjectsInRadius(Game::BoundingSphere(position, radius), types);
		auto objectCount = static_cast<int>(objects.size());
		std::sort(objects.begin(), objects.end(), [&position](const auto& lhs, const auto& rhs) {
			return glm::distance(position, lhs->GetPosition()) < glm::distance(position, rhs->GetPosition());
		});

		auto result = sol::state_view(L).create_table(objectCount, 0);
		for (int i = 0; i < objectCount; ++i) {
			result[i + 1] = objects[i];
		}

		return result;
	}

	// Locomotion
	namespace Locomotion {
		auto On(sol::this_state L, sol::object objectValue, sol::variadic_args args) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {

			}
		}

		// The client's move-goal setters raise StartedNewAction on the mover (0xa148c0, 0xa149c0):
		// MoveToObject, MoveToCircleEdge and MoveToPointWithinRange. Sleeping Cloud's channel ends on it.
		void RaiseStartedNewAction(Game::Instance& game, const Game::ObjectPtr& object) {
			if (auto events = game.GetActionEvents()) {
				events->StartedNewAction(object->GetId());
			}
		}

		// A position a script worked out that is not a number moves nothing (see finitevector.h). It is
		// traced with the script's stack, so the script that made it can be found.
		bool AcceptScriptPosition(sol::this_state L, Game::Instance& game, const char* function, const Game::ObjectPtr& object, const glm::vec3& position) {
			if (Game::IsFinite(position)) {
				return true;
			}

			std::string stack;
			sol::protected_function traceback = sol::state_view(L)["debug"]["traceback"];
			if (traceback.valid()) {
				if (auto result = traceback(); result.valid() && result.get_type() == sol::type::string) {
					stack = result.get<std::string>();
					std::replace(stack.begin(), stack.end(), '\n', '|');
				}
			}

			game.GetLua().Trace(std::format("BAD POSITION {} object={} at={},{},{} {}", function, object->GetId(), position.x, position.y, position.z, stack));
			return false;
		}

		// Darkspore.exe 0xa099c0: a position, then the direction to face from there.
		auto TeleportAndFace(sol::this_state L, sol::object objectValue, glm::vec3 position, glm::vec3 direction) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				if (!AcceptScriptPosition(L, game, "TeleportAndFace", object, position)) {
					return;
				}

				object->SetInputSyncStamp(object->GetInputSyncStamp() + 1);

				// SetFacing used to follow SetGoalPosition here and put the goal back where the object
				// stood, so it never moved.
				const auto& locomotion = object->GetLocomotionData();
				locomotion->TeleportAndFace(position, direction);
				game.MoveObject(object, *locomotion);
			}
		}

		auto TeleportObject(sol::this_state L, sol::object objectValue, glm::vec3 position, sol::optional<bool> faceTheWay) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				if (!AcceptScriptPosition(L, game, "TeleportObject", object, position)) {
					return;
				}

				const auto& locomotion = object->GetLocomotionData();
				const auto direction = position - object->GetPosition();
				game.TeleportObject(object, position); // TeleportAndFace breaks no roots

				if (faceTheWay.value_or(false)) {
					locomotion->SetFacing(direction + object->GetPosition());
				}
			}
		}

		// As the client reads it (Darkspore.exe 0xa09c50): direction, distance, speed, facing, the
		// lowest and highest jump and the distance that reaches the highest. True when it starts.
		auto JumpInDirection(sol::this_state L, sol::object objectValue, glm::vec3 direction, float distance, float speed,
			sol::optional<float> faceX, sol::optional<float> faceY, sol::optional<float> faceZ,
			sol::optional<float> minHeight, sol::optional<float> maxHeight, sol::optional<float> rangeToHitMaxHeight
		) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object || !object->HasLocomotionData() || !AcceptScriptPosition(L, game, "JumpInDirection", object, direction * distance)) {
				return false;
			}

			// The client takes both ends on the ground (GetGroundPosition 0xa0aff0, and its jump 0xa15240
			// snaps to it), so a jump goes across the ground: a knockback from a caster standing higher
			// points down.
			const glm::vec3 across(direction.x, direction.y, 0.f);
			const glm::vec3 facing = faceX ? glm::vec3(*faceX, faceY.value_or(0.f), faceZ.value_or(0.f)) : across;
			const auto& locomotion = object->GetLocomotionData();
			const auto* arc = locomotion->Jump(across, distance, speed, facing,
				minHeight.value_or(0.f), maxHeight.value_or(0.f), rangeToHitMaxHeight.value_or(0.f), true);
			if (!arc) {
				// Against a wall it starts and lands on the spot, which the client counts as a jump too.
				return distance > 0 && speed > 0 && glm::length(across) > 0;
			}

			// A knockback faces its target back at the attacker while it flies (the script's -dir).
			game.SendObjectJump(object, *arc, facing, speed, minHeight.value_or(0.f), maxHeight.value_or(0.f), rangeToHitMaxHeight.value_or(0.f));
			return true;
		}

		// A jump with no height (Darkspore.exe 0xa09bb0).
		auto SlideToPoint(sol::this_state L, sol::object objectValue, glm::vec3 position, float speed) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object || !object->HasLocomotionData() || !AcceptScriptPosition(L, game, "SlideToPoint", object, position)) {
				return false;
			}

			const auto* arc = object->GetLocomotionData()->SlideToPoint(position, speed);
			if (!arc) {
				return false;
			}

			game.SendObjectJump(object, *arc, arc->GetDirection(), speed, 0.f, 0.f, 0.f);
			return true;
		}

		auto MoveToPointExact(sol::this_state L, sol::object objectValue, glm::vec3 position, sol::optional<bool> setSomeFlag) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData() && AcceptScriptPosition(L, game, "MoveToPointExact", object, position)) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->SetGoalPosition(position);

				if (setSomeFlag.value_or(false)) {
					locomotion->SetGoalFlags(locomotion->GetGoalFlags() | 0x800);
				}

				game.MoveObject(object, *locomotion);
			}
		}

		auto MoveToCircleEdge(sol::this_state L, sol::object objectValue, glm::vec3 position, float distance, sol::optional<bool> setSomeFlag) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData() && AcceptScriptPosition(L, game, "MoveToCircleEdge", object, position)) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->SetGoalPositionWithDistance(position, distance);

				if (setSomeFlag.value_or(false)) {
					locomotion->SetGoalFlags(locomotion->GetGoalFlags() | 0x800);
				}

				game.MoveObject(object, *locomotion);
				RaiseStartedNewAction(game, object);
			}
		}

		// The wait for the arrival is in the adapter (nLocomotion.MoveToPointWithinRange).
		auto MoveToPointWithinRange(sol::this_state L, sol::object objectValue, glm::vec3 position, float distance, sol::optional<bool> setSomeFlag) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object || !object->HasLocomotionData() || !AcceptScriptPosition(L, game, "MoveToPointWithinRange", object, position)) {
				return false;
			}

			const auto& locomotion = object->GetLocomotionData();
			locomotion->SetGoalPositionWithDistance(position, distance);
			if (setSomeFlag.value_or(false)) {
				locomotion->SetGoalFlags(locomotion->GetGoalFlags() | 0x800);
			}

			game.MoveObject(object, *locomotion);
			RaiseStartedNewAction(game, object);
			return true;
		}

		auto MoveToObject(sol::this_state L, sol::object objectValue, sol::object targetValue, sol::optional<float> distance, sol::optional<bool> setSomeFlag) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				auto target = LuaGetObject(objectManager, targetValue);
				if (!target) {
					return;
				}

				const auto& locomotion = object->GetLocomotionData();
				// The client's binding (0xa00430) adds the target's radius, and its setter (0xa149c0) adds
				// both radii again, so the target's counts twice. The charge template passes minus its own
				// radius, which leaves two target radii: Roar stopped 1.4 short of that, inside a body it
				// could never reach, and ran in place; Wild Charge's last Stop put the hero inside the mob.
				const float stop = distance.value_or(0.f) + object->GetFootprintRadius() + 2.f * target->GetFootprintRadius();
				locomotion->SetGoalObject(target, stop, false, false);

				if (setSomeFlag.value_or(false)) {
					locomotion->SetGoalFlags(locomotion->GetGoalFlags() | 0x800);
				}

				game.MoveObject(object, *locomotion);
				RaiseStartedNewAction(game, object);
			}
		}

		auto FollowAsPet(sol::this_state L, sol::object objectValue, sol::object targetValue, sol::optional<float> distance) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				auto target = LuaGetObject(objectManager, targetValue);
				if (!target) {
					return false;
				}

				// The client's distance defaults to almost nothing, plus the target's radius (0xa00550).
				const auto& locomotion = object->GetLocomotionData();
				const float stopDistance = distance.value_or(0.000015f) + target->GetFootprintRadius();
				if (locomotion->Follow(target, stopDistance)) {
					game.GetLua().Trace(std::format("FOLLOW object={} target={} distance={:.1f}", object->GetId(), target->GetId(), stopDistance));
					game.MoveObject(object, *locomotion);
				}
				return true;
			}
			return false;
		}

		auto ApplyExternalVelocity(sol::this_state L, sol::object objectValue, glm::vec3 velocity) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->ApplyExternalVelocity(velocity);

				game.MoveObject(object, *locomotion);
			}
		}

		auto ClearExternalVelocity(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->ClearExternalVelocity();

				game.MoveObject(object, *locomotion);
			}
		}

		auto ClearTargetObject(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				// The client only clears the target and sends the movement data (0xa006e0 -> 0xa20210);
				// nothing walks. MoveObject placed a hero that had not moved yet at its unset goal, 0,0,0
				// (QuantumBlink then slid it back from there through the air).
				object->GetLocomotionData()->ClearTargetObject();
			}
		}

		auto FaceObjectDuringMove(sol::this_state L, sol::object objectValue, sol::object targetValue) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				auto target = LuaGetObject(objectManager, targetValue);
				if (!target) {
					return;
				}

				const auto& locomotion = object->GetLocomotionData();
				locomotion->FaceObjectDuringMove(target);

				game.MoveObject(object, *locomotion);
			}
		}

		auto TurnToFace(sol::this_state L, sol::object objectValue, glm::vec3 position, sol::optional<bool> setSomeFlag) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->SetFacing(position);

				if (setSomeFlag.value_or(false)) {
					locomotion->SetGoalFlags(locomotion->GetGoalFlags() | 0x800);
				}
			}
		}

		auto TurnToFaceTargetObject(sol::this_state L, sol::object objectValue, sol::object targetValue) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				auto target = LuaGetObject(objectManager, targetValue);
				if (!target) {
					return;
				}

				const auto& locomotion = object->GetLocomotionData();
				locomotion->TurnToFaceTargetObject(target);
			}
		}

		auto MoveToPointWhileFacingTarget(sol::this_state L, sol::object objectValue, glm::vec3 position, sol::object targetValue) {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object && object->HasLocomotionData()) {
				auto target = LuaGetObject(objectManager, targetValue);
				if (!target) {
					return;
				}

				const auto& locomotion = object->GetLocomotionData();
				locomotion->MoveToPointWhileFacingTarget(position, target);

				game.MoveObject(object, *locomotion);
			}
		}

		auto Stop(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				// A pet's behavior stops it on every update while it waits; one that stands still
				// already has nothing to send. A hero's goal comes from its client, so it always is.
				const auto& locomotion = object->GetLocomotionData();
				if (!object->IsPlayerControlled() && locomotion->IsStopped()) {
					return;
				}
				locomotion->Stop();

				game.MoveObject(object, *locomotion);
			}
		}

		auto GetTargetPosition(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				return locomotion->GetTargetPosition();
			}

			return glm::zero<glm::vec3>();
		}

		auto SetTargetPosition(sol::this_state L, sol::object objectValue, glm::vec3 position) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->SetTargetPosition(position);
			}
		}
	}

	// Object
	namespace Object {
		auto IsValid(sol::this_state L, sol::object objectValue) {
			// object:IsValid() could be useful later.
			if (objectValue.is<Game::ObjectPtr>()) {
				return objectValue.is<Game::ObjectPtr>() && objectValue.as<Game::ObjectPtr>() != nullptr;
			}
			return false;
		}

		auto GetName(sol::this_state L, sol::object objectValue) {
			std::string result;

			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				const auto& noun = object->GetNoun();
				if (noun) {
					result = noun->GetName();
				}
			}

			return result;
		}

		auto GetPrivateTable(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				return game.GetLua().CreatePrivateTable(object->GetId());
			}
			return sol::table(sol::nil);
		}

		auto GetFacing(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object) {
				return glm::zero<glm::vec3>();
			}
			if (object->HasLocomotionData()) {
				const auto& facing = object->GetLocomotionData()->GetFacing();
				if (glm::length(facing) > 0.000001f) {
					return facing;
				}
			}
			// No facing move sent yet: the way it is turned, forward being +Y (as GetRightDirection).
			// Zero here put Sage's saplings right on top of Sage instead of 5 away in a random direction.
			const auto forward = object->GetOrientation() * glm::vec3(0.f, 1.f, 0.f);
			const float length = glm::length(forward);
			return length > 0.000001f ? forward / length : glm::vec3(0.f, 1.f, 0.f);
		}

		// The object's right, its orientation turning the right axis (client 0xa01090 -> 0xa177e0);
		// the axis itself when the turn gives no length. Forward is +Y, so right is +X.
		auto GetRightDirection(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			constexpr glm::vec3 axis(1.f, 0.f, 0.f);
			glm::vec3 right = axis;
			if (object) {
				right = object->GetOrientation() * axis;
				const float length = glm::length(right);
				right = length > 0.000001f ? right / length : axis;
			}
			return std::make_tuple(right.x, right.y, right.z);
		}

		// The turn from the object's facing to the direction of another object, in degrees from 0 to
		// 360, counterclockwise (client 0xa0db10). Nothing when either is missing.
		auto GetObjectAngleDeg(sol::this_state L, sol::object objectValue, sol::object otherValue) -> sol::object {
			auto& game = LuaGetGame(L);
			auto& objectManager = game.GetObjectManager();
			auto object = LuaGetObject(objectManager, objectValue);
			auto other = LuaGetObject(objectManager, otherValue);
			if (!object || !other) {
				return sol::lua_nil;
			}

			const auto delta = other->GetPosition() - object->GetPosition();
			const float length = glm::length(delta);
			const glm::vec3 facing = object->GetOrientation() * glm::vec3(0.f, 1.f, 0.f);
			if (length <= 0.000001f || glm::length(facing) <= 0.000001f) {
				return sol::make_object(L, 0.0);
			}

			const auto direction = delta / length;
			const auto forward = glm::normalize(facing);
			float angle = std::acos(std::clamp(glm::dot(forward, direction), -1.f, 1.f));
			if (glm::cross(forward, direction).z < 0) {
				angle = glm::two_pi<float>() - angle;
			}
			return sol::make_object(L, static_cast<double>(glm::degrees(angle)));
		}

		auto GetFootprintRadius(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				return object->GetFootprintRadius();
			}
			return 0.f;
		}

		auto Move(sol::this_state L, sol::object objectValue, glm::vec3 position, bool teleport) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->HasLocomotionData()) {
				const auto& locomotionData = object->GetLocomotionData();
				locomotionData->SetGoalPosition(position);
				if (teleport) {
					locomotionData->SetGoalFlags(locomotionData->GetGoalFlags() | 0x020);
				}
				game.MoveObject(object, *locomotionData);
			}
		}

		auto SetAnimationState(sol::this_state L, sol::object objectValue, uint32_t animationState, sol::optional<bool> overlay, sol::optional<float> scale) {
			if (animationState == 0) {
				return;
			}

			auto& game = LuaGetGame(L);
			const auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			game.SendAnimationState(object, animationState, overlay.value_or(false), scale.value_or(1.f));
			if (const auto thread = game.GetLua().GetThread(L); object && thread) {
				object->SetAnimationScriptStart(thread->started_ms());
			}
		}

		auto ResetAnimationState(sol::this_state L, sol::object objectValue) {
			// State zero sends the object back to what it was doing.
			auto& game = LuaGetGame(L);
			const auto object = LuaGetObject(game.GetObjectManager(), objectValue);

			// A script started before the one that set the current animation leaves it alone.
			// Lightning Tempest's active lets go of its hero at 2 s and resets it on every shot for
			// 10 s more, which cut a Meteor Strike cast in between at 0.19 s. Darkspin resets that
			// ability's hero once, at its release (gameplay/ability_burst.go).
			if (const auto thread = game.GetLua().GetThread(L);
				object && thread && object->GetAnimationScriptStart() > thread->started_ms()) {
				return;
			}
			game.SendAnimationState(object, 0);
		}

		auto SetAnimationStateToDeath(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			if (const auto object = LuaGetObject(game.GetObjectManager(), objectValue)) {
				game.ShowDeath(object);
			}
		}

		std::tuple<float, float, float> GetHitDirection(const Game::Object& object) {
			const auto& direction = object.GetLastHit().direction;
			return { direction.x, direction.y, direction.z };
		}

		auto SetAnimationStateToAggro(sol::this_state L, sol::object objectValue, sol::optional<bool> subsequent) {
			float duration = 0;

			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object) {
				return duration;
			}

			const auto& noun = object->GetNoun();
			if (!noun) {
				return duration;
			}

			const auto& animations = noun->GetCharacterAnimation();
			if (!animations) {
				return duration;
			}

			uint32_t state;
			if (subsequent.value_or(false)) {
				std::tie(state, duration) = animations->GetAnimationData(Game::CharacterAnimationType::SubsequentAggro);
			} else {
				std::tie(state, duration) = animations->GetAnimationData(Game::CharacterAnimationType::Aggro);
			}

			game.SendAnimationState(object, state);
			return duration;
		}

		// Only when the creature has one; answers how long it lasts (0xa01cd0).
		float SetAnimationStateToEnterPassiveIdle(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			const auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			const auto& noun = object ? object->GetNoun() : nullptr;
			const auto animations = noun ? noun->GetCharacterAnimation() : nullptr;
			if (!animations) {
				return 0.f;
			}
			const auto [state, duration] = animations->GetAnimationData(Game::CharacterAnimationType::EnterPassiveIdle);
			if (state == 0) {
				return 0.f;
			}
			game.SendAnimationState(object, state);
			return duration;
		}

		auto SetGraphicsState(sol::this_state L, sol::object objectValue, uint32_t graphicsState) {
			if (graphicsState == 0) {
				return;
			}

			auto& game = LuaGetGame(L);
			game.SendObjectGfxState(LuaGetObject(game.GetObjectManager(), objectValue), graphicsState);
		}

		auto GetAttributeSnapshot(sol::this_state L, sol::object objectValue) {
			const auto& game = LuaGetGame(L);
			const auto& object = LuaGetObject(game.GetObjectManager(), objectValue);

			if (object && object->GetAttributeSnapshot()) {
				return object->GetAttributeSnapshot();
			}

			Game::AttributesPtr attributes;
			if (object && object->HasAttributeData()) {
				attributes = std::make_shared<Game::Attributes>(*object->GetAttributeData());
				attributes->SetOwnerObject(object);
			}

			return attributes;
		}

		auto SetAttributeSnapshot(sol::this_state L, sol::object objectValue, sol::object attributeSnapshotValue) {
			auto& game = LuaGetGame(L);

			const auto& object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && attributeSnapshotValue.is<Game::AttributesPtr>()) {
				object->SetAttributeSnapshot(attributeSnapshotValue.as<Game::AttributesPtr>());
			}
		}

		auto GetWeaponDamage(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);

			sol::table damageRange = sol::state_view(L).create_table(2);
			if (object && object->HasAttributeData()) {
				const auto& weaponDamage = object->GetAttributeData()->GetWeaponDamage();
				damageRange[1] = std::get<0>(weaponDamage);
				damageRange[2] = std::get<1>(weaponDamage);
			}

			return damageRange;
		}

		auto IsCombatant(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				return object->HasCombatantData();
			}
			return false;
		}

		void SendCooldown(Game::Instance& game, const Game::ObjectPtr& object, uint32_t abilityId, const Game::CooldownSpan& span) {
			game.SendCooldownUpdate(object, abilityId, span.start, span.Duration());
		}

		void SendCooldowns(Game::Instance& game, const Game::ObjectPtr& object, const Game::CooldownTable::Changes& changes) {
			for (const auto& [abilityId, span] : changes) {
				SendCooldown(game, object, abilityId, span);
			}
		}

		// nAbility.ResetAbilityCooldown: the ability's full cooldown at that rank, from now
		auto RestartCooldown(sol::this_state L, sol::object objectValue, uint32_t abilityId, sol::optional<int32_t> rank) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			const auto& ability = game.GetLua().GetAbility(abilityId);
			if (object && ability) {
				const auto milliseconds = Game::CastPayment(*object, *ability, abilityId, rank.value_or(1)).GetCost().cooldownMs;
				SendCooldown(game, object, abilityId, object->GetCooldowns().Start(abilityId, game.GetTime(), milliseconds));
			}
		}

		// nAbility.AddCooldownTime, in milliseconds
		auto ShiftCooldown(sol::this_state L, sol::object objectValue, uint32_t abilityId, double milliseconds) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				if (const auto span = object->GetCooldowns().Shift(abilityId, static_cast<int64_t>(milliseconds))) {
					SendCooldown(game, object, abilityId, *span);
				}
			}
		}

		// nAbility.RemoveCooldownTime: one ability's cooldown, or every one without an ability
		auto ClearCooldown(sol::this_state L, sol::object objectValue, sol::optional<uint32_t> abilityId) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object) {
				return;
			}
			auto& cooldowns = object->GetCooldowns();
			if (!abilityId) {
				SendCooldowns(game, object, cooldowns.ClearAll(game.GetTime()));
			} else if (const auto span = cooldowns.Clear(*abilityId, game.GetTime())) {
				SendCooldown(game, object, *abilityId, *span);
			}
		}

		// nAbility.ScaleCooldownTime: one ability's cooldown, or every one without an ability
		auto ScaleCooldown(sol::this_state L, sol::object objectValue, float scale, sol::optional<uint32_t> abilityId) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object) {
				return;
			}
			auto& cooldowns = object->GetCooldowns();
			if (!abilityId) {
				SendCooldowns(game, object, cooldowns.ScaleAll(game.GetTime(), scale));
			} else if (const auto span = cooldowns.Scale(*abilityId, game.GetTime(), scale)) {
				SendCooldown(game, object, *abilityId, *span);
			}
		}

		auto GetAbilityAttributeValue(sol::this_state L, sol::object objectValue, uint32_t abilityId) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			const auto& ability = game.GetLua().GetAbility(abilityId);
			return object && ability ? object->GetAbilityAttributeValue(*ability) : 0.f;
		}

		// For an ability whose script says when it is paid (nAbility.PayCooldownAndMana). `castFor` is how many seconds
		// it has been cast for by then: its cooldown counts from the start all the same (0x9e0360).
		auto PayForCast(sol::this_state L, sol::object objectValue, uint32_t abilityId, sol::optional<int32_t> rank, sol::optional<float> castFor) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			const auto& ability = game.GetLua().GetAbility(abilityId);
			if (object && ability) {
				const auto span = Game::CastPayment(*object, *ability, abilityId, rank.value_or(1)).Pay(static_cast<uint32_t>(castFor.value_or(0.f) * 1000.f));
				if (span.Duration() > 0) {
					SendCooldown(game, object, abilityId, span);
				}
			}
		}

		auto TakeDamage(sol::this_state L,
			sol::object objectValue,
			sol::object attackerValue,
			sol::object attributeSnapshotValue,
			sol::table damageRange,
			Game::DamageType damageType,
			Game::DamageSource damageSource,
			float damageCoefficient,
			Game::Descriptors descriptors,
			sol::optional<float> damageMultiplier,
			sol::optional<glm::vec3> direction
		) {
			auto& game = LuaGetGame(L);
			const auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			// An attack begun before a swap still names the hero that left.
			if (object && !object->IsInSquadReserve()) {
				auto attacker = LuaGetObject(objectManager, attackerValue);

				Game::AttributesPtr attributes;
				if (attributeSnapshotValue.is<Game::AttributesPtr>()) {
					attributes = attributeSnapshotValue.as<Game::AttributesPtr>();
				}

				Game::CombatEvent combatEvent;
				combatEvent.mTargetId = object->GetId();
				combatEvent.mSourceId = Game::CombatSourceFor(attacker.get());
				combatEvent.mDirection = direction.value_or(glm::zero<glm::vec3>());

				const auto range = Game::ScaleForAttacker(
					attacker.get(), attributes, std::make_tuple(damageRange.raw_get_or(1, 0.f), damageRange.raw_get_or(2, 0.f)),
					damageType, damageSource, damageCoefficient, descriptors);
				auto wentTo = combatEvent.mDirection;
				if (attacker && glm::dot(wentTo, wentTo) <= 0.f) {
					wentTo = object->GetPosition() - attacker->GetPosition();
				}
				const auto& result = object->TakeDamage(
					attributes,
					range,
					damageType,
					damageSource,
					damageCoefficient,
					descriptors,
					damageMultiplier.value_or(1.0f),
					wentTo
				);

				combatEvent.mDeltaHealth = result.damage;
				combatEvent.mAbsorbedAmount = result.absorbed;
				combatEvent.mIntegerHpChange = static_cast<int32_t>(combatEvent.mDeltaHealth);
				combatEvent.mFlags = Game::CombatFlagsFor(result, descriptors);

				game.SendCombatEvent(combatEvent);

				// Which ability or modifier dealt it is not passed in, so those slots stay unknown.
				Game::DamageReport hit;
				hit.victim = object->GetId();
				hit.attacker = attacker ? attacker->GetId() : 0;
				hit.amount = result.damage;
				hit.absorbed = result.absorbed;
				hit.descriptors = static_cast<uint32_t>(descriptors);
				hit.damageType = static_cast<uint32_t>(damageType);
				hit.damageSource = static_cast<uint32_t>(damageSource);
				game.ReportDamage(hit);
				if (result.outcome == Game::HitOutcome::Dodged) {
					game.ReportDodge(hit.victim, hit.attacker);
				}
				if (attacker) {
					Game::DamageSteal(game).Apply(*attacker, attributes, result.damage);
				}
				return std::make_tuple(result.landed, result.damage, result.critical);
			}

			return std::make_tuple(false, 0.f, false);
		}

		auto Heal(sol::this_state L,
			sol::object objectValue,
			sol::object attackerValue,
			sol::object attributeSnapshotValue,
			sol::table healRange,
			float healCoefficient,
			sol::optional<Game::Descriptors> descriptors,
			sol::optional<bool> critical,
			sol::optional<bool> canResurrect
		) {
			auto& game = LuaGetGame(L);
			const auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object) {
				auto attacker = LuaGetObject(objectManager, attackerValue);

				Game::AttributesPtr attributes;
				if (attributeSnapshotValue.is<Game::AttributesPtr>()) {
					attributes = attributeSnapshotValue.as<Game::AttributesPtr>();
				}

				const float healthBefore = object->GetHealth();
				const auto result = object->Heal(
					attributes,
					std::make_tuple(healRange.raw_get_or(1, 0.f), healRange.raw_get_or(2, 0.f)),
					healCoefficient,
					descriptors.value_or(Game::Descriptors::IsBasic),
					critical.value_or(false),
					false
				);

				const auto [amount, isCritical] = result;
				const auto attackerId = attacker ? attacker->GetId() : 0;
				if (amount > 0) {
					game.SendCombatEvent(Game::CombatEvent::Healed(object->GetId(), attackerId, amount, isCritical, healthBefore, object->GetHealth()));
					if (healthBefore <= 0) {
						game.SendCombatEvent(Game::CombatEvent::Revived(object->GetId(), attackerId));
					}
				}
				game.ReportHeal(object->GetId(), attackerId, amount);
				return result;
			}

			return std::make_tuple(0.f, false);
		}

		// Gives the effect's place counted from 0, or -1 when it got none (0xa0b410). The wire counts from 1.
		constexpr int NoEffectPlace = -1;

		int AddEffect(sol::this_state L, sol::object objectValue, sol::object serverEventDef, sol::optional<sol::object> secondaryObjectValue, sol::optional<glm::vec3> targetPointValue) {
			auto& game = LuaGetGame(L);
			const auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (object) {
				uint32_t effect;
				if (serverEventDef.is<uint32_t>()) {
					effect = serverEventDef.as<uint32_t>();
				} else if (serverEventDef.is<std::string>()) {
					effect = utils::hash_id(serverEventDef.as<std::string>());
				} else {
					effect = 0;
				}

				const auto place = object->AddEffect(effect);
				if (!place) {
					return NoEffectPlace;
				}

				Game::ServerEvent serverEvent;
				serverEvent.mServerEventDef = effect;
				serverEvent.mEffectIndex = *place + 1;
				serverEvent.mForceAttach = true;
				serverEvent.mObjectId = object->GetId();

				if (targetPointValue.has_value()) {
					serverEvent.mTargetPoint = targetPointValue.value();
				} else {
					serverEvent.mTargetPoint = object->GetPosition();
				}

				// serverEvent.SetIgnoredPlayerBits(ignoredPlayerBits);
				if (secondaryObjectValue) {
					auto secondaryObject = LuaGetObject(objectManager, *secondaryObjectValue);
					if (secondaryObject) {
						serverEvent.mSecondaryObjectId = secondaryObject->GetId();
					}
				}

				game.GetLua().Trace(std::format("EFFECT asset={:#010x} object={} secondary={} lasting", effect,
					serverEvent.mObjectId, serverEvent.mSecondaryObjectId));
				game.SendServerEvent(serverEvent);
				return *place;
			}

			return NoEffectPlace;
		}

		// Without a hard stop the effect may fade out, as the game's own removals do (0xa01330, 0xa014d0).
		void SendEffectRemoval(Game::Instance& game, uint32_t objectId, uint8_t place, bool isHardStop) {
			Game::ServerEvent serverEvent;
			serverEvent.mObjectId = objectId;
			serverEvent.mEffectIndex = place + 1;
			serverEvent.mRemove = true;
			serverEvent.mHardStop = isHardStop;
			game.SendServerEvent(serverEvent);
		}

		// 1 when an effect was removed, else 0: scripts loop on it to clear stacked copies of an effect
		// and spend one per call (LightningRogueSupport's orbs: "while RemoveEffect(...) == 1").
		auto RemoveEffect(sol::this_state L, sol::object objectValue, sol::object effectValue, sol::optional<bool> hardStop) {
			uint32_t effect;
			if (effectValue.is<uint32_t>()) {
				effect = effectValue.as<uint32_t>();
			} else if (effectValue.is<std::string>()) {
				effect = utils::hash_id(effectValue.as<std::string>());
			} else {
				return 0;
			}

			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				if (const auto place = object->RemoveEffect(effect)) {
					SendEffectRemoval(game, object->GetId(), *place, hardStop.value_or(false));
					return 1;
				}
			}
			return 0;
		}

		void RemoveEffectIndex(sol::this_state L, sol::object objectValue, int place, sol::optional<bool> hardStop) {
			if (place < 0 || place >= Game::EffectList::PlaceCount) {
				return;
			}

			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object && object->RemoveEffectAt(static_cast<uint8_t>(place))) {
				SendEffectRemoval(game, object->GetId(), static_cast<uint8_t>(place), hardStop.value_or(false));
			}
		}

		auto UseAbility(sol::this_state L, sol::object objectValue, uint32_t abilityId, sol::object targetObjectValue, glm::vec3 targetPosition, sol::optional<int32_t> rank) {
			auto& game = LuaGetGame(L);

			const auto& ability = game.GetLua().GetAbility(abilityId);
			if (ability) {
				const auto& objectManager = game.GetObjectManager();

				auto object = LuaGetObject(objectManager, objectValue);
				if (object) {
					auto targetObject = LuaGetObject(objectManager, targetObjectValue);
					ability->Tick(object, targetObject, targetPosition, std::max(1, rank.value_or(1)));
				}
			}
		}

		auto DropLoot(sol::this_state L, sol::object objectValue, sol::object targetObjectValue, uint32_t types) {
			auto& game = LuaGetGame(L);
			const auto& objectManager = game.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			auto targetObject = LuaGetObject(objectManager, targetObjectValue);
			if (object && targetObject) {
				game.DropLoot(object, targetObject, types);
			}
		}

		auto GetSharedAbilityOffset(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);

			glm::vec3 offset {};
			if (object) {
				const auto& noun = object->GetNoun();
				if (noun) {
					const auto& playerClassData = noun->GetPlayerClassData();
					if (playerClassData) {
						offset = playerClassData->GetSharedAbilityOffset();
					}
				}
			}

			// Three numbers, as the projectile template reads them (a squad ability's shot offset).
			return std::make_tuple(offset.x, offset.y, offset.z);
		}

		auto IncrementNumTimesUsed(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);

			if (object) {
				const auto& interactableData = object->GetInteractableData();
				if (interactableData) {
					interactableData->SetTimesUsed(interactableData->GetTimesUsed() + 1);
				}
			}
		}

		// Three numbers, as scripts take a position. Where it stands when it leads nowhere.
		std::tuple<float, float, float> GetTeleporterDestination(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			const auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (!object) {
				return {};
			}

			auto position = object->GetPosition();
			if (const auto marker = game.GetMarker(object->GetMarkerId()); marker && marker->GetTeleporterData()) {
				if (const auto destination = game.GetMarker(marker->GetTeleporterData()->destinationMarkerId)) {
					position = destination->GetPosition();
				}
			}
			return { position.x, position.y, position.z };
		}

		auto IsStealthed(sol::this_state L, sol::object objectValue) {
			auto& game = LuaGetGame(L);
			auto object = LuaGetObject(game.GetObjectManager(), objectValue);
			if (object) {
				return object->GetStealthType() != Game::StealthType::None;
			}
			return false;
		}
	}

	// nPlayer
	auto nPlayerPickupCrystal() {

	}
}

// Game
namespace Game {
	// LuaBase
	void LuaBase::RegisterFunctions() {
		// os
		auto osTable = mState.create_named_table("os");
		osTable["mtime"] = &utils::get_milliseconds;

		// glm
		{
			mState.new_usertype<glm::vec3>("vec3",
				sol::constructors<glm::vec3(), glm::vec3(float, float, float)>(),

				sol::meta_function::to_string, [](const glm::vec3& v) { return std::format("vec3<{}, {}, {}>", v.x, v.y, v.z); },
				sol::meta_function::addition, [](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return v1 + v2; },
				sol::meta_function::subtraction, [](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return v1 - v2; },
				sol::meta_function::multiplication, sol::overload(
					[](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return v1 * v2; },
					[](const glm::vec3& v1, float f) -> glm::vec3 { return v1 * f; },
					[](float f, const glm::vec3& v1) -> glm::vec3 { return f * v1; }
				),
				sol::meta_function::division, sol::overload(
					[](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return v1 / v2; },
					[](const glm::vec3& v1, float f) -> glm::vec3 { return v1 / f; },
					[](float f, const glm::vec3& v1) -> glm::vec3 { return f / v1; }
				),
				
				"x", &glm::vec3::x,
				"y", &glm::vec3::y,
				"z", &glm::vec3::z,
					
				"dot", [](const glm::vec3& v1, const glm::vec3& v2) -> float { return glm::dot(v1, v2); },
				"len", [](const glm::vec3& v) -> float { return glm::length(v); },
				"sqrlen", [](const glm::vec3& v) -> float { return glm::length2(v); },
				"distance", [](const glm::vec3& v1, const glm::vec3& v2) -> float { return glm::distance(v1, v2); },
				"distance2", [](const glm::vec3& v1, const glm::vec3& v2) -> float { return glm::distance2(v1, v2); },
				"normalize", [](const glm::vec3& v) -> glm::vec3 { return glm::normalize(v); },
				"cross", [](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return glm::cross(v1, v2); },
				"direction", [](const glm::vec3& v1, const glm::vec3& v2) -> glm::vec3 { return glm::normalize(v1 - v2); },
				"lerp", [](const glm::vec3& v1, const glm::vec3& v2, float a) -> glm::vec3 { return glm::lerp(v1, v2, a); },
				"scale", [](const glm::vec3& v, float scale) -> glm::vec3 { return v * scale; }
			);

			mState.new_usertype<glm::quat>("quat",
				sol::constructors<glm::quat(), glm::quat(float, float, float, float)>(),

				sol::meta_function::to_string, [](const glm::quat& q) { return std::format("quat<{}, {}, {}, {}>", q.x, q.y, q.z, q.w); },

				"x", &glm::quat::x,
				"y", &glm::quat::y,
				"z", &glm::quat::z,
				"w", &glm::quat::w
			);
		}

		RegisterMath();
		RegisterUtil();
		RegisterClient();
		RegisterAbility();
		RegisterPhysics();
		RegisterGameObject();
		RegisterAbilityAnimationSelection();
		RegisterDebug();
		RegisterNPCType();
		RegisterTuning();
		RegisterPlayer();
		RegisterLocomotion();
	}

	void LuaBase::RegisterMath() {
		auto mathUtil = mState.create_named_table("nMathUtil");
		mathUtil["TransformVector"] = &LuaFunction::nMathUtil::TransformVector;
		mathUtil["RotateVectorByAxisAngle"] = &LuaFunction::nMathUtil::RotateVectorByAxisAngle;
		mathUtil["CircleIntersectsArc"] = &LuaFunction::nMathUtil::CircleIntersectsArc;
	}

	void LuaBase::RegisterUtil() {
		auto util = mState.create_named_table("nUtil");

		util["SPID"] = [](std::string value) {
			return utils::hash_id(value);
		};

		util["ToGUID"] = [](std::string value) {
			return utils::to_number<uint64_t>(value, 0);
		};

		util["GetAsset"] = [this](std::string value) {
			return mAssets[value];
		};
	}

	void LuaBase::RegisterClient() {
		auto client = mState.create_named_table("nClient");
		
	}

	void LuaBase::RegisterAbility() {
		auto ability = mState.create_named_table("nAbility");
		
	}

	void LuaBase::RegisterPhysics() {
		auto physics = mState.create_named_table("nPhysics");
		
	}

	void LuaBase::RegisterGameObject() {
		auto gameObject = mState.create_named_table("nGameObject");
		
	}

	void LuaBase::RegisterAbilityAnimationSelection() {
		auto abilityAnimationSelection = mState.create_named_table("nAbilityAnimationSelection");
		
	}

	void LuaBase::RegisterDebug() {
		auto debug = mState.create_named_table("nDebug");
		
	}

	void LuaBase::RegisterNPCType() {
		auto npcType = mState.create_named_table("nNPCType");
		
	}

	void LuaBase::RegisterTuning() {
		auto tuning = mState.create_named_table("nTuning");
		
	}

	void LuaBase::RegisterPlayer() {
		auto player = mState.create_named_table("nPlayer");
		
	}

	void LuaBase::RegisterLocomotion() {
		auto locomotion = mState.create_named_table("nLocomotion");
		
	}

	void LuaBase::LoadAssetsCatalog() {
		std::string filepath = "data/assets_catalog.xml";

		pugi::xml_document document;
		if (!document.load_file(filepath.c_str())) {
			return;
		}

		if (auto catalog = document.child("catalog")) {
			for (const auto& entry : catalog.child("entry")) {
				auto asset = utils::xml_get_text_node(entry, "asset");
				auto sourceFilePath = utils::xml_get_text_node(entry, "source_file");
				std::vector<std::string> sourceFilePathComps = utils::explode_string(sourceFilePath, ".");

				if (sourceFilePathComps.size() == 2) {
					std::string folderName = utils::string_tolower(sourceFilePathComps[1]);
					const auto sourceFileFullPath = Game::GameFile::Find("data/serverdata/" + folderName + "/" + sourceFilePath + ".xml");
					if (!sourceFileFullPath.empty()) {
						std::string sourceFile = utils::get_file_text(sourceFileFullPath.string());
						mAssets.insert(std::make_pair(asset, sourceFile));
					}
					else
					{
						std::cout << "Asset " << sourceFilePath << " not found inside serverdata folder" << std::endl;
					}
				}
			}
		}
	}

	// Lua
	void Lua::RegisterEnums() {
		// Attribute
		mState.new_enum<AttributeType>("Attribute", {
			{ "Strength", AttributeType::Strength },
			{ "Dexterity", AttributeType::Dexterity },
			{ "Mind", AttributeType::Mind },
			{ "MaxHealthIncrease", AttributeType::MaxHealthIncrease },
			{ "MaxHealth", AttributeType::MaxHealth },
			{ "MaxMana", AttributeType::MaxMana },
			{ "DamageReduction", AttributeType::DamageReduction },
			{ "PhysicalDefense", AttributeType::PhysicalDefense },
			{ "PhysicalDamageReduction", AttributeType::PhysicalDamageReduction },
			{ "EnergyDefense", AttributeType::EnergyDefense },
			{ "CriticalRating", AttributeType::CriticalRating },
			{ "NonCombatSpeed", AttributeType::NonCombatSpeed },
			{ "CombatSpeed", AttributeType::CombatSpeed },
			{ "DamageBuff", AttributeType::DamageBuff },
			{ "Silence", AttributeType::Silence },
			{ "Immobilized", AttributeType::Immobilized },
			{ "DefenseBoostBasicDamage", AttributeType::DefenseBoostBasicDamage },
			{ "PhysicalDamageIncrease", AttributeType::PhysicalDamageIncrease },
			{ "PhysicalDamageIncreaseFlat", AttributeType::PhysicalDamageIncreaseFlat },
			{ "AutoCrit", AttributeType::AutoCrit },
			{ "BehindDirectDamageIncrease", AttributeType::BehindDirectDamageIncrease },
			{ "BehindOrSideDirectDamageIncrease", AttributeType::BehindOrSideDirectDamageIncrease },
			{ "CriticalDamageIncrease", AttributeType::CriticalDamageIncrease },
			{ "AttackSpeedScale", AttributeType::AttackSpeedScale },
			{ "CooldownScale", AttributeType::CooldownScale },
			{ "Frozen", AttributeType::Frozen },
			{ "ProjectileSpeedIncrease", AttributeType::ProjectileSpeedIncrease },
			{ "AoEResistance", AttributeType::AoEResistance },
			{ "EnergyDamageBuff", AttributeType::EnergyDamageBuff },
			{ "Intangible", AttributeType::Intangible },
			{ "HealingReduction", AttributeType::HealingReduction },
			{ "EnergyDamageIncrease", AttributeType::EnergyDamageIncrease },
			{ "EnergyDamageIncreaseFlat", AttributeType::EnergyDamageIncreaseFlat },
			{ "Immune", AttributeType::Immune },
			{ "StealthDetection", AttributeType::StealthDetection },
			{ "LifeSteal", AttributeType::LifeSteal },
			{ "RejectModifier", AttributeType::RejectModifier },
			{ "AoEDamage", AttributeType::AoEDamage },
			{ "TechnologyTypeDamage", AttributeType::TechnologyTypeDamage },
			{ "SpacetimeTypeDamage", AttributeType::SpacetimeTypeDamage },
			{ "LifeTypeDamage", AttributeType::LifeTypeDamage },
			{ "ElementsTypeDamage", AttributeType::ElementsTypeDamage },
			{ "SupernaturalTypeDamage", AttributeType::SupernaturalTypeDamage },
			{ "TechnologyTypeResistance", AttributeType::TechnologyTypeResistance },
			{ "SpacetimeTypeResistance", AttributeType::SpacetimeTypeResistance },
			{ "LifeTypeResistance", AttributeType::LifeTypeResistance },
			{ "ElementsTypeResistance", AttributeType::ElementsTypeResistance },
			{ "SupernaturalTypeResistance", AttributeType::SupernaturalTypeResistance },
			{ "MovementSpeedBuff", AttributeType::MovementSpeedBuff },
			{ "ImmuneToDebuffs", AttributeType::ImmuneToDebuffs },
			{ "BuffDuration", AttributeType::BuffDuration },
			{ "DebuffDuration", AttributeType::DebuffDuration },
			{ "ManaSteal", AttributeType::ManaSteal },
			{ "DebuffDurationIncrease", AttributeType::DebuffDurationIncrease },
			{ "EnergyDamageReduction", AttributeType::EnergyDamageReduction },
			{ "Incorporeal", AttributeType::Incorporeal },
			{ "DoTDamageIncrease", AttributeType::DoTDamageIncrease },
			{ "MindControlled", AttributeType::MindControlled },
			{ "SwapDisabled", AttributeType::SwapDisabled },
			{ "ImmuneToRandomTeleport", AttributeType::ImmuneToRandomTeleport },
			{ "ImmuneToBanish", AttributeType::ImmuneToBanish },
			{ "ImmuneToKnockback", AttributeType::ImmuneToKnockback },
			{ "AoeRadius", AttributeType::AoeRadius },
			{ "PetDamage", AttributeType::PetDamage },
			{ "PetHealth", AttributeType::PetHealth },
			{ "CrystalFind", AttributeType::CrystalFind },
			{ "DNADropped", AttributeType::DNADropped },
			{ "RangeIncrease", AttributeType::RangeIncrease },
			{ "OrbEffectiveness", AttributeType::OrbEffectiveness },
			{ "OverdriveBuildup", AttributeType::OverdriveBuildup },
			{ "OverdriveDuration", AttributeType::OverdriveDuration },
			{ "LootFind", AttributeType::LootFind },
			{ "Surefooted", AttributeType::Surefooted },
			{ "ImmuneToStunned", AttributeType::ImmuneToStunned },
			{ "ImmuneToSleep", AttributeType::ImmuneToSleep },
			{ "ImmuneToTerrified", AttributeType::ImmuneToTerrified },
			{ "ImmuneToSilence", AttributeType::ImmuneToSilence },
			{ "ImmuneToCursed", AttributeType::ImmuneToCursed },
			{ "ImmuneToPoisonOrDisease", AttributeType::ImmuneToPoisonOrDisease },
			{ "ImmuneToBurning", AttributeType::ImmuneToBurning },
			{ "ImmuneToRooted", AttributeType::ImmuneToRooted },
			{ "ImmuneToSlow", AttributeType::ImmuneToSlow },
			{ "ImmuneToPull", AttributeType::ImmuneToPull },
			{ "DoTDamageDoneIncrease", AttributeType::DoTDamageDoneIncrease },
			{ "AggroIncrease", AttributeType::AggroIncrease },
			{ "AggroDecrease", AttributeType::AggroDecrease },
			{ "PhysicalDamageDoneIncrease", AttributeType::PhysicalDamageDoneIncrease },
			{ "PhysicalDamageDoneByAbilityIncrease", AttributeType::PhysicalDamageDoneByAbilityIncrease },
			{ "EnergyDamageDoneIncrease", AttributeType::EnergyDamageDoneIncrease },
			{ "EnergyDamageDoneByAbilityIncrease", AttributeType::EnergyDamageDoneByAbilityIncrease },
			{ "ChannelTimeDecrease", AttributeType::ChannelTimeDecrease },
			{ "CrowdControlDurationDecrease", AttributeType::CrowdControlDurationDecrease },
			{ "DoTDurationDecrease", AttributeType::DoTDurationDecrease },
			{ "AoEDurationIncrease", AttributeType::AoEDurationIncrease },
			{ "HealIncrease", AttributeType::HealIncrease },
			{ "OnLockdown", AttributeType::OnLockdown },
			{ "HoTDoneIncrease", AttributeType::HoTDoneIncrease },
			{ "ProjectileDamageIncrease", AttributeType::ProjectileDamageIncrease },
			{ "DeployBonusInvincibilityTime", AttributeType::DeployBonusInvincibilityTime },
			{ "PhysicalDamageDecreaseFlat", AttributeType::PhysicalDamageDecreaseFlat },
			{ "EnergyDamageDecreaseFlat", AttributeType::EnergyDamageDecreaseFlat },
			{ "MinWeaponDamage", AttributeType::MinWeaponDamage },
			{ "MaxWeaponDamage", AttributeType::MaxWeaponDamage },
			{ "MinWeaponDamagePercent", AttributeType::MinWeaponDamagePercent },
			{ "MaxWeaponDamagePercent", AttributeType::MaxWeaponDamagePercent },
			{ "DirectAttackDamage", AttributeType::DirectAttackDamage },
			{ "DirectAttackDamagePercent", AttributeType::DirectAttackDamagePercent },
			{ "GetHitAnimDisabled", AttributeType::GetHitAnimDisabled },
			{ "XPBoost", AttributeType::XPBoost },
			{ "InvisibleToSecurityTeleporters", AttributeType::InvisibleToSecurityTeleporters },
			{ "BodyScale", AttributeType::BodyScale }
		});

		// NounType
		mState.new_enum<NounType>("NounType", {
			{ "None", NounType::None },
			{ "Creature", NounType::Creature },
			{ "Vehicle", NounType::Vehicle },
			{ "Obstacle", NounType::Obstacle },
			{ "SpawnPoint", NounType::SpawnPoint },
			{ "PathPoint", NounType::PathPoint },
			{ "Trigger", NounType::Trigger },
			{ "PointLight", NounType::PointLight },
			{ "SpotLight", NounType::SpotLight },
			{ "LineLight", NounType::LineLight },
			{ "ParallelLight", NounType::ParallelLight },
			{ "HemisphereLight", NounType::HemisphereLight },
			{ "Animator", NounType::Animator },
			{ "Animated", NounType::Animated },
			{ "GraphicsControl", NounType::GraphicsControl },
			{ "Material", NounType::Material },
			{ "Flora", NounType::Flora },
			{ "LevelshopObject", NounType::LevelshopObject },
			{ "Terrain", NounType::Terrain },
			{ "Weapon", NounType::Weapon },
			{ "Building", NounType::Building },
			{ "Handle", NounType::Handle },
			{ "HealthOrb", NounType::HealthOrb },
			{ "ManaOrb", NounType::ManaOrb },
			{ "ResurrectOrb", NounType::ResurrectOrb },
			{ "Movie", NounType::Movie },
			{ "Loot", NounType::Loot },
			{ "PlacableEffect", NounType::PlacableEffect },
			{ "LuaJob", NounType::LuaJob },
			{ "AbilityObject", NounType::AbilityObject },
			{ "LevelExitPoint", NounType::LevelExitPoint },
			{ "Decal", NounType::Decal },
			{ "Water", NounType::Water },
			{ "Grass", NounType::Grass },
			{ "Door", NounType::Door },
			{ "Crystal", NounType::Crystal },
			{ "Interactable", NounType::Interactable },
			{ "Projectile", NounType::Projectile },
			{ "DestructibleOrnament", NounType::DestructibleOrnament },
			{ "MapCamera", NounType::MapCamera },
			{ "Occluder", NounType::Occluder },
			{ "SplineCamera", NounType::SplineCamera },
			{ "SplineCameraNode", NounType::SplineCameraNode },
			{ "BossPortal", NounType::BossPortal }
		});

		// ClientEventID
		mState.new_enum<ClientEventID>("ClientEventID", {
			{ "AbilityRequiresTarget", ClientEventID::AbilityRequiresTarget },
			{ "AbilityNotReady", ClientEventID::AbilityNotReady },
			{ "SquadAbilityUnavailable", ClientEventID::SquadAbilityUnavailable },
			{ "OverdriveNotCharged", ClientEventID::OverdriveNotCharged },
			{ "OverdriveReady", ClientEventID::OverdriveReady },
			{ "PlayerReady", ClientEventID::PlayerReady },
			{ "PlayerCashOut", ClientEventID::PlayerCashOut },
			{ "PlayerDeath", ClientEventID::PlayerDeath },
			{ "PlayerFreed", ClientEventID::PlayerFreed },
			{ "PlayerLeftGame", ClientEventID::PlayerLeftGame },
			{ "PlayerTrapped", ClientEventID::PlayerTrapped },
			{ "PlayerUnlockedSecondCreature", ClientEventID::PlayerUnlockedSecondCreature },
			{ "PlayerEnteredTunnel", ClientEventID::PlayerEnteredTunnel },
			{ "PlayerExitedTunnel", ClientEventID::PlayerExitedTunnel },
			{ "GameOver", ClientEventID::GameOver },
			{ "LootRoll", ClientEventID::LootRoll },
			{ "LootPickup", ClientEventID::LootPickup },
			{ "LootPlayerDrop", ClientEventID::LootPlayerDrop },
			{ "CatalystPickup", ClientEventID::CatalystPickup },
			{ "TeleportersDeactivated", ClientEventID::TeleportersDeactivated },
			{ "SwitchUnavailable", ClientEventID::SwitchUnavailable },
			{ "InvalidTargetArea", ClientEventID::InvalidTargetArea },
			{ "CannotSwitchHeroPerished", ClientEventID::CannotSwitchHeroPerished },
			{ "WarningFinalHero", ClientEventID::WarningFinalHero },
			{ "SwitchOnCooldown", ClientEventID::SwitchOnCooldown },
			{ "AllyReconnected", ClientEventID::AllyReconnected },
			{ "AllyDisconnected", ClientEventID::AllyDisconnected },
			{ "NotEnoughMana", ClientEventID::NotEnoughMana },
			{ "HealthLow", ClientEventID::HealthLow },
			{ "ManaLow", ClientEventID::ManaLow },
			{ "HordeIncoming", ClientEventID::HordeIncoming },
			{ "HordeDefeated", ClientEventID::HordeDefeated }
		});

		// StealthType
		mState.new_enum<StealthType>("StealthType", {
			{ "None", StealthType::None },
			{ "Technology", StealthType::Technology },
			{ "Supernatural", StealthType::Supernatural },
			{ "FullyInvisible", StealthType::FullyInvisible }
		});

		// DamageSource
		mState.new_enum<DamageSource>("DamageSource", {
			{ "Physical", DamageSource::Physical },
			{ "Energy", DamageSource::Energy }
		});

		// DamageType
		mState.new_enum<DamageType>("DamageType", {
			{ "Technology", DamageType::Technology },
			{ "Spacetime", DamageType::Spacetime },
			{ "Life", DamageType::Life },
			{ "Elements", DamageType::Elements },
			{ "Supernatural", DamageType::Supernatural },
			{ "Generic", DamageType::Generic }
		});

		// Descriptor
		mState.new_enum<Descriptors>("Descriptors", {
			{ "IsMelee", Descriptors::IsMelee },
			{ "IsBasic", Descriptors::IsBasic },
			{ "IsDoT", Descriptors::IsDoT },
			{ "IsAoE", Descriptors::IsAoE },
			{ "IsBuff", Descriptors::IsBuff },
			{ "IsDebuff", Descriptors::IsDebuff },
			{ "IsPhysicalDamage", Descriptors::IsPhysicalDamage },
			{ "IsEnergyDamage", Descriptors::IsEnergyDamage },
			{ "IsCosmetic", Descriptors::IsCosmetic },
			{ "IsHaste", Descriptors::IsHaste },
			{ "IsChannel", Descriptors::IsChannel },
			{ "HitReactNone", Descriptors::HitReactNone },
			{ "IsHoT", Descriptors::IsHoT },
			{ "IsProjectile", Descriptors::IsProjectile },
			{ "IgnorePlayerCount", Descriptors::IgnorePlayerCount },
			{ "IgnoreDifficulty", Descriptors::IgnoreDifficulty },
			{ "IsSelfResurrect", Descriptors::IsSelfResurrect },
			{ "IsInteract", Descriptors::IsInteract },
			{ "IsThorns", Descriptors::IsThorns }
		});

		// NpcType
		mState.new_enum<NpcType>("NpcType", {
			{ "Invalid", NpcType::Invalid },
			{ "Minion", NpcType::Minion },
			{ "Special", NpcType::Special },
			{ "Boss", NpcType::Boss },
			{ "Destructible", NpcType::Destructible },
			{ "Interactable", NpcType::Interactable },
			{ "Agent", NpcType::Agent },
			{ "Victim", NpcType::Victim },
			{ "Captain", NpcType::Captain }
		});

		// DropType
		mState.new_enum<DropType>("DropType", {
			{ "None", DropType::None },
			{ "Orbs", DropType::Orbs },
			{ "Catalysts", DropType::Catalysts },
			{ "Loot", DropType::Loot },
			{ "DNA", DropType::DNA }
		});
	}

	void Lua::RegisterFunctions() {
		// global functions
		mState["AddEvent"] = [this](sol::this_state L, sol::protected_function callback, uint32_t delay, sol::variadic_args args) {
			if (delay > 0) {
				auto& game = mGame;
				return game.AddTask(delay, [&game, callback = std::move(callback), args = std::vector<sol::object>(args.begin(), args.end())](uint32_t id) mutable {
					game.AddServerTask([&game, id, callback = std::move(callback), args = std::move(args)]() mutable {
						game.CancelTask(id);
						callback.call<void>(sol::as_args(args));
					});
				});
			} else {
				callback.call<void>(args);
				return static_cast<uint32_t>(0);
			}
		};

		mState["StopEvent"] = [this](sol::this_state L, uint32_t id) {
			mGame.CancelTask(id);
		};

		RegisterThread();
		RegisterGame();
		RegisterObjectManager();
		RegisterLocomotion();
		RegisterPlayer();
		RegisterAttributes();
		RegisterObject();
		RegisterAbility();
	}

	void Lua::RetargetShot(const sol::protected_function& chooseTarget, const Object& shot) {
		const auto& locomotion = shot.GetLocomotionData();
		const auto targetId = locomotion->GetTargetId();
		const sol::protected_function_result chosen = chooseTarget(shot.GetId(), targetId);
		if (!chosen.valid()) {
			const sol::error error = chosen;
			Trace(std::string("ERROR homing target ") + error.what());
			return;
		}

		// A script that names nobody lets the shot fly on straight.
		const auto newTargetId = chosen.get<sol::optional<uint32_t>>().value_or(0);
		if (newTargetId != targetId) {
			Trace(std::format("HOMING object={} target={} was={}", shot.GetId(), newTargetId, targetId));
			locomotion->SetTargetId(newTargetId);
		}
	}

	void Lua::RegisterThread() {
		auto thread = mState.create_named_table("nThread");

		// nThread.Create(owner, callback, ...)
		thread["Create"] = [this](sol::this_state L, sol::object objectValue, sol::protected_function callback, sol::variadic_args args) {
			LuaThread* thread;

			auto& objectManager = mGame.GetObjectManager();
			auto object = LuaGetObject(objectManager, objectValue);
			if (object) {
				// Whatever the object is running stays the one that a cancel stops: a cast waiting,
				// or the cast making this call before its first wait (as the missile tempest does).
				thread = object->GetLuaThread();
				if (thread && (thread->is_waiting() || thread->lua_state() == L.lua_state())) {
					thread = SpawnThread();
				} else {
					thread = SpawnThreadFor(object);
				}
			} else {
				thread = SpawnThread();
			}

			// A thread a cast starts (a shot in flight, an orb) still belongs to that cast's ability,
			// so its waits get the ability's attack speed and channel time.
			if (const auto ability = LuaGetAbility(L)) {
				const sol::function function = callback;
				thread->call<void>(ability->GetEnvironment(), function, args);
			} else {
				thread->call<void>(callback, args);
			}
		};

		thread["ReleaseAgent"] = [this](sol::this_state L) {
			if (auto thread = GetThread(L)) {
				thread->release_agent();
			}
		};

		thread["GetValue"] = [this](sol::this_state L, std::string key) {
			auto thread = GetThread(L);
			return (thread != nullptr) ? thread->get_value(key) : sol::make_object(L, sol::lua_nil);
		};

		thread["SetValue"] = [this](sol::this_state L, std::string key, sol::object value) {
			auto thread = GetThread(L);
			if (thread) {
				thread->set_value(key, std::move(value));
			}
		};

		thread["Sleep"] = sol::yielding([this](sol::this_state L, int32_t milliseconds) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			// Sleep(0) goes on at the next update, sooner than a bare yield (see simstep.h).
			uint64_t time = utils::get_milliseconds() + std::max(milliseconds, 0);
			thread->set_resume_condition([time](lua_State* L, sol::variadic_results& results) { return utils::get_milliseconds() >= time; });
			YieldThread(thread);
		});

		// Only stopping the thread ends this wait.
		thread["WaitForever"] = sol::yielding([this](sol::this_state L) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			thread->set_resume_condition([](lua_State* L, sol::variadic_results& results) { return false; });
			YieldThread(thread);
		});

		thread["WaitForCallback"] = sol::yielding([this](sol::this_state L, sol::function callback) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			thread->set_resume_condition([callback](lua_State* L, sol::variadic_results& results) {
				return callback.call<bool>();
			});

			YieldThread(thread);
		});

		// Also ends once its corpse goes, or after the seconds given, if any (0x9ffb20).
		thread["WaitForHitpointsAbove"] = sol::yielding([this](sol::this_state L, sol::object objectValue, float value, sol::optional<float> seconds) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			auto& objectManager = mGame.GetObjectManager();
			if (const auto object = LuaGetObject(objectManager, objectValue)) {
				object->SetDeathTimer(seconds.value_or(0.f));
				thread->set_resume_condition([&objectManager, objectId = object->GetId(), value](lua_State* L, sol::variadic_results& results) {
					const auto object = objectManager.Get(objectId);
					return !object || object->IsCorpseFadingAway() || object->GetHealth() > value || object->IsDeathTimerOver();
				});
			}

			YieldThread(thread);
		});

		// The client draws the fade; the server only waits for it (0x9ffe10).
		thread["WaitForFadeOutInXSeconds"] = sol::yielding([this](sol::this_state L, sol::object, float seconds) {
			if (const auto thread = GetThread(L)) {
				const auto end = utils::get_milliseconds() + static_cast<uint64_t>(std::max(seconds, 0.f) * 1000.f);
				thread->set_resume_condition([end](lua_State* L, sol::variadic_results& results) { return utils::get_milliseconds() >= end; });
				YieldThread(thread);
			}
		});

		thread["WaitForXSeconds"] = sol::yielding([this](sol::this_state L, double seconds, sol::optional<sol::object> attributesSnapshotValue, sol::optional<bool> channeling) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			if (seconds > 0) {
				auto ability = LuaGetAbility(L);
				if (ability && attributesSnapshotValue && attributesSnapshotValue->is<Game::AttributesPtr>()) {
					const auto descriptors = ability->GetDescriptors();
					const auto& attributes = attributesSnapshotValue->as<Game::AttributesPtr>();

					if (utils::enum_helper<Game::Descriptors>::test(descriptors, Game::Descriptors::IsBasic)) {
						seconds /= std::max(-0.9f, attributes->GetValue(Game::AttributeType::AttackSpeedScale)) + 1;
					}

					if (utils::enum_helper<Game::Descriptors>::test(descriptors, Game::Descriptors::IsChannel) && channeling.value_or(false)) {
						seconds *= 1.f - attributes->GetValue(Game::AttributeType::ChannelTimeDecrease);
						seconds = std::max(0.05, seconds);
					}
				}
			}

			if (seconds > 0) {
				uint64_t time = utils::get_milliseconds() + static_cast<uint64_t>(seconds * 1000);
				thread->set_resume_condition([time](lua_State* L, sol::variadic_results& results) { return utils::get_milliseconds() >= time; });
			}

			YieldThread(thread);
		});

		thread["WaitUntilTime"] = sol::yielding([this](sol::this_state L, double seconds, sol::optional<sol::object> attributesSnapshotValue, sol::optional<bool> channeling) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			if (seconds > 0) {
				auto ability = LuaGetAbility(L);
				if (ability && attributesSnapshotValue && attributesSnapshotValue->is<Game::AttributesPtr>()) {
					const auto descriptors = ability->GetDescriptors();
					const auto& attributes = attributesSnapshotValue->as<Game::AttributesPtr>();

					if (utils::enum_helper<Game::Descriptors>::test(descriptors, Game::Descriptors::IsBasic)) {
						seconds /= std::max(-0.9f, attributes->GetValue(Game::AttributeType::AttackSpeedScale)) + 1;
					}

					if (utils::enum_helper<Game::Descriptors>::test(descriptors, Game::Descriptors::IsChannel) && channeling.value_or(false)) {
						seconds *= 1.f - attributes->GetValue(Game::AttributeType::ChannelTimeDecrease);
						seconds = std::max(0.05, seconds);
					}
				}
			}

			// A time since the thread started, not a delay: a cast's later waits name the moment of
			// their step (Swipe hits at 0.73 and lets go at 2.23). One already past waits one update.
			if (seconds > 0) {
				// Capped at a day: a larger number does not fit the cast below.
				uint64_t time = thread->started_ms() + static_cast<uint64_t>(std::min(seconds, 86400.0) * 1000);
				thread->set_resume_condition([time](lua_State* L, sol::variadic_results& results) { return utils::get_milliseconds() >= time; });
			}

			YieldThread(thread);
		});

		thread["WaitForProjectile"] = sol::yielding([this](sol::this_state L,
			sol::object casterValue,
			sol::object projectileObjectValue,
			sol::table projectileParametersTable,
			sol::optional<sol::object> targetValue,
			sol::optional<sol::protected_function> callbackValue
		) {
			const auto CalculateExpectedGeoCollision = [](const auto& locomotion) {
				locomotion->SetHasCollidedWithCreature(false);
				locomotion->SetHasCollided(false);
				locomotion->SetReflectedLastUpdate(1000);
				locomotion->ExpectGeoCollision();
			};

			const auto ProjectileFlagsOne = [=](const Game::ObjectPtr& projectile, const Game::ObjectPtr& target) {
				const auto& projectileLocomotion = projectile->GetLocomotionData();
				if (!projectileLocomotion) {
					return;
				}

				projectileLocomotion->SetHasCollidedWithCreature(false);
				projectileLocomotion->SetHasCollided(false);
				projectileLocomotion->SetReflectedLastUpdate(1000);

				uint32_t targetId;
				if (target) {
					targetId = target->GetId();
				} else {
					targetId = 0;
				}

				projectileLocomotion->SetTargetId(targetId);
				projectile->SetMovementType(Game::MovementType::HomingProjectile);

				auto& parameters = projectileLocomotion->GetProjectileParameters();
				if (parameters.mEccentricity > 0) {
					parameters.mJinkInfo = Game::ProjectileMotion::PackWeave(parameters.mEccentricity, utils::random::get<uint8_t>(0, 0xFF));
				}

				projectileLocomotion->SetInitialDirection(parameters.mDirection);
				if (target) {
					const auto& projectileCenter = projectile->GetCenterPoint();
					const auto& targetCenter = target->GetCenterPoint();

					auto delta = targetCenter - projectileCenter;
					auto deltaLength = glm::length(delta);

					projectile->SetLinearVelocity(glm::normalize(delta) * parameters.mSpeed);

					// What?
					float jinkValue = deltaLength * 0.75f;
					if (2.f < (deltaLength - jinkValue)) {
						jinkValue = deltaLength - 2.f;
					}

					parameters.mJinkInfo |= (static_cast<uint32_t>(jinkValue * 10.f) << 16);
				} else {
					auto newDirection = glm::normalize(glm::vec3(parameters.mDirection.x, parameters.mDirection.y, 0));
					parameters.mDirection = newDirection;

					projectile->SetLinearVelocity(newDirection * parameters.mSpeed);

					CalculateExpectedGeoCollision(projectileLocomotion);
					// *(undefined4*)&object->locomotion->field_0xd0 = 0x7f7fffff;
				}

				/*
				pLVar5 = object->locomotion;
				bVar4 = *(byte *)((int)&(pLVar5->projectile_parameters).jink_info + 2);
				uVar3 = *(undefined *)((int)&(pLVar5->projectile_parameters).jink_info + 1);
				*(undefined *)&pLVar5->field_0xc5 = *(undefined *)&(pLVar5->projectile_parameters).jink_info;
				*(undefined *)&pLVar5->field_0xc6 = uVar3;
				*(float *)&pLVar5->field_0xd0 = (float)(uint)bVar4 * 0.1;
				*/
			};

			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			auto& objectManager = mGame.GetObjectManager();
			auto projectile = LuaGetObject(objectManager, projectileObjectValue);
			if (projectile && projectile->HasLocomotionData()) {
				const auto& locomotion = projectile->GetLocomotionData();

				auto& parameters = locomotion->GetProjectileParameters();
				parameters = LuaGetProjectileParameters(projectileParametersTable);

				// The caster's bonuses go into the shot as it starts (0xa0fbe0).
				if (const auto caster = LuaGetObject(objectManager, casterValue)) {
					parameters.mRange *= 1 + caster->GetAttributeValue(Game::AttributeType::RangeIncrease);
					if (const float faster = caster->GetAttributeValue(Game::AttributeType::ProjectileSpeedIncrease); faster > 0) {
						projectile->SetAttributeValue(Game::AttributeType::MovementSpeedBuff, faster);
					}
				}
				locomotion->BeginFlight(projectile->GetPosition());

				projectile->SetLinearVelocity(parameters.mDirection * parameters.mSpeed);
				projectile->SetAngularVelocity(parameters.mDirection * parameters.mSpinRate);

				auto dot = glm::dot(parameters.mDirection, parameters.mDirection);
				if (dot < 0) {
					parameters.mDirection = projectile->GetLocomotionData()->GetFacing();
					dot = glm::length(parameters.mDirection);
				}

				/* dunno what this does
				if (dot > 0) {
					piVar7 = (int*)FUN_009c1050();
					pvVar6 = (vec3*)(**(code**)(*piVar7 + 0x10))(&local_1c, &projectile->position);
					pqVar8 = FUN_007b69f0(&qStack16, pvVar1, pvVar6);
					(projectile->orientation).x = pqVar8->x;
					(projectile->orientation).y = pqVar8->y;
					(projectile->orientation).z = pqVar8->z;
					(projectile->orientation).w = pqVar8->w;
				}
				*/

				if (parameters.mProjectileFlags & 1) {
					Game::ObjectPtr target;
					if (targetValue.has_value()) {
						target = LuaGetObject(objectManager, *targetValue);
					}
					ProjectileFlagsOne(projectile, target);
				} else {
					CalculateExpectedGeoCollision(locomotion);
				}

				// The client asks this every frame whom a homing shot should follow (0xa30450). It runs on
				// the main state, because the script that gave it is asleep in this wait.
				sol::protected_function chooseTarget;
				if ((parameters.mProjectileFlags & 1) && callbackValue && callbackValue->valid()) {
					chooseTarget = sol::protected_function(mState.lua_state(), sol::ref_index(callbackValue->registry_index()));
				}

				// Scripts take one result at a time: the creature hit or 0, whether the shot hit
				// anything at all (a creature or the ground) before its range ran out, where it is, and
				// how much range it has left (0xa08a50).
				thread->set_resume_condition([this, chooseTarget, &objectManager, id = projectile->GetId(), position = projectile->GetPosition(), range = parameters.mRange](lua_State* L, sol::variadic_results& results) {
					const auto finish = [&](uint32_t hitId, bool hasHit, const glm::vec3& at, float remaining) {
						results.push_back({ L, sol::in_place, hitId });
						results.push_back({ L, sol::in_place, hasHit });
						results.push_back({ L, sol::in_place, at });
						results.push_back({ L, sol::in_place, std::max(remaining, 0.f) });
						return true;
					};

					const Game::ObjectPtr& object = objectManager.Get(id);
					if (!object) {
						return finish(0, false, position, 0);
					}

					const auto& locomotionData = object->GetLocomotionData();
					const float remaining = range - glm::length(position - object->GetPosition());

					Game::SweepHit hit;
					if (locomotionData->TakeProjectileHit(hit)) {
						return finish(hit.id, true, hit.position, remaining);
					}

					if (locomotionData->HasCollided()) {
						return finish(0, true, object->GetPosition(), remaining);
					}

					if (remaining > 0 && !locomotionData->HasSpentRange()) {
						if (chooseTarget.valid()) {
							RetargetShot(chooseTarget, *object);
						}
						return false;
					}

					object->SetLinearVelocity(glm::zero<glm::vec3>());
					return finish(0, false, object->GetPosition(), 0);
				});
			}

			YieldThread(thread);
		});

		thread["WaitForLobbedProjectile"] = sol::yielding([this](sol::this_state L,
			sol::object projectileObjectValue,
			glm::vec3 destination,
			float height,
			float flightTime,
			float speed,
			bool groundCollisionOnly,
			int32_t bounces,
			float restitution,
			bool stopBounceOnCreatures
		) {
			auto thread = GetThread(L);
			if (!thread) {
				return;
			}

			auto& objectManager = mGame.GetObjectManager();
			auto projectile = LuaGetObject(objectManager, projectileObjectValue);
			if (!projectile || !projectile->HasLocomotionData()) {
				return;
			}

			// A lob with no ground to cover lands straight away.
			auto arc = Game::LobArc::Build(projectile->GetPosition(), destination, height, flightTime, speed);
			if (arc) {
				arc->AddBounces(bounces, restitution);
				projectile->SetMovementType(Game::MovementType::Lobbed);
				projectile->SetLinearVelocity(arc->GetInitialVelocity());
				projectile->GetLocomotionData()->StartLob(*arc, mGame.GetTime(), groundCollisionOnly, stopBounceOnCreatures);
			}

			thread->set_resume_condition([&objectManager, id = projectile->GetId(), landing = arc ? arc->GetLanding() : destination, isThrown = arc.has_value()](lua_State* L, sol::variadic_results& results) {
				const Game::ObjectPtr& object = objectManager.Get(id);
				if (object && !object->GetLocomotionData()->HasLobFinished()) {
					return false;
				}

				// A wall or a creature can have ended the flight before its landing.
				results.push_back({ L, sol::in_place, object && isThrown ? object->GetPosition() : landing });
				return true;
			});

			YieldThread(thread);
		});
	}

	void Lua::RegisterGame() {
		auto gameMetatable = mState.create_table_with();

		// variables
		gameMetatable["Instance"] = &mGame;
		gameMetatable["Level"] = mGame.GetChainData().GetLevelIndex();

		// functions
		gameMetatable["GetPlayer"] = [this](sol::this_state L, uint8_t index) {
			return mGame.GetPlayerByIndex(index);
		};

		// The damage an object took in the last seconds, at most cap.
		gameMetatable["PickUpResurrectOrb"] = [this](uint32_t orbId) {
			if (const auto orb = mGame.GetObjectManager().Get(orbId)) {
				mGame.GetOrbDrops().Resurrect(*orb);
			}
		};

		// The pick-up abilities. False when there is no such player or object.
		const auto withPlayerAndObject = [this](uint32_t playerId, uint32_t objectId, const auto& take) {
			const auto player = mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId));
			const auto object = mGame.GetObjectManager().Get(objectId);
			if (player && object) {
				take(*player, *object);
			}
			return player && object;
		};
		gameMetatable["TakeItem"] = [this, withPlayerAndObject](uint32_t playerId, uint32_t itemId) {
			return withPlayerAndObject(playerId, itemId, [this](Player& player, Object& item) { mGame.GetRewardDrops().TakeItem(player, item); });
		};
		gameMetatable["TakeCrystal"] = [this, withPlayerAndObject](uint32_t playerId, uint32_t crystalId) {
			return withPlayerAndObject(playerId, crystalId, [this](Player& player, Object& crystal) { mGame.GetRewardDrops().TakeCrystal(player, crystal); });
		};

		gameMetatable["DropObject"] = [this](uint32_t noun, uint32_t sourceId) {
			if (const auto source = mGame.GetObjectManager().Get(sourceId)) {
				mGame.GetOrbDrops().DropObject(noun, *source);
			}
		};

		gameMetatable["GetRecentDamage"] = [this](uint32_t victim, float cap, float seconds) {
			return mGame.GetRecentDamage(victim, cap, seconds);
		};

		gameMetatable["Notify"] = [this](sol::this_state L, sol::table serverEventTable) {
			auto serverEvent = LuaGetServerEvent(mGame.GetObjectManager(), serverEventTable);
			Trace(std::format("EFFECT asset={:#010x} object={} secondary={} at={:.1f},{:.1f},{:.1f}{}",
				serverEvent.mServerEventDef, serverEvent.mObjectId, serverEvent.mSecondaryObjectId,
				serverEvent.mPosition.x, serverEvent.mPosition.y, serverEvent.mPosition.z,
				serverEvent.mSimpleSwarmEffectId != 0 ? std::format(" swarm={:#010x}", serverEvent.mSimpleSwarmEffectId) : ""));
			mGame.SendServerEvent(serverEvent);
		};

		// meta
		gameMetatable[sol::meta_function::new_index] = [](lua_State* L) { return luaL_error(L, "You may not edit the Game table."); };
		gameMetatable[sol::meta_function::index] = gameMetatable;

		mState.create_named_table("Game")[sol::metatable_key] = gameMetatable;
	}

	void Lua::RegisterObjectManager() {
		auto objectManager = mState.create_named_table("nObjectManager");
		objectManager["GetObject"] = &LuaFunction::nObjectManager_GetObject;
		objectManager["GetObjectsOfOwner"] = [this](sol::this_state L, uint32_t ownerId) {
			auto ids = sol::state_view(L).create_table();
			for (const auto& object : mGame.GetObjectManager().GetObjectsOfOwner(ownerId)) {
				ids.add(object->GetId());
			}
			return ids;
		};
		objectManager["GetObjectsOfType"] = [this](sol::this_state L, sol::table types) {
			std::vector<NounType> wanted;
			for (const auto& entry : types) {
				wanted.push_back(static_cast<NounType>(entry.second.as<uint32_t>()));
			}
			auto ids = sol::state_view(L).create_table();
			for (const auto& object : mGame.GetObjectManager().GetObjectsOfType(wanted)) {
				ids.add(object->GetId());
			}
			return ids;
		};
		objectManager["CreateObject"] = &LuaFunction::nObjectManager_CreateObject;

		objectManager["AttachTriggerVolume"] = &LuaFunction::nObjectManager_AttachTriggerVolume;
		objectManager["CreateTriggerVolume"] = &LuaFunction::nObjectManager_CreateTriggerVolume;
		objectManager["CreateTriggerVolumeBox"] = &LuaFunction::nObjectManager_CreateTriggerVolumeBox;
		objectManager["DestroyTriggerVolume"] = &LuaFunction::nObjectManager_DestroyTriggerVolume;

		objectManager["GetObjectsInRadius"] = &LuaFunction::nObjectManager_GetObjectsInRadius;
		objectManager["GetObjectsAlongLine"] = &LuaFunction::nObjectManager_GetObjectsAlongLine;
		objectManager["CreateCreature"] = &LuaFunction::nObjectManager_CreateCreature;
		objectManager["GetObjectsInRadius_SortedByDistance"] = &LuaFunction::nObjectManager_GetObjectsInRadius_SortedByDistance;
	}

	void Lua::RegisterLocomotion() {
		auto locomotion = mState.create_named_table("Locomotion");

		// event functions
		locomotion["On"] = &LuaFunction::Locomotion::On;

		// object functions (object as arg0)
		locomotion["TeleportAndFace"] = &LuaFunction::Locomotion::TeleportAndFace;
		locomotion["TeleportObject"] = &LuaFunction::Locomotion::TeleportObject;
		locomotion["JumpInDirection"] = &LuaFunction::Locomotion::JumpInDirection;
		locomotion["SlideToPoint"] = &LuaFunction::Locomotion::SlideToPoint;
		locomotion["MoveToPointExact"] = &LuaFunction::Locomotion::MoveToPointExact;
		locomotion["MoveToCircleEdge"] = &LuaFunction::Locomotion::MoveToCircleEdge;
		locomotion["MoveToPointWithinRange"] = &LuaFunction::Locomotion::MoveToPointWithinRange;
		locomotion["MoveToObject"] = &LuaFunction::Locomotion::MoveToObject;

		// The ground (Navigation), for the nLocomotion functions of the same kind. The walker is an object.
		const auto walker = [](const Object& object) {
			return Navigation::Walker { object.GetPosition(), object.GetFootprintRadius() };
		};
		const auto coordinates = [](const glm::vec3& point) { return std::make_tuple(point.x, point.y, point.z); };
		locomotion["ClosestGround"] = [this, coordinates](float x, float y, float z) {
			return coordinates(mGame.GetNavigation().Closest({ x, y, z }));
		};
		locomotion["ClosestGroundFor"] = [this, coordinates](const Object& object, float x, float y, float z) {
			return coordinates(mGame.GetNavigation().Closest({ x, y, z }, object.GetFootprintRadius()));
		};
		locomotion["ClosestReachable"] = [this, walker, coordinates](const Object& object, float x, float y, float z) {
			return coordinates(mGame.GetNavigation().ClosestReachable(walker(object), { x, y, z }));
		};
		locomotion["IsReachable"] = [this, walker](const Object& object, float x, float y, float z) {
			return mGame.GetNavigation().IsReachable(walker(object), { x, y, z });
		};
		locomotion["IsReachableExact"] = [this, walker](const Object& object, float x, float y, float z) {
			return mGame.GetNavigation().IsReachableExact(walker(object), { x, y, z });
		};
		locomotion["DistanceAhead"] = [this, walker](const Object& object, float x, float y, float z) {
			return glm::distance(object.GetPosition(), mGame.GetNavigation().Slide(walker(object), object.GetPosition() + glm::vec3(x, y, z)));
		};
		locomotion["RollTo"] = [this, walker, coordinates](const Object& object, float x, float y, float z) {
			return coordinates(mGame.GetNavigation().Roll(walker(object), { x, y, z }));
		};
		locomotion["DistanceToLevel"] = [this](float x, float y, float z, float directionX, float directionY, float directionZ, float reach) {
			const glm::vec3 from(x, y, z);
			const auto contact = mGame.GetGeometry().Sweep(from, from + glm::vec3(directionX, directionY, directionZ) * reach, 0);
			return contact ? glm::distance(from, contact->point) : reach;
		};
		locomotion["IsInLineOfSight"] = [this](const ObjectPtr& object, const ObjectPtr& target, float x, float y, float z) {
			return mGame.GetObjectManager().IsInLineOfSight(object, target, { x, y, z });
		};
		locomotion["FollowAsPet"] = &LuaFunction::Locomotion::FollowAsPet;

		locomotion["ApplyExternalVelocity"] = &LuaFunction::Locomotion::ApplyExternalVelocity;
		locomotion["ClearExternalVelocity"] = &LuaFunction::Locomotion::ClearExternalVelocity;
		locomotion["ClearTargetObject"] = &LuaFunction::Locomotion::ClearTargetObject;

		locomotion["FaceObjectDuringMove"] = &LuaFunction::Locomotion::FaceObjectDuringMove;
		locomotion["TurnToFace"] = &LuaFunction::Locomotion::TurnToFace;
		locomotion["TurnToFaceTargetObject"] = &LuaFunction::Locomotion::TurnToFaceTargetObject;
		locomotion["MoveToPointWhileFacingTarget"] = &LuaFunction::Locomotion::MoveToPointWhileFacingTarget;

		locomotion["Stop"] = &LuaFunction::Locomotion::Stop;
		locomotion["Deflect"] = [](const Object& shot, const glm::vec3& direction) {
			if (shot.HasLocomotionData()) {
				shot.GetLocomotionData()->Deflect(direction);
			}
		};
		// A shot that something shot down ends where it is, as if it had met the ground (0xa03700).
		locomotion["EndFlight"] = [](const Object& shot) {
			if (shot.HasLocomotionData()) {
				shot.GetLocomotionData()->SetHasCollided(true);
			}
		};

		// position functions (vec3 as arg0)

		locomotion["GetTargetPosition"] = &LuaFunction::Locomotion::GetTargetPosition;
		locomotion["SetTargetPosition"] = &LuaFunction::Locomotion::SetTargetPosition;
	}

	void Lua::RegisterPlayer() {
		auto player = mState.new_usertype<Player>("Player", sol::no_constructor);
		player["GetCharacter"] = &Player::GetCharacterObject;
		player["GetDeployedCharacter"] = &Player::GetDeployedCharacterObject;

		player["Notify"] = [this](sol::this_state L, sol::object playerValue, sol::table serverEventTable) {
			auto player = LuaGetPlayer(mGame, playerValue);
			if (player) {
				auto serverEvent = LuaGetServerEvent(mGame.GetObjectManager(), serverEventTable);
				mGame.SendServerEvent(player, serverEvent);
			}
		};

		// A player id is the player's slot, 0 to 3: scripts walk GetPlayerIds() from 0 to its length - 1.
		constexpr uint8_t playerSlots = 4;
		const auto players = [this] {
			std::vector<PlayerPtr> found;
			for (uint8_t slot = 0; slot < playerSlots; ++slot) {
				if (auto player = mGame.GetPlayerByIndex(slot)) {
					found.push_back(std::move(player));
				}
			}
			return found;
		};

		auto nPlayer = mState["nPlayer"].get_or_create<sol::table>();
		nPlayer["GetPlayerIds"] = [players](sol::this_state L) {
			auto ids = sol::state_view(L).create_table();
			for (const auto& player : players()) {
				ids.add(player->GetId());
			}
			return ids;
		};
		nPlayer["GetTotalNumberOfPlayers"] = [players]() {
			return static_cast<uint32_t>(players().size());
		};
		// Like the client: an object no player controls gives player 0.
		nPlayer["GetPlayerIdForObject"] = [this](uint32_t id) -> uint32_t {
			const auto object = mGame.GetObjectManager().Get(id);
			return object && object->IsPlayerControlled() ? object->GetPlayerIndex() : 0;
		};
		nPlayer["GetPlayerControlledObjectID"] = [this](uint32_t playerId) -> uint32_t {
			const auto player = playerId < playerSlots ? mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId)) : nullptr;
			const auto object = player ? player->GetDeployedCharacterObject() : nullptr;
			return object ? object->GetId() : 0;
		};
		nPlayer["GetPlayerControlledObjects"] = [players](sol::this_state L) {
			auto ids = sol::state_view(L).create_table();
			for (const auto& player : players()) {
				if (const auto object = player->GetDeployedCharacterObject()) {
					ids.add(object->GetId());
				}
			}
			return ids;
		};
		// The deployed hero's place in the squad, from 0.
		nPlayer["GetCurrentDeckIndex"] = [this](uint32_t playerId) -> uint32_t {
			const auto player = playerId < playerSlots ? mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId)) : nullptr;
			return player ? player->GetCurrentDeckIndex() : 0;
		};
		// Each squad hero's passive modifier in squad order, 0 for an empty place (Soul Link starts the
		// other heroes' passives on the caster, skipping its own place).
		nPlayer["GetSquadPassiveGUIDs"] = [this](sol::this_state L, uint32_t playerId) {
			auto guids = sol::state_view(L).create_table();
			const auto player = playerId < playerSlots ? mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId)) : nullptr;
			for (uint8_t index = 0; player && index < 3; ++index) {
				const auto playerClass = player->GetCreatureClass(index);
				guids.add(playerClass ? playerClass->GetPassiveModifier() : 0u);
			}
			return guids;
		};

		// The client sets the player's mLockCamera flag (Darkspore.exe 0xa05020, 0xa05070).
		const auto lockCamera = [this](uint32_t playerId, bool locked) {
			if (const auto player = playerId < playerSlots ? mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId)) : nullptr) {
				player->SetCameraLocked(locked);
			}
		};
		nPlayer["LockCamera"] = [lockCamera](uint32_t playerId) { lockCamera(playerId, true); };
		nPlayer["UnlockCamera"] = [lockCamera](uint32_t playerId) { lockCamera(playerId, false); };

		// Client 0xa04ef0, 0xa04f60 and 0xa04fd0.
		const auto playerAt = [this](uint32_t playerId) {
			return playerId < playerSlots ? mGame.GetPlayerByIndex(static_cast<uint8_t>(playerId)) : nullptr;
		};
		nPlayer["HasBeatenThisLevel"] = [this, playerAt](uint32_t playerId) {
			const auto player = playerAt(playerId);
			return player && player->GetUser()->get_account().chainProgression >= mGame.GetChainData().GetLevelIndex();
		};
		nPlayer["UnlockNextAbility"] = [playerAt](uint32_t playerId) {
			if (const auto player = playerAt(playerId)) {
				player->UnlockNextAbility();
			}
		};
		nPlayer["UnlockSecondCreature"] = [playerAt](uint32_t playerId) {
			if (const auto player = playerAt(playerId)) {
				player->UnlockSecondHero();
			}
		};
		nPlayer["UnlockOverdrive"] = [playerAt](uint32_t playerId) {
			if (const auto player = playerAt(playerId)) {
				player->UnlockOverdrive();
			}
		};
		nPlayer["UnlockCrystals"] = [playerAt](uint32_t playerId) {
			if (const auto player = playerAt(playerId)) {
				player->UnlockCrystals();
			}
		};
		// One for each player, around the hero (0xa0bb10).
		nPlayer["DropCrystals"] = [this, playerAt, players](uint32_t playerId) {
			const auto player = playerAt(playerId);
			const auto hero = player ? player->GetDeployedCharacterObject() : nullptr;
			for (size_t count = hero ? players().size() : 0; count > 0; --count) {
				mGame.GetRewardDrops().DropOne(*hero, DropType::Catalysts);
			}
		};
		nPlayer["IsOverdriveActive"] = [playerAt](uint32_t playerId) {
			const auto player = playerAt(playerId);
			return player && player->GetOverdrive().IsActive();
		};
		nPlayer["CanUseOverdrive"] = [playerAt](uint32_t playerId) {
			const auto player = playerAt(playerId);
			return player && player->GetOverdrive().CanStart();
		};
		nPlayer["StartOverdrive"] = [this, playerAt](uint32_t playerId) {
			mGame.GetSquadOverdrive().Start(playerAt(playerId));
		};
	}

	void Lua::RegisterAttributes() {
		auto attributes = mState.new_usertype<Game::Attributes>("Attributes", sol::no_constructor);
		attributes["GetValue"] = sol::resolve<float(uint8_t) const>(&Game::Attributes::GetValue);
		attributes["SetValue"] = sol::resolve<void(uint8_t, float)>(&Game::Attributes::SetValue);

		attributes["GetOwnerObject"] = &Game::Attributes::GetOwnerObject;
	}

	void Lua::RegisterObject() {
		auto object = mState.new_usertype<Object>("Object", sol::no_constructor);
		object["IsValid"] = &LuaFunction::Object::IsValid;

		object["GetId"] = &Object::GetId;
		object["MirrorBaseAttributes"] = &Object::MirrorBaseAttributes;
		object["GetName"] = &LuaFunction::Object::GetName;
		object["GetPrivateTable"] = &LuaFunction::Object::GetPrivateTable;

		object["GetPosition"] = &Object::GetPosition;
		object["SetPosition"] = &Object::SetPosition;

		object["GetOrientation"] = &Object::GetOrientation;
		object["SetOrientation"] = &Object::SetOrientation;

		object["GetExtent"] = &Object::GetExtent;
		object["SetExtent"] = &Object::SetExtent;

		object["GetType"] = &Object::GetType;
		object["GetNpcType"] = &Object::GetNpcType;

		object["GetFacing"] = &LuaFunction::Object::GetFacing;
		object["GetObjectAngleDeg"] = &LuaFunction::Object::GetObjectAngleDeg;
		object["GetFootprintRadius"] = &Object::GetFootprintRadius;
		object["GetNearbySpot"] = [this](const Object& center, float range, bool inCircle) {
			// As often as the client tries (0xa0dbe0).
			constexpr int mostTries = 20;

			const Navigation::Walker walker { center.GetPosition(), center.GetFootprintRadius() };
			auto spot = walker.position;
			for (int i = 0; i < mostTries; ++i) {
				const float first = utils::random::get(0.f, 1.f);
				const float second = utils::random::get(0.f, 1.f);
				spot = inCircle
					? NearbySpot::InCircle(walker.position, range, first, second)
					: NearbySpot::InSquare(walker.position, center.GetOrientation(), range, first, second);
				if (mGame.GetNavigation().IsReachable(walker, spot)) {
					break;
				}
			}
			return std::make_tuple(spot.x, spot.y, spot.z);
		};
		object["GetCreatureType"] = &Object::GetCreatureType;
		object["GetRightDirection"] = &LuaFunction::Object::GetRightDirection;
		object["GetCenterPoint"] = &Object::GetCenterPoint;

		object["SetTickOverride"] = sol::resolve<void(sol::protected_function)>(&Object::SetTickOverride);

		object["Move"] = &LuaFunction::Object::Move;

		object["GetHealth"] = &Object::GetHealth;
		object["GetMaxHealth"] = &Object::GetMaxHealth;
		object["SetHealth"] = &Object::SetHealth;
		object["Kill"] = &Object::Kill;
		object["GetHitDescriptors"] = [](const Object& self) { return self.GetLastHit().flags; };
		object["GetHitDirection"] = &LuaFunction::Object::GetHitDirection;
		object["IsCorpseFadingAway"] = &Object::IsCorpseFadingAway;
		object["SetCorpseFadingAway"] = &Object::SetCorpseFadingAway;
		object["SetDeathTimer"] = &Object::SetDeathTimer;

		object["GetMana"] = &Object::GetMana;
		object["GetMaxMana"] = &Object::GetMaxMana;
		object["SetMana"] = &Object::SetMana;

		object["GetOwnerObject"] = &Object::GetOwnerObject;
		object["GetAggroDelegate"] = &Object::GetAggroDelegate;
		object["SetAggroDelegate"] = &Object::SetAggroDelegate;

		// Objects without an AI hate no one.
		object["AddThreat"] = [](Object& self, const Object& target, float amount) {
			if (auto* ai = self.GetAI()) { ai->AddThreat(target, amount); }
		};
		object["GetThreat"] = [](Object& self, uint32_t targetId) {
			const auto* ai = self.GetAI();
			return ai ? ai->GetThreat(targetId) : 0.f;
		};
		object["Alert"] = [](Object& self, const Object& target) {
			if (auto* ai = self.GetAI()) { ai->Alert(target); }
		};
		object["OverrideOpening"] = [](Object& self, uint32_t ability) {
			if (auto* ai = self.GetAI()) { ai->OverrideOpening(ability); }
		};
		object["SkipOpening"] = [](Object& self) {
			if (auto* ai = self.GetAI()) { ai->SkipOpening(); }
		};
		object["IsCreature"] = &Object::IsCreature;
		object["SetOwnerObject"] = &Object::SetOwnerObject;
		object["SetSpawnModifier"] = &Object::SetSpawnModifier;

		object["PlayAnimationSequence"] = [this](sol::this_state L, sol::object objectValue, sol::table sequenceTable) {
			auto ability = LuaGetAbility(L);
			if (!ability) {
				LogError(L, "Object.PlayAnimationSequence", "You may not call this function outside of an ability");
				return;
			}

			auto object = LuaGetObject(mGame.GetObjectManager(), objectValue);
			if (object) {

			}
		};

		object["SetAnimationState"] = &LuaFunction::Object::SetAnimationState;
		object["ResetAnimationState"] = &LuaFunction::Object::ResetAnimationState;
		object["SetAnimationStateToDeath"] = &LuaFunction::Object::SetAnimationStateToDeath;
		object["SetAnimationStateToAggro"] = &LuaFunction::Object::SetAnimationStateToAggro;
		object["SetAnimationStateToEnterPassiveIdle"] = &LuaFunction::Object::SetAnimationStateToEnterPassiveIdle;
		object["SetGraphicsState"] = &LuaFunction::Object::SetGraphicsState;

		object["GetAttributeSnapshot"] = &LuaFunction::Object::GetAttributeSnapshot;
		object["SetAttributeSnapshot"] = &LuaFunction::Object::SetAttributeSnapshot;

		object["GetAttributeValue"] = sol::resolve<float(uint8_t) const>(&Object::GetAttributeValue);
		object["SetAttributeValue"] = sol::resolve<void(uint8_t, float)>(&Object::SetAttributeValue);

		object["GetPrimaryAttributeValue"] = &Object::GetPrimaryAttributeValue;
		object["GetWeaponDamage"] = &LuaFunction::Object::GetWeaponDamage;

		object["GetMarkerId"] = &Object::GetMarkerId;
		object["SetMarkerId"] = &Object::SetMarkerId;

		object["GetScale"] = &Object::GetScale;
		object["SetScale"] = &Object::SetScale;

		object["GetTeam"] = &Object::GetTeam;
		object["SetTeam"] = &Object::SetTeam;
		object["SetLinearVelocity"] = &Object::SetLinearVelocity;

		object["IsPlayerControlled"] = &Object::IsPlayerControlled;
		object["GetPlayerIndex"] = &Object::GetPlayerIndex;

		object["IsVisible"] = &Object::IsVisible;
		object["SetVisible"] = &Object::SetVisible;
		object["SetHasCollision"] = &Object::SetHasCollision;
		object["SetNavCollision"] = &Object::SetNavCollision;
		object["GetModifiedMovementSpeed"] = &Object::GetModifiedMovementSpeed;
		object["GetCurrentSpeed"] = &Object::GetCurrentSpeed;
		object["GetBodyRadius"] = &Object::GetBodyRadius;
		object["GetWalkDistanceLeft"] = [](const Object& self) {
			return self.HasLocomotionData() ? self.GetLocomotionData()->GetWalkDistanceLeft() : 0.f;
		};
		object["IsJumping"] = [](const Object& self) {
			return self.HasLocomotionData() && self.GetLocomotionData()->IsJumping();
		};

		object["IsMarkedForDeletion"] = &Object::IsMarkedForDeletion;
		object["MarkForDeletion"] = &Object::MarkForDeletion;

		object["IsCombatant"] = &LuaFunction::Object::IsCombatant;

		object["RestartCooldown"] = &LuaFunction::Object::RestartCooldown;
		object["ShiftCooldown"] = &LuaFunction::Object::ShiftCooldown;
		object["ClearCooldown"] = &LuaFunction::Object::ClearCooldown;
		object["PayForCast"] = &LuaFunction::Object::PayForCast;
		object["GetAbilityAttributeValue"] = &LuaFunction::Object::GetAbilityAttributeValue;
		object["ScaleCooldown"] = &LuaFunction::Object::ScaleCooldown;

		object["TakeDamage"] = &LuaFunction::Object::TakeDamage;
		object["Heal"] = &LuaFunction::Object::Heal;
		
		object["RequestAbility"] = [this](sol::this_state L, sol::object objectValue, sol::object attackerValue, uint32_t abilityId, int32_t rank) {
			// darkspore original = object.request_ability(ability, object, target, position, ...)
			const auto& ability = GetAbility(abilityId);
			if (!ability) {
				return;
			}

			const auto& objectManager = mGame.GetObjectManager();

			auto object = LuaGetObject(objectManager, objectValue);
			if (!object) {
				return;
			}
		};

		object["RequestModifier"] = [this](sol::this_state L, sol::object objectValue, sol::object attackerValue, uint32_t abilityId, int32_t rank) {
			//
		};

		object["AddEffect"] = &LuaFunction::Object::AddEffect;
		object["RemoveEffect"] = &LuaFunction::Object::RemoveEffect;
		object["RemoveEffectIndex"] = &LuaFunction::Object::RemoveEffectIndex;

		object["UseAbility"] = &LuaFunction::Object::UseAbility;
		object["DropLoot"] = &LuaFunction::Object::DropLoot;
		object["SetCanDropLoot"] = &Object::SetCanDropLoot;
		object["SetWorthExperience"] = &Object::SetWorthExperience;

		object["GetSharedAbilityOffset"] = &LuaFunction::Object::GetSharedAbilityOffset;

		// Interactable data
		object["HasInteractableUsesLeft"] = &Object::HasInteractableUsesLeft;
		object["IncrementNumTimesUsed"] = &LuaFunction::Object::IncrementNumTimesUsed;

		// Agent blackboard
		object["GetTargetId"] = &Object::GetTargetId;
		object["GetNounName"] = [](const Object& self) { return self.GetNoun() ? self.GetNoun()->GetName() : std::string(); };
		object["GetGraphicsScale"] = [](const Object& self) { return self.GetNoun() ? self.GetNoun()->GetGraphicsScale() * self.GetScale() : 1.f; };
		object["SetOverrideMoveAnimation"] = &Object::SetOverrideMoveAnimation;
		object["GetPreAggroIdle"] = [](const Object& self) -> uint32_t {
			const auto brain = self.GetNoun() ? self.GetNoun()->GetAIDefinition() : nullptr;
			return brain && !brain->GetPreAggroIdle().empty() ? utils::hash_id(brain->GetPreAggroIdle()) : 0;
		};
		object["IsChanneling"] = [this](const Object& self) { return HasChannelledCast(self.GetId()); };
		object["SetTargetId"] = &Object::SetTargetId;

		object["IsStealthed"] = &LuaFunction::Object::IsStealthed;
		object["GetStealthType"] = &Object::GetStealthType;
		object["SetStealthType"] = &Object::SetStealthType;

		object["IsInCombat"] = &Object::IsInCombat;
		object["SetInCombat"] = &Object::SetInCombat;

		object["IsTargetable"] = &Object::IsTargetable;
		object["SetTargetable"] = &Object::SetTargetable;
		object["GetNPCRank"] = &Object::GetNPCRank;
		object["MakeElite"] = &Object::MakeElite;
		object["IsSameSpecies"] = [](const Object& self, const Object& other) { return self.GetNounId() == other.GetNounId(); };
		object["SetTargetable"] = &Object::SetTargetable;

		// Markers
		object["GetTeleporterDestination"] = &LuaFunction::Object::GetTeleporterDestination;
	}

	void Lua::RegisterAbility() {
		auto ability = mState.create_named_table("Ability");
		ability["Register"] = [this](sol::this_state L, sol::table ability) {
			// TODO: validate ability
			if (ability == sol::nil) {
				LogError(L, "Ability.Register", "ability is nil");
				return;
			}

			const auto& nameOption = ability["name"].get<sol::optional<std::string>>();
			if (!nameOption) {
				LogError(L, "Ability.Register", "ability has no name");
				return;
			}
			
			const auto& name = nameOption.value();
			if (auto [it, inserted] = mAbilities.try_emplace(utils::hash_id(name)); inserted) {
				ability["id"] = it->first;
				it->second = std::make_shared<Ability>(*this, std::move(ability), name, it->first);
			} else {
				LogError(L, "Ability.Register", "trying to register " + name + " when it already exists");
			}
		};

		ability["TargetInRangeAtStart"] = [this](sol::this_state L) -> bool {
			auto ability = LuaGetAbility(L);
			if (!ability) {
				LogError(L, "Ability.TargetInRangeAtStart", "You may not call this function outside of an ability");
				return false;
			}
			return true;
		};
	}
}
