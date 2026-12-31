
// Include
#include "locomotion.h"
#include "gravityfield.h"
#include "object.h"
#include "objectmanager.h"
#include "instance.h"
#include "lua.h"

#include "actionevents.h"
#include "facing.h"
#include "orbit.h"
#include "projectilemotion.h"

#include "raknet/types.h"
#include "utils/functions.h"

#include <algorithm>
#include <format>

// unknown functions
namespace {
	// Approximate: how near its landing a thrown shot may touch the ground without that being a wall.
	constexpr float landingRoom = 1.f;

	void Func(Game::Object& object) {}

	// The way from one point to another, or the current facing when they are the same point
	// (a direction of length 0 would make the facing NaN).
	// A follow, as the client's FollowAsPet (0xa14b40) writes it. The client walks a pet to the
	// partial goal from LocomotionDataUnreliableUpdate either way (see Instance::MoveObject).
	constexpr uint32_t FollowGoalFlags = 0x400;

	glm::vec3 FacingToward(const glm::vec3& from, const glm::vec3& to, const glm::vec3& current) {
		const auto direction = to - from;
		return glm::length(direction) > 0.0001f ? glm::normalize(direction) : current;
	}

	// The client turns the object by itself. The server's own copy has to turn too: scripts place a
	// shot's launch point with it (Jinx's first skull after a swap flew off the way Jinx had stood).
	void TurnObject(Game::Object& object, const glm::vec3& facing) {
		if (const auto orientation = Game::OrientationFromDirection(facing)) {
			object.SetOrientation(*orientation);
		}
	}
}

// Game
namespace Game {
	/*
		Goal flag meanings
			0x001 = something (can combine with 0x002, 0x400)
			0x002 = use facing
			0x004 = unknown
			0x008 = use external velocity
			0x020 = used in Stop and ClearExternalVelocity (allows use of flags 0x100, 0x040, 0x004)
			0x040 = use target position / id
			0x080 = unknown (updates partial goal position)
			0x100 = use target id
			0x400 = requires target id (face target?)
			0x800 = used in (
				MoveTowardsObject
				MoveToPointExact
				MoveToCircleEdge
				MoveToPointWithinRange
				TurnToFace
			)
	*/

	// LobParameters
	void LobParameters::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x54);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset);
		Write(stream, mStartPosition);
		Write(stream, mDestination);
		Write(stream, mUpDirection);
		Write(stream, mPlaneVelocity);
		Write(stream, mHeight);
		Write(stream, mDuration);
		Write(stream, mBounceNumber);
		Write(stream, mBounceRestitution);
		Write(stream, mGroundCollisionOnly);
		Write(stream, mStopBounceOnCreatures);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x3C));
		Write(stream, mPlaneDirection);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x48));
		Write(stream, mPlaneLinear);
		Write(stream, mUpLinear);
		Write(stream, mUpQuadratic);

		stream.SetWriteOffset(writeOffset + size);
	}

	void LobParameters::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<9> reflector(stream);
		reflector.begin();
		reflector.write<0>(mPlaneLinear);
		reflector.write<1>(mUpLinear);
		reflector.write<2>(mUpQuadratic);
		reflector.write<3>(mUpDirection);
		reflector.write<4>(mPlaneDirection);
		reflector.write<5>(mBounceNumber);
		reflector.write<6>(mBounceRestitution);
		reflector.write<7>(mGroundCollisionOnly);
		reflector.write<8>(mStopBounceOnCreatures);
		reflector.end();
	}

	// ProjectileParameters
	void ProjectileParameters::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x3C);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset);
		Write(stream, mSpeed);
		Write(stream, mAcceleration);
		Write(stream, mJinkInfo);
		Write(stream, mRange);
		Write(stream, mSpinRate);
		Write(stream, mDirection);
		Write(stream, mProjectileFlags);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x24));
		Write(stream, mHomingDelay);
		Write(stream, mTurnRate);
		Write(stream, mTurnAcceleration);
		Write(stream, mPiercing);
		Write(stream, mIgnoreGroundCollide);
		Write(stream, mIgnoreCreatureCollide);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x34));
		Write(stream, mEccentricity);
		Write(stream, mCombatantSweepHeight);

		stream.SetWriteOffset(writeOffset + size);
	}

	void ProjectileParameters::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<15> reflector(stream);
		reflector.begin();
		reflector.write<0>(mSpeed);
		reflector.write<1>(mAcceleration);
		reflector.write<2>(mJinkInfo);
		reflector.write<3>(mRange);
		reflector.write<4>(mSpinRate);
		reflector.write<5>(mDirection);
		reflector.write<6>(mProjectileFlags);
		reflector.write<7>(mHomingDelay);
		reflector.write<8>(mTurnRate);
		reflector.write<9>(mTurnAcceleration);
		reflector.write<10>(mEccentricity);
		reflector.write<11>(mPiercing);
		reflector.write<12>(mIgnoreGroundCollide);
		reflector.write<13>(mIgnoreCreatureCollide);
		reflector.write<14>(mCombatantSweepHeight);
		reflector.end();
	}

	// Locomotion
	Locomotion::Locomotion(const ObjectPtr& object) : mObject(object) {
		Stop();
	}

	const ObjectPtr& Locomotion::GetObject() const {
		return mObject;
	}

	void Locomotion::Update(float deltaTime) {
		// The client plays the jump itself, so the server follows it without sending positions.
		if (mJumpArc) {
			mJumpSeconds += deltaTime;
			mObject->SetPositionSimulated(mJumpArc->GetPositionAt(mJumpSeconds));
			if (mJumpArc->IsFinished(mJumpSeconds)) {
				mJumpArc.reset();
			}
		}
		if (mWalk.IsWalking()) {
			WalkOn(deltaTime);
		}

		switch (mObject->GetMovementType()) {
			case MovementType::Pathfinding: {
				if (false) {
					mObject->SetLinearVelocity(glm::zero<glm::vec3>());
					mObject->SetAngularVelocity(glm::zero<glm::vec3>());
				}
				break;
			}

			case MovementType::Projectile: {
				Projectile(deltaTime);
				break;
			}

			case MovementType::Ballistic: {
				break;
			}

			case MovementType::HomingProjectile: {
				Projectile(deltaTime, SteerToTarget(deltaTime));
				break;
			}

			case MovementType::Lobbed: {
				FlyLob(deltaTime);
				break;
			}

			case MovementType::OrbitOwner: {
				OrbitOwner(deltaTime);
				break;
			}

			case MovementType::GroundRoll: {
				GroundRoll(deltaTime);
				break;
			}
		}
		/*
		if (mObject.IsPlayerControlled() && utils::enum_helper<GoalFlags>::test(mGoalFlags, 1U << 7)) {
			pvVar16 = FUN_00a18600((int)pvVar3);
			local_f8 = pvVar16->x;
			local_f4 = pvVar16->y;
			local_f0 = pvVar16->z;
			(pLVar10->partial_goal_position).x = local_f8;
			(pLVar10->partial_goal_position).y = local_f4;
			(pLVar10->partial_goal_position).z = local_f0;
		} else {
			pfVar13 = FUN_009ee680(&local_88, pLVar10, pvVar3);
			(pLVar10->partial_goal_position).x = pfVar13->x;
			(pLVar10->partial_goal_position).y = pfVar13->y;
			(pLVar10->partial_goal_position).z = pfVar13->z;
		}
		*/

		if (JumpSimulation(1)) {
			// We are in a jumping state, ignore other movement.
			return;
		}

		if (mGoalFlags & 0x008) {
			if (mExternalLinearVelocity != glm::zero<glm::vec3>()) {

			}
			/*
			if ((((iVar8->external_linear_velocity).x != vec3_0158cc18.x) ||
				((iVar8->external_linear_velocity).y != vec3_0158cc18.y)) ||
				((iVar8->external_linear_velocity).z != vec3_0158cc18.z)) {
				local_f8 = (iVar8->external_linear_velocity).x;
				local_f4 = (iVar8->external_linear_velocity).y;
				local_f0 = (iVar8->external_linear_velocity).z;
				local_eb = 0;
				local_ec = 1;
				local_110 = SQRT(local_f0 * local_f0 + local_f4 * local_f4 + local_f8 * local_f8);
				fVar19 = 1.0 / (local_110 + 1.525879e-05);
				local_f8 = fVar19 * local_f8;
				local_f4 = local_f4 * fVar19;
				local_f0 = local_f0 * fVar19;
				local_e4 = local_f8;
				local_e0 = local_f4;
				local_dc = local_f0;
				FUN_00a17e70(pvVar3, &local_e4, local_110, &local_ec);
				pvVar16 = Object::GetFacing(pOVar2, &local_88);
				local_94 = pvVar16->x;
				local_90 = pvVar16->y;
				local_8c = pvVar16->z;
				FUN_00a18400(pvVar3, &local_94);
			}
			*/
		} else if (mGoalFlags & 0x020) {
			/*
			FUN_009eb420(pOVar2);
			bVar7 = FUN_00a187e0((int)pvVar3);
			if (bVar7 == false) {
				FUN_00a17e20(pvVar3, &local_112);
			}
			*/
		} else if (mTargetId == 0 || (mGoalFlags & 0x100)) {

		}
		/*
		uVar4 = iVar8->goal_flags;

		local_112 = true;
		if ((bVar6 == false) || ((object == pOVar2 && (param_2 == false)))) {
			if ((iVar8->target_id == 0) || ((uVar4 >> 8 & 1) != 0)) {
				if (*(char*)&iVar8->field_0x1a8 == '\0') {
					if ((uVar4 & 1) == 0) {
						if ((uVar4 >> 6 & 1) == 0) {
							pbVar20 = &local_114;
							local_114 = false;
						} else {
							fVar19 = iVar8->timeLocked - timeInSeconds;
							iVar8->timeLocked = fVar19;
							if (0.0 < fVar19) goto LAB_009ef634;
							fVar18 = (float10)FUN_009c18e0();
							pbVar20 = &local_112;
							iVar8->timeLocked = (float)(fVar18 * (float10)0.1 + (float10)0.2);
						}
						FUN_00a17e20(pvVar3, pbVar20);
					} else {
						fVar19 = iVar8->timeLocked - timeInSeconds;
						iVar8->timeLocked = fVar19;
						if (fVar19 <= 0.0) {
							fVar18 = (float10)FUN_009c18e0();
							pvVar16 = &iVar8->facingEx;
							iVar8->timeLocked = (float)(fVar18 * (float10)0.1 + (float10)0.2);
							if ((iVar8->goal_flags >> 1 & 1) == 0) {
								pvVar16 = &vec3_0158cc18;
							}
							local_ac = pvVar16->x;
							fStack168 = pvVar16->y;
							fStack164 = pvVar16->z;
							FUN_009ed610(pvVar3, &iVar8->goal_position);
						}
					}
				}
			} else {
				pOVar11 = GetSporeLabsObject(local_b8, iVar8->target_id);
				if (pOVar11 == (Object*)0x0) {
					local_114 = false;
					FUN_00a17e20(pvVar3, &local_114);
					goto LAB_009ef837;
				}
				pvVar16 = &iVar8->facingEx;
				if ((iVar8->goal_flags >> 1 & 1) == 0) {
					pvVar16 = &vec3_0158cc18;
				}
				local_a0 = pvVar16->x;
				local_9c = pvVar16->y;
				local_98 = pvVar16->z;
				FUN_009ed610(pvVar3, &pOVar11->position);
			}
		} else {
			fVar19 = (iVar8->field_0x160).x - (iVar8->partial_goal_position).x;
			local_b4 = iVar8->desired_stop_distance;
			fVar1 = (iVar8->field_0x160).y - (iVar8->partial_goal_position).y;
			local_c0 = local_b4;
			fVar5 = (iVar8->field_0x160).z - (iVar8->partial_goal_position).z;
			local_b0 = 0.0;
			pfVar15 = &local_110;
			local_110 = local_b4 - SQRT(fVar1 * fVar1 + fVar5 * fVar5 + fVar19 * fVar19);
			if (local_110 <= 0.0) {
				pfVar15 = &local_b0;
			}
			fVar19 = *pfVar15;
			iVar8->desired_stop_distance = fVar19;
			iVar8->allowed_stop_distance = fVar19;
			iVar8->goal_flags = uVar4 | 1;
			FUN_009ed610(pvVar3, &iVar8->partial_goal_position);
			iVar8->desired_stop_distance = local_c0;
			iVar8->allowed_stop_distance = local_c0;
		}
LAB_009ef634:
		FUN_009eb420(pOVar2);
		local_c8 = 1.0;
		if ((((iVar8->external_force).x != vec3_0158cc18.x) ||
			((iVar8->external_force).y != vec3_0158cc18.y)) ||
			((iVar8->external_force).z != vec3_0158cc18.z)) {
			pfVar15 = (float*)FUN_00a19540((int)pvVar3);
			local_d8 = 0.0;
			local_d4 = 0;
			local_d0 = pfVar15[3] * 0.7071068 - *pfVar15 * 0.7071068;
			local_cc = *pfVar15 * 0.7071068 - pfVar15[3] * -0.7071068;
			FUN_00412280(&local_7c);
			FUN_004c6620(&local_7c);
			puVar12 = (undefined4*)FUN_0040f240(local_24, &local_d8);
			local_10c = (iVar8->external_force).x;
			local_108 = (iVar8->external_force).y;
			iVar9 = 9;
			local_104 = (iVar8->external_force).z;
			puVar17 = local_68;
			while (iVar9 != 0) {
				iVar9 += -1;
				*puVar17 = *puVar12;
				puVar12 = puVar12 + 1;
				puVar17 = puVar17 + 1;
			}
			local_7c |= 2;
			local_7a += 1;
			FUN_00cb48f0(&local_7c, &local_10c);
			fVar19 = SQRT(local_10c * local_10c +
				local_108 * local_108 + local_104 * local_104);
			if (0.8 < fVar19) {
				fVar19 = 0.8 / fVar19;
				local_10c = local_10c * fVar19;
				local_108 = local_108 * fVar19;
				local_104 = local_104 * fVar19;
			}
			local_110 = SQRT(1.0 - local_10c * local_10c) + local_108;
			local_c8 = local_110;
			if (local_110 < DAT_0116bc90) {
				local_c8 = DAT_0116bc90;
			}
			if (DAT_0116bc94 < local_c8) {
				local_c8 = DAT_0116bc94;
			}
		}
		FUN_00a184d0(pvVar3, local_c8);
		*/
	}

	ProjectileParameters& Locomotion::GetProjectileParameters() {
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
		mDataBits.set(LocomotionDataBits::ProjectileParameters);
		return mProjectileParameters;
	}

	LobParameters& Locomotion::GetLobParameters() {
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
		mDataBits.set(LocomotionDataBits::LobParameters);
		return mLobParameters;
	}

	int32_t Locomotion::GetReflectedLastUpdate() const {
		return mReflectedLastUpdate;
	}

	void Locomotion::SetReflectedLastUpdate(int32_t lastUpdate) {
		mReflectedLastUpdate = lastUpdate;
		mDataBits.set(LocomotionDataBits::ReflectedLastUpdate);
	}

	const glm::vec3& Locomotion::GetGoalPosition() const {
		return mGoalPosition;
	}

	const glm::vec3& Locomotion::GetPartialGoalPosition() const {
		return mPartialGoalPosition;
	}

	const glm::vec3& Locomotion::GetFacing() const {
		return mFacing;
	}

	const glm::vec3& Locomotion::GetExternalLinearVelocity() const {
		return mExternalLinearVelocity;
	}

	const glm::vec3& Locomotion::GetExternalForce() const {
		return mExternalForce;
	}

	void Locomotion::SetExternalForce(const glm::vec3& force) {
		mExternalForce = force;
	}

	const glm::vec3& Locomotion::GetTargetPosition() const {
		return mTargetPosition;
	}

	const glm::vec3& Locomotion::GetExpectedGeoCollision() const {
		return mExpectedGeoCollision;
	}

	const glm::vec3& Locomotion::GetInitialDirection() const {
		return mInitialDirection;
	}

	const glm::vec3& Locomotion::GetOffset() const {
		return mOffset;
	}

	void Locomotion::SetInitialDirection(const glm::vec3& direction) {
		mInitialDirection = direction;
		mDataBits.set(LocomotionDataBits::InitialDirection);
	}

	void Locomotion::Deflect(const glm::vec3& direction) {
		SetInitialDirection(direction);
		SetReflectedLastUpdate(mReflectedLastUpdate + 1);
		SetExpectedGeoCollision(glm::zero<glm::vec3>());  // The old way's end; the flight looks for walls as it goes
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::ExpectGeoCollision() {
		const auto from = mObject->GetPosition();
		const auto end = TouchLevel(from, from + mProjectileParameters.mDirection * mProjectileParameters.mRange).value_or(glm::zero<glm::vec3>());
		if (end != mExpectedGeoCollision) {
			SetExpectedGeoCollision(end);
			mObject->GetGame().GetLua().Trace(std::format("WALL object={} from={:.1f},{:.1f},{:.1f} at={:.1f},{:.1f},{:.1f} range={:.1f}",
				mObject->GetId(), from.x, from.y, from.z, end.x, end.y, end.z, mProjectileParameters.mRange));
		}
	}

	void Locomotion::SetTargetPosition(const glm::vec3& position) {
		mTargetPosition = position;
		mDataBits.set(LocomotionDataBits::TargetPosition);
	}

	void Locomotion::SetExpectedGeoCollision(const glm::vec3& position) {
		mExpectedGeoCollision = position;
		mDataBits.set(LocomotionDataBits::ExpectedGeoCollision);
	}

	bool Locomotion::HasCollidedWithCreature() const {
		return mHasCollidedWithCreature;
	}

	void Locomotion::SetHasCollidedWithCreature(bool hasCollided) {
		mHasCollidedWithCreature = hasCollided;
	}
	
	bool Locomotion::HasCollided() const {
		return mHasCollided;
	}

	void Locomotion::SetHasCollided(bool hasCollided) {
		mHasCollided = hasCollided;
	}

	uint32_t Locomotion::GetGoalFlags() const {
		return mGoalFlags;
	}

	uint32_t Locomotion::GetTargetId() const {
		return mTargetId;
	}

	void Locomotion::SetTargetId(uint32_t targetId) {
		mTargetId = targetId;
		mDataBits.set(LocomotionDataBits::TargetId);
	}

	float Locomotion::GetAllowedStopDistance() const {
		return mAllowedStopDistance;
	}

	float Locomotion::GetDesiredStopDistance() const {
		return mDesiredStopDistance;
	}

	void Locomotion::SetGoalPosition(const glm::vec3& position) {
		// reset data
		mTargetId = 0;
		mFacing = glm::zero<glm::vec3>();
		mTargetPosition = glm::zero<glm::vec3>();
		mExternalLinearVelocity = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x001;
		mGoalPosition = position;
		// MoveObject places the object at the partial goal; a script's move goes all the way there.
		// A player's move sets its own partial goal right after (ActionCommand handler).
		mPartialGoalPosition = position;
		mAllowedStopDistance = 0;
		mDesiredStopDistance = 0;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::SetGoalPositionWithDistance(const glm::vec3& position, float distance) {
		SetGoalPosition(position);

		mAllowedStopDistance = distance;
		mDesiredStopDistance = distance;
	}

	void Locomotion::SetPartialGoalPosition(const glm::vec3& position) {
		mPartialGoalPosition = position;
	}
	
	void Locomotion::SetGoalObject(const ObjectPtr& object, float distance, bool useTargetPosition, bool unk) {
		if (!object) {
			return;
		}

		// As the client's setter (0xa149c0): a clean walk (0x001) at the target's position with the
		// target set, so the client keeps after it (0x9ea1a0) and stops at the distance. Its 0x040 and
		// 0x080 come from two arguments MoveToObject passes as false.
		SetGoalPosition(object->GetPosition());
		mTargetId = object->GetId();
		mGoalFlags |= (useTargetPosition ? 0x040 : 0) | (unk ? 0x080 : 0);

		mAllowedStopDistance = distance;
		mDesiredStopDistance = distance;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::SetGoalObjectEx(const ObjectPtr& object, float distance, bool useTargetPosition) {
		if (!object) {
			return;
		}

		mExternalLinearVelocity = glm::zero<glm::vec3>();

		// The fields the client's FollowAsPet writes: 0x400 (plus 0x040 when asked), the goal and the
		// target at the followed object, facing and target position zeroed. Darkspin sends 0x041
		// (zone/companion/raknet103/follow.go). An earlier try of 0x400 walked new pets off the map,
		// but that was the missing goal update (MoveObject).
		mGoalFlags = FollowGoalFlags | (useTargetPosition ? 0x040 : 0);
		mTargetId = object->GetId();
		mGoalPosition = object->GetPosition();
		mTargetPosition = glm::zero<glm::vec3>();
		mFacing = glm::zero<glm::vec3>();
		mAllowedStopDistance = distance;
		mDesiredStopDistance = distance;

		// The walk there stops short by the distance (MoveObject).
		mPartialGoalPosition = mGoalPosition;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::SetGoalFlags(uint32_t flags) {
		mGoalFlags = flags;
		mDataBits.set(LocomotionDataBits::GoalFlags);
	}

	void Locomotion::SetFacing(const glm::vec3& facingPosition) {
		// reset data
		mTargetId = 0;
		mAllowedStopDistance = 0;
		mDesiredStopDistance = 0;
		mExternalLinearVelocity = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x002 | 0x040;
		mGoalPosition = mObject->GetPosition();
		// Darkspin's attack pose sends it there too: a turn must not walk the hero to an older goal.
		mPartialGoalPosition = mGoalPosition;
		mTargetPosition = facingPosition;
		mFacing = FacingToward(mGoalPosition, mTargetPosition, mFacing);
		TurnObject(*mObject, mFacing);

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}
	
	void Locomotion::Stop() {
		// A jump cut short comes down where it was, not in mid-air.
		if (mJumpArc) {
			mObject->SetPositionSimulated(mJumpArc->GetGroundAt(mJumpSeconds));
		}
		mJumpArc.reset();
		mWalk.Clear();

		// reset data
		mTargetId = 0;
		mExternalLinearVelocity = glm::zero<glm::vec3>();
		mTargetPosition = glm::zero<glm::vec3>();
		mFacing = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x020;

		// It stops where it is: 0x020 places the object at its goal, which for something that never
		// moved (a pet, a turret, a hero before its first step) was still 0,0,0.
		HoldPosition();

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	bool Locomotion::Follow(const ObjectPtr& object, float distance) {
		// How far the followed object may move before the follow is sent again. A judgement call:
		// the client only marks the locomotion dirty, and a behavior asks again every update.
		constexpr float resendDistance = 1.f;

		if (!object) {
			return false;
		}

		const bool same = mGoalFlags == FollowGoalFlags && mTargetId == object->GetId() && mDesiredStopDistance == distance;
		if (same && glm::distance(mGoalPosition, object->GetPosition()) < resendDistance) {
			return false;
		}

		// Already close enough: nothing to walk (Darkspin sends no follow then either).
		if (glm::distance(mObject->GetPosition(), object->GetPosition()) <= distance) {
			return false;
		}

		SetGoalObjectEx(object, distance, false);
		return true;
	}

	bool Locomotion::IsStopped() const {
		return mGoalFlags == 0x020 && !mJumpArc && !mWalk.IsWalking() && mExternalLinearVelocity == glm::zero<glm::vec3>();
	}

	void Locomotion::TeleportAndFace(const glm::vec3& position, const glm::vec3& direction) {
		Stop();
		mGoalPosition = position;
		mPartialGoalPosition = position;
		if (glm::length(direction) > 0.0001f) {
			mFacing = glm::normalize(direction);
			mGoalFlags |= 0x002;
		}
	}

	void Locomotion::HoldPosition() {
		mGoalPosition = mObject->GetPosition();
		mPartialGoalPosition = mGoalPosition;
	}

	void Locomotion::TurnToFaceTargetObject(const ObjectPtr& object) {
		if (!object) {
			return;
		}

		// reset data
		mTargetPosition = glm::zero<glm::vec3>();
		mExternalLinearVelocity = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x100 | 0x002;
		HoldPosition();
		mTargetId = object->GetId();
		mFacing = FacingToward(mGoalPosition, object->GetPosition(), mFacing);
		TurnObject(*mObject, mFacing);

		auto radius = mObject->GetFootprintRadius();
		mAllowedStopDistance = radius;
		mDesiredStopDistance = radius;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}
	
	void Locomotion::MoveToPointWhileFacingTarget(const glm::vec3& position, const ObjectPtr& object) {
		if (!object) {
			return;
		}

		// reset data
		mFacing = glm::zero<glm::vec3>();
		mTargetPosition = glm::zero<glm::vec3>();
		mExternalLinearVelocity = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x001 | 0x100;
		mGoalPosition = position;
		mPartialGoalPosition = position;
		mTargetId = object->GetId();

		mAllowedStopDistance = 0;
		mDesiredStopDistance = 0;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}
	
	void Locomotion::ApplyExternalVelocity(const glm::vec3& velocity) {
		// reset data
		mTargetId = 0;
		mFacing = glm::zero<glm::vec3>();

		// set data
		mGoalFlags = 0x008;
		mExternalLinearVelocity = velocity;
		// The push starts from here, not from an old goal.
		mPartialGoalPosition = mObject->GetPosition();

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::ClearExternalVelocity() {
		// set data
		mGoalFlags = 0x020;
		mExternalLinearVelocity = glm::zero<glm::vec3>();
		HoldPosition();

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::ClearTargetObject() {
		// set data
		mGoalFlags &= ~0x040;
		mGoalFlags &= ~0x100;
		mTargetId = 0;

		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	void Locomotion::FaceObjectDuringMove(const ObjectPtr& object) {
		if (!object) {
			return;
		}

		mTargetId = object->GetId();
		mGoalFlags |= 0x100;
		// The walk goes on as it was, the client only adds whom to look at (0xa00740). MoveObject walks to the
		// partial goal, which may be a corner on the way. Something that never moved has 0,0,0 there.
		mPartialGoalPosition = mWalk.IsWalking() ? mWalk.GetGoal() : mObject->GetPosition();
	}

	const JumpArc* Locomotion::SlideToPoint(const glm::vec3& position, float speed) {
		const auto delta = position - mObject->GetPosition();
		return Jump(delta, glm::length(delta), speed, delta, 0.f, 0.f, 0.f, false);
	}

	// It lands where it is aimed or, as in the client (Darkspore.exe 0xa15240), where the ground ends
	// on the way there.
	const JumpArc* Locomotion::Jump(
		const glm::vec3& direction, float distance, float speed, const glm::vec3& facing,
		float minJumpHeight, float maxJumpHeight, float rangeToHitMaxJumpHeight, bool param_9
	) {
		const auto& start = mObject->GetPosition();
		const float length = glm::length(direction);
		const auto aim = length > 0 ? start + direction * (distance / length) : start;
		const auto landing = mObject->GetGame().GetNavigation().Slide({ start, mObject->GetWalkingRadius() }, aim);

		mWalk.Clear();
		mJumpArc = JumpArc::Build(start, landing - start, glm::distance(landing, start), speed, minJumpHeight, maxJumpHeight, rangeToHitMaxJumpHeight);
		mJumpSeconds = 0;
		if (!mJumpArc) {
			return nullptr;
		}
		mPartialGoalPosition = mJumpArc->GetDestination();

		const glm::vec3 flatFacing(facing.x, facing.y, 0.f);
		if (glm::length(flatFacing) > 0.0001f) {
			// A direction, as everywhere else mFacing is set.
			mFacing = glm::normalize(flatFacing);
		}
		return &*mJumpArc;
	}

	bool Locomotion::IsJumping() const {
		return mJumpArc.has_value();
	}

	void Locomotion::StartWalk(const std::vector<glm::vec3>& corners) {
		mWalk.Start(mObject->GetPosition(), corners, mObject->GetWalkingSpeed());
		mPlayerWalk = false;
		if (!mObject->IsPlayerControlled()) {
			mPartialGoalPosition = mWalk.TakeNextCorner().value_or(mWalk.GetPosition());
		}
		// An untimed walk (no speed) counts as there at once.
		mObject->SetPositionSimulated(mWalk.GetPosition());
	}

	void Locomotion::EndWalk() {
		mWalk.Clear();
		mPlayerWalk = false;
	}

	// The next command may put the hero elsewhere: the client's own walk need not be the same.
	void Locomotion::StartPlayerWalk(const std::vector<glm::vec3>& corners) {
		if (mObject->GetWalkingSpeed() > 0) {
			StartWalk(corners);
			mPlayerWalk = mWalk.IsWalking();
			// For the other players' games: its own takes no notice.
			mPartialGoalPosition = mWalk.TakeNextCorner().value_or(mWalk.GetPosition());
		}
	}

	bool Locomotion::EndPlayerWalk() {
		// The walk may have reached its goal by now; it was the player's all the same.
		const bool ended = mPlayerWalk;
		if (ended) {
			EndWalk();
		}
		return ended;
	}

	void Locomotion::StopWalking() {
		if (mWalk.IsWalking()) {
			Stop();
		}
	}

	void Locomotion::RerouteWalk() {
		if (!mWalk.IsWalking()) {
			return;
		}
		const bool isPlayerWalk = mPlayerWalk;
		StartWalk(mObject->GetGame().GetNavigation().Route({ mObject->GetPosition(), mObject->GetWalkingRadius() }, mWalk.GetGoal()));
		mPlayerWalk = isPlayerWalk && mWalk.IsWalking();
		if (isPlayerWalk) {
			mPartialGoalPosition = mWalk.TakeNextCorner().value_or(mWalk.GetPosition());
		}
		if (isPlayerWalk || !mObject->IsPlayerControlled()) {
			mObject->GetGame().SendWalkCorner(mObject);
		}
	}

	void Locomotion::WalkOn(float deltaTime) {
		if (const float speed = mObject->GetWalkingSpeed(); speed > 0) {
			mWalk.SetSpeed(speed * GravityField::WalkingScale(mExternalForce, mWalk.GetDirection()));
		}
		const auto from = mObject->GetPosition();
		mWalk.Advance(deltaTime);
		// A hero goes where its own client says.
		if (!mObject->IsPlayerControlled()) {
			KeepOffOthers(from, deltaTime);
		}
		mObject->SetPositionSimulated(mWalk.GetPosition());
		if (const auto corner = mWalk.TakeNextCorner(); corner && (mPlayerWalk || !mObject->IsPlayerControlled())) {
			mPartialGoalPosition = *corner;
			mObject->GetGame().SendWalkCorner(mObject);
		}
	}

	void Locomotion::KeepOffOthers(const glm::vec3& from, float deltaTime) {
		// Our own rule, so that nobody is stuck for good: after this long it goes through the others for a second,
		// or ends its walk when it is nearly there and the place is taken.
		constexpr float patience = 3.f;
		constexpr float passing = 1.f;
		constexpr float nearlyThere = 6.f;

		if (mPassingSeconds > 0) {
			mPassingSeconds -= deltaTime;
			return;
		}

		const auto to = mWalk.GetPosition();
		const float radius = mObject->GetWalkingRadius();
		const auto step = GetCrowd().Step(from, to, radius);
		if (step == glm::vec2(to)) {
			mHeldSeconds = 0;
			return;
		}

		const auto place = mObject->GetGame().GetNavigation().Slide({ from, radius }, glm::vec3(step, to.z));
		const bool isHeld = glm::distance(glm::vec2(place), glm::vec2(from)) < glm::distance(glm::vec2(to), glm::vec2(from)) * 0.5f;
		mHeldSeconds = isHeld ? mHeldSeconds + deltaTime : 0;
		if (mHeldSeconds < patience) {
			mWalk.SetAside(place);
			return;
		}

		mHeldSeconds = 0;
		if (mWalk.GetDistanceLeft() < nearlyThere) {
			mWalk.EndAt(place);
		} else {
			mWalk.SetAside(place);
			mPassingSeconds = passing;
			RerouteWalk();
		}
	}

	Crowd Locomotion::GetCrowd() const {
		// Wider than any two creatures and a step.
		constexpr glm::vec3 reach(8.f, 8.f, 3.f);

		std::vector<Crowd::Body> bodies;
		if (!mObject->HasCollision() || !mObject->HasNavCollision()) {
			return Crowd(std::move(bodies));
		}
		const auto owner = mObject->GetOwnerObject();
		const bool isHerosPet = owner && owner->IsPlayerControlled();
		const auto& position = mObject->GetPosition();
		for (const auto& other : mObject->GetGame().GetObjectManager().GetObjectsInRegion(BoundingBox(position - reach, position + reach), { NounType::Creature })) {
			if (other == mObject || !other->HasCollision() || !other->HasNavCollision() || other->IsInSquadReserve()) {
				continue;
			}
			if (isHerosPet && other->GetTeam() == mObject->GetTeam()) {
				continue;
			}
			bodies.push_back({ glm::vec2(other->GetPosition()), other->GetWalkingRadius() });
		}
		return Crowd(std::move(bodies));
	}

	float Locomotion::GetWalkDistanceLeft() const {
		return mWalk.GetDistanceLeft();
	}

	void Locomotion::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x290);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x08));
		Write(stream, mReflectedLastUpdate);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x44));
		mProjectileParameters.WriteTo(stream);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x84));
		Write(stream, mExpectedGeoCollision);
		Write(stream, mTargetId);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x9C));
		Write(stream, mInitialDirection);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0xD8));
		Write(stream, mLobStartTime);
		Write(stream, mLobPrevSpeedModifier);
		mLobParameters.WriteTo(stream);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x138));
		Write(stream, mOffset);
		Write(stream, mGoalFlags);
		Write(stream, mGoalPosition);
		Write(stream, mPartialGoalPosition);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x178));
		Write(stream, mFacing);
		Write(stream, mExternalLinearVelocity);
		Write(stream, mExternalForce);
		Write(stream, mAllowedStopDistance);
		Write(stream, mDesiredStopDistance);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x1AC));
		Write(stream, mTargetPosition);

		stream.SetWriteOffset(writeOffset + size);
	}

	void Locomotion::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<18> reflector(stream);
		reflector.begin();
		if (mDataBits.any()) {
			if (mDataBits.test(0)) { reflector.write<0>(mLobStartTime); }
			if (mDataBits.test(1)) { reflector.write<1>(mLobPrevSpeedModifier); }
			if (mDataBits.test(2)) { reflector.write<2>(mLobParameters); }
			if (mDataBits.test(3)) { reflector.write<3>(mProjectileParameters); }
			if (mDataBits.test(4)) { reflector.write<4>(mGoalFlags); }
			if (mDataBits.test(5)) { reflector.write<5>(mGoalPosition); }
			if (mDataBits.test(6)) { reflector.write<6>(mPartialGoalPosition); }
			if (mDataBits.test(7)) { reflector.write<7>(mFacing); }
			if (mDataBits.test(8)) { reflector.write<8>(mExternalLinearVelocity); }
			if (mDataBits.test(9)) { reflector.write<9>(mExternalForce); }
			if (mDataBits.test(10)) { reflector.write<10>(mAllowedStopDistance); }
			if (mDataBits.test(11)) { reflector.write<11>(mDesiredStopDistance); }
			if (mDataBits.test(12)) { reflector.write<12>(mTargetId); }
			if (mDataBits.test(13)) { reflector.write<13>(mTargetPosition); }
			if (mDataBits.test(14)) { reflector.write<14>(mExpectedGeoCollision); }
			if (mDataBits.test(15)) { reflector.write<15>(mInitialDirection); }
			if (mDataBits.test(16)) { reflector.write<16>(mOffset); }
			if (mDataBits.test(17)) { reflector.write<17>(mReflectedLastUpdate); }
		}
		reflector.end();
	}

	void Locomotion::WriteForceReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<18> reflector(stream);
		reflector.begin();
		reflector.write<9>(mExternalForce);
		reflector.end();
	}

	void Locomotion::WriteMoveReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<18> reflector(stream);
		reflector.begin();
		reflector.write<4>(mGoalFlags);
		reflector.write<5>(mGoalPosition);
		reflector.write<6>(mPartialGoalPosition);
		reflector.write<7>(mFacing);
		reflector.write<8>(mExternalLinearVelocity);
		reflector.write<9>(mExternalForce);
		reflector.write<10>(mAllowedStopDistance);
		reflector.write<11>(mDesiredStopDistance);
		reflector.write<12>(mTargetId);
		reflector.write<13>(mTargetPosition);
		reflector.end();
	}

	// Incorporeal and Intangible are not here: they are rolled once the shot reaches the creature
	// (PassesThrough), because this also sorts out creatures the sweep only comes near.
	bool Locomotion::CanHit(const ObjectPtr& collidingObject) const {
		const auto collidingId = collidingObject->GetId();
		if (mTargetId == collidingId) {
			return true;
		}

		// Corpses and wrecks have no collision.
		if (mObject->GetOwnerObject() == collidingObject || !collidingObject->HasCollision()) {
			return false;
		}

		const auto& noun = mObject->GetNoun();
		if (noun) {
			const auto& projectile = noun->GetProjectileData();
			if (projectile) {
				switch (projectile->GetTargetType()) {
					case TargetType::Enemies: return mObject->GetTeam() != collidingObject->GetTeam();
					case TargetType::Allies: return mObject->GetTeam() == collidingObject->GetTeam();
					case TargetType::Any: return true;
					case TargetType::None: return false;
				}
			}
		}
		return false;
	}

	// The client's hit test (0xa2f7f0) checks its pass list first, then rolls Incorporeal (0x37)
	// against a random number and tests Intangible (0x1d). A creature written down for the first
	// time hears Incorporeal (0xa2f720), from the creature's side: GUID 1 itself, GUID 2 the shot.
	bool Locomotion::PassesThrough(uint32_t creatureId) {
		auto& game = mObject->GetGame();
		const auto creature = game.GetObjectManager().Get(creatureId);
		if (!creature) {
			return false;
		}

		const auto result = mPassedThrough.Check(creatureId,
			creature->GetAttributeValue(AttributeType::Incorporeal),
			creature->GetAttributeValue(AttributeType::Intangible),
			utils::random::get<float>(0.f, 1.f));
		if (result == ProjectilePassList::Result::PassesFirstTime) {
			if (auto events = game.GetActionEvents()) {
				events->Incorporeal(creatureId, mObject->GetId());
			}
		}
		return result != ProjectilePassList::Result::Hits;
	}

	glm::vec3 Locomotion::GetProjectileHalfExtent() const {
		const auto& noun = mObject->GetNoun();
		if (!noun) {
			return glm::zero<glm::vec3>();
		}

		const auto& projectile = noun->GetProjectileData();
		if (!projectile) {
			return glm::zero<glm::vec3>();
		}

		const auto& volume = projectile->GetCreatureCollisionVolume();
		if (!volume) {
			return glm::zero<glm::vec3>();
		}

		if (volume->GetShape() == CollisionShape::Sphere) {
			return glm::vec3(volume->GetSphereRadius());
		}
		return volume->GetBoxExtents() * 0.5f;
	}

	std::optional<glm::vec3> Locomotion::TouchLevel(const glm::vec3& from, const glm::vec3& to) const {
		const auto& noun = mObject->GetNoun();
		if (!noun || !noun->GetProjectileData() || !noun->GetProjectileData()->GetOtherCollisionVolume()) {
			return std::nullopt;
		}

		// Every shot in the game is a ball to the level.
		const float radius = noun->GetProjectileData()->GetOtherCollisionVolume()->GetSphereRadius();
		const auto contact = mObject->GetGame().GetGeometry().Sweep(from, to, radius);
		return contact ? std::optional(contact->point) : std::nullopt;
	}

	// A straight shot's end is known since its launch. One that follows a target, or was pushed or turned
	// round, looks at every step (0xa2fc20, 0xa30450).
	std::optional<glm::vec3> Locomotion::FindFlightEnd(const glm::vec3& position, const glm::vec3& step, bool followsTarget) const {
		if (mProjectileParameters.mIgnoreGroundCollide || mObject->GetMovementType() == MovementType::GroundRoll) {
			return std::nullopt;
		}
		if (followsTarget || mExpectedGeoCollision == glm::zero<glm::vec3>()) {
			return TouchLevel(position, position + step);
		}
		const auto left = mExpectedGeoCollision - position;
		return glm::dot(left, left) <= glm::dot(step, step) ? std::optional(mExpectedGeoCollision) : std::nullopt;
	}

	std::vector<SweepHit> Locomotion::SweepCreatures(const glm::vec3& from, const glm::vec3& to) {
		if (mProjectileParameters.mIgnoreCreatureCollide) {
			return {};
		}

		return mObject->GetGame().GetObjectManager().SweepObjects(from, to, GetProjectileHalfExtent(), { NounType::Creature, NounType::DestructibleOrnament }, mTargetId,
			[this](const ObjectPtr& object) { return !mHitIds.contains(object->GetId()) && CanHit(object); });
	}

	void Locomotion::BeginFlight() {
		mFlownDistance = 0;
		mHasSpentRange = false;
		mHomingDelay = HomingDelay(mProjectileParameters.mDirection);
	}

	float Locomotion::GetRangeLeft() const {
		return mProjectileParameters.mRange - mFlownDistance;
	}

	bool Locomotion::HasSpentRange() const {
		return mHasSpentRange;
	}

	bool Locomotion::TakeProjectileHit(SweepHit& hit) {
		if (mPendingHits.empty()) {
			return false;
		}

		hit = mPendingHits.front();
		mPendingHits.pop_front();
		return true;
	}

	void Locomotion::StartLob(const LobArc& arc, uint64_t startTime, bool groundCollisionOnly, bool stopBounceOnCreatures) {
		mLobArc = arc;
		mLobSeconds = 0;
		mHasCollided = false;

		mLobParameters.mStartPosition = arc.mStart;
		mLobParameters.mDestination = arc.mDestination;
		mLobParameters.mUpDirection = glm::vec3(0, 0, 1);
		mLobParameters.mPlaneVelocity = arc.mPlaneSpeed;
		mLobParameters.mHeight = arc.mHeight;
		mLobParameters.mDuration = arc.mDuration;
		mLobParameters.mBounceNumber = arc.mBounces;
		mLobParameters.mBounceRestitution = arc.mBounceRestitution;
		mLobParameters.mGroundCollisionOnly = groundCollisionOnly;
		mLobParameters.mStopBounceOnCreatures = stopBounceOnCreatures;
		mLobParameters.mPlaneDirection = arc.mPlaneDirection;
		mLobParameters.mPlaneLinear = arc.mPlaneSpeed;
		mLobParameters.mUpLinear = arc.mUpLinear;
		mLobParameters.mUpQuadratic = arc.mUpQuadratic;

		mLobStartTime = startTime;
		mLobPrevSpeedModifier = 0;
		mDataBits.set(LocomotionDataBits::LobStartTime);
		mDataBits.set(LocomotionDataBits::LobPreviousSpeedModifier);
		mDataBits.set(LocomotionDataBits::LobParameters);
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLocomotion);
	}

	std::optional<glm::vec3> Locomotion::GetLobLanding() const {
		return HasLobFinished() ? std::nullopt : std::optional(mLobArc->GetLanding());
	}

	bool Locomotion::HasLobFinished() const {
		return !mLobArc || mHasCollided || mLobSeconds >= mLobArc->mTotalDuration;
	}

	std::optional<glm::vec3> Locomotion::TouchCreature(const glm::vec3& from, const glm::vec3& to) {
		// One thrown at the ground that bounces on regardless need not look.
		if (mLobParameters.mGroundCollisionOnly && !mLobParameters.mStopBounceOnCreatures) {
			return std::nullopt;
		}
		for (const auto& hit : SweepCreatures(from, to)) {
			if (!PassesThrough(hit.id)) {
				return hit.position;
			}
		}
		return std::nullopt;
	}

	// The client flies its own copy, so this position is only for where the shot lands.
	void Locomotion::FlyLob(float deltaTime) {
		if (!mLobArc) {
			return;
		}

		const float before = mLobSeconds;
		mLobSeconds += deltaTime;
		const auto next = mLobArc->GetPositionAt(mLobSeconds);
		if (const auto touched = TouchCreature(mObject->GetPosition(), next)) {
			if (!mLobParameters.mGroundCollisionOnly) {
				mObject->SetPositionSimulated(*touched);
				mHasCollidedWithCreature = true;
				mHasCollided = true;
				return;
			}
			if (mLobParameters.mStopBounceOnCreatures) {
				mLobArc->StopAtNextLanding(before);
			}
		}
		// Approximate: only until it first comes down. Near its landing the ground is no obstacle.
		if (mLobSeconds < mLobArc->mDuration && !mProjectileParameters.mIgnoreGroundCollide) {
			const auto wall = TouchLevel(mObject->GetPosition(), next);
			if (wall && glm::distance(*wall, mLobArc->mDestination) > landingRoom) {
				mObject->SetPositionSimulated(*wall);
				mHasCollided = true;
				return;
			}
		}
		mObject->SetPositionSimulated(next);
	}

	// The client's homing update (0xa30450). A dead target is no longer followed. Not done: the random
	// weave, which only the client knows.
	bool Locomotion::SteerToTarget(float deltaTime) {
		const auto& target = mObject->GetGame().GetObjectManager().Get(mTargetId);
		if (!target || target->GetHealth() <= 0) {
			if (mHomingDelay.IsStanding()) {
				mObject->SetLinearVelocity(glm::normalize(mObject->GetLinearVelocity()) * mProjectileParameters.mSpeed);
				mHomingDelay = {};
			}
			return false;
		}

		auto& turnRate = mProjectileParameters.mTurnRate;
		if (turnRate <= 0) {
			turnRate = ProjectileMotion::DefaultTurnRate;
		}
		turnRate += mProjectileParameters.mTurnAcceleration * deltaTime;

		const auto toTarget = target->GetCenterPoint() - mObject->GetCenterPoint();
		if (toTarget == glm::zero<glm::vec3>()) {
			return true;
		}
		if (mProjectileParameters.mHomingDelay > 0) {
			mObject->SetLinearVelocity(mHomingDelay.Advance(glm::normalize(mObject->GetLinearVelocity()), glm::normalize(toTarget),
				mProjectileParameters.mSpeed, mProjectileParameters.mHomingDelay, deltaTime, turnRate * deltaTime));
		} else {
			mObject->SetLinearVelocity(ProjectileMotion::TurnToward(mObject->GetLinearVelocity(), glm::normalize(toTarget), turnRate * deltaTime));
		}
		return true;
	}

	void Locomotion::Projectile(float value, bool followsTarget) {
		if (mReflectedCurrentUpdate != mReflectedLastUpdate) {
			SetInitialDirection(glm::normalize(mObject->GetLinearVelocity()));
			mReflectedCurrentUpdate = mReflectedLastUpdate;
		}

		if (mExternalForce != glm::zero<glm::vec3>()) {
			mObject->SetLinearVelocity(mObject->GetLinearVelocity() + mExternalForce * value);
			SetExpectedGeoCollision(glm::zero<glm::vec3>());
		}

		mObject->SetLinearVelocity(ProjectileMotion::Accelerate(mObject->GetLinearVelocity(), mProjectileParameters.mAcceleration, value));

		glm::vec3 movementSpeed;
		if (mObject->IsImmobilized()) {
			movementSpeed = glm::zero<glm::vec3>();
		} else {
			const float speedBuff = std::max(1 + mObject->GetAttributeValue(AttributeType::MovementSpeedBuff), 0.f);
			movementSpeed = mObject->GetLinearVelocity() * value * speedBuff;
		}

		// A shot goes no further than its range, and a contact right at the end of it is a miss.
		const auto position = mObject->GetPosition();
		const float step = glm::length(movementSpeed);
		const float rangeLeft = GetRangeLeft();
		const bool reachesRange = mProjectileParameters.mRange > 0 && step >= rangeLeft;
		if (reachesRange && step > 0) {
			movementSpeed *= std::max(rangeLeft, 0.f) / step;
		}

		// A normal shot stops at its first hit. A piercing shot keeps every hit, and scripts take
		// them one at a time, so they wait here.
		for (const auto& hit : SweepCreatures(position, position + movementSpeed)) {
			if (reachesRange && hit.distance >= rangeLeft) {
				continue;
			}

			// Looked at last, so only a creature the shot really reaches rolls.
			if (PassesThrough(hit.id)) {
				continue;
			}

			mHitIds.insert(hit.id);
			mPendingHits.push_back(hit);
			mHasCollidedWithCreature = true;
			if (!mProjectileParameters.mPiercing) {
				mFlownDistance += hit.distance;
				mObject->SetPositionSimulated(hit.position);
				mObject->SetLinearVelocity(glm::zero<glm::vec3>());
				return;
			}
		}

		if (const auto end = FindFlightEnd(position, movementSpeed, followsTarget)) {
			mFlownDistance += glm::distance(position, *end);
			mObject->SetPositionSimulated(*end);
			mHasCollided = true;
			return;
		}

		// The client flies its own copy, so this position is only for finding hits.
		mObject->SetPositionSimulated(mObject->GetPosition() + movementSpeed);
		mFlownDistance += glm::length(movementSpeed);
		mHasSpentRange = reachesRange;

		const auto& angularVelocity = mObject->GetAngularVelocity();
		if (angularVelocity != glm::zero<glm::vec3>()) {
			// unknown "unaff_retaddr" used here aswell.
			const auto& orientation = mObject->GetOrientation();
			mObject->SetOrientation(glm::normalize(orientation + (orientation * glm::quat(0, angularVelocity * 0.5f))));
		}
	}

	void Locomotion::OrbitOwner(float deltaTime) {
		const auto& noun = mObject->GetNoun();
		const auto& owner = mObject->GetOwnerObject();
		if (!noun || !noun->GetOrbitData() || !owner) {
			return;
		}

		const auto& data = *noun->GetOrbitData();
		const Orbit orbit(data.GetHeight(), data.GetRadius(), data.GetSpeed() * (1 + mObject->GetAttributeValue(AttributeType::MovementSpeedBuff)));
		if (mOffset == glm::zero<glm::vec3>()) {
			mOffset = Orbit::GetDirection(owner->GetPosition(), mObject->GetPosition(), owner->GetOrientation() * glm::vec3(0, 1, 0));
		}
		mOffset = orbit.Turn(mOffset, owner->GetOrientation() * glm::vec3(0, 0, 1), deltaTime);
		mObject->SetPositionSimulated(orbit.GetPosition(owner->GetPosition(), mOffset));
	}

	void Locomotion::GroundRoll(float deltaTime) {
		const auto& velocity = mObject->GetLinearVelocity();
		const float stretch = glm::length(glm::vec2(velocity)) * deltaTime;
		if (stretch > 0) {
			const auto& navigation = mObject->GetGame().GetNavigation();
			const auto here = mObject->GetPosition();
			const auto ground = navigation.Closest(here).z;
			const auto ahead = navigation.Closest(here + glm::vec3(velocity.x, velocity.y, 0) * deltaTime).z;

			const auto along = ProjectileMotion::RollAlong(velocity, stretch, ahead - ground);
			if (!along) {
				mHasCollided = true;
				return;
			}
			mObject->SetPositionSimulated({ here.x, here.y, ground });
			mObject->SetLinearVelocity(*along);
		}
		Projectile(deltaTime);
	}


	bool Locomotion::JumpSimulation(float value) {
		return false;
	}
}
