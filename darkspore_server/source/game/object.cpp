
// Include
#include "object.h"
#include "approachside.h"

#include "aicontrol.h"
#include "aitargeting.h"
#include "attackerdamage.h"
#include "bodysphere.h"
#include "hitreaction.h"
#include "victimdamage.h"
#include "attributelimits.h"
#include "attributemirror.h"
#include "facing.h"
#include "gambitrunner.h"
#include "healing.h"
#include "objectmanager.h"
#include "instance.h"
#include "catalyst.h"
#include "config.h"
#include "conditionregistry.h"
#include "difficultytuning.h"
#include "gamerules.h"
#include "magicnumbers.h"
#include "modifiersystem.h"
#include "partystrength.h"
#include "squadsharing.h"
#include "statshares.h"

#include "sporenet/part.h"

#include "utils/functions.h"
#include "utils/log.h"

#include <algorithm>
#include <utility>
#include <optional>

// difficulty tuning

// Game
namespace Game {
	// CombatantData
	void CombatantData::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x70);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x40));
		Write(stream, mHitPoints);
		Write(stream, mManaPoints);

		stream.SetWriteOffset(writeOffset + size);
	}

	void CombatantData::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<2> reflector(stream);
		reflector.begin();
		reflector.write<0>(mHitPoints);
		reflector.write<1>(mManaPoints);
		reflector.end();
	}

	// InteractableData
	InteractableData::InteractableData(const ObjectPtr& object) : mObject(object) {}

	uint32_t InteractableData::GetAbility() const {
		return mAbility;
	}

	void InteractableData::SetAbility(uint32_t ability) {
		mAbility = ability;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateInteractableData);
	}

	int32_t InteractableData::GetTimesUsed() const {
		return mTimesUsed;
	}

	void InteractableData::SetTimesUsed(int32_t timesUsed) {
		mTimesUsed = timesUsed;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateInteractableData);
	}

	int32_t InteractableData::GetUsesAllowed() const {
		return mUsesAllowed;
	}

	void InteractableData::SetUsesAllowed(int32_t usesAllowed) {
		mUsesAllowed = usesAllowed;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateInteractableData);
	}

	void InteractableData::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x34);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x08));
		Write(stream, mTimesUsed);
		Write(stream, mUsesAllowed);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x14));
		Write(stream, mAbility);

		stream.SetWriteOffset(writeOffset + size);
	}

	void InteractableData::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<3> reflector(stream);
		reflector.begin();
		reflector.write<0>(mTimesUsed);
		reflector.write<1>(mUsesAllowed);
		reflector.write<2>(mAbility);
		reflector.end();
	}

	// LootData
	LootData::LootData(const ObjectPtr& object) : mObject(object) {}

	uint32_t LootData::GetRigblockAsset() const {
		return mRigblockAsset;
	}

	uint32_t LootData::GetPrefixAsset() const {
		return mPrefixAssetId;
	}

	uint32_t LootData::GetPrefixSecondaryAsset() const {
		return mSecondaryPrefixAssetId;
	}

	uint32_t LootData::GetSuffixAsset() const {
		return mSuffixAssetId;
	}

	int32_t LootData::GetLevel() const {
		return mItemLevel;
	}

	int32_t LootData::GetRarity() const {
		return mRarity;
	}

	int32_t LootData::GetCatalystLevel() const {
		return mCatalystLevel;
	}

	void LootData::SetId(uint64_t id) {
		mId = id;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLootData);
	}

	void LootData::SetInstanceId(uint64_t id) {
		mInstanceId = id;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLootData);
	}

	void LootData::SetPart(const SporeNet::Part& part) {
		mRigblockAsset = part.GetRigblockAssetHash();
		mSuffixAssetId = part.GetSuffixAssetHash();
		mPrefixAssetId = part.GetPrefixAssetHash();
		mSecondaryPrefixAssetId = part.GetPrefixSecondaryAssetHash();
		mItemLevel = part.GetLevel();
		mRarity = static_cast<int32_t>(part.GetRarity());
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLootData);
	}

	void LootData::SetDNAAmount(float amount) {
		mDNAAmount = amount;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLootData);
	}

	void LootData::SetCatalystLevel(int32_t level) {
		mCatalystLevel = level;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateLootData);
	}

	void LootData::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x80);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x08));
		Write(stream, mCatalystLevel);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x10));
		Write(stream, mId);
		Write(stream, mRigblockAsset);
		Write(stream, mSuffixAssetId);
		Write(stream, mPrefixAssetId);
		Write(stream, mSecondaryPrefixAssetId);
		Write(stream, mItemLevel);
		Write(stream, mRarity);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x40));
		Write(stream, mInstanceId);
		Write(stream, mDNAAmount);

		stream.SetWriteOffset(writeOffset + size);
	}

	void LootData::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<10> reflector(stream);
		reflector.begin();
		reflector.write<0>(mCatalystLevel);
		reflector.write<1>(mId);
		reflector.write<2>(mRigblockAsset);
		reflector.write<3>(mSuffixAssetId);
		reflector.write<4>(mPrefixAssetId);
		reflector.write<5>(mSecondaryPrefixAssetId);
		reflector.write<6>(mItemLevel);
		reflector.write<7>(mRarity);
		reflector.write<8>(mInstanceId);
		reflector.write<9>(mDNAAmount);
		reflector.end();
	}

	// AgentBlackboard
	AgentBlackboard::AgentBlackboard(const ObjectPtr& object) : mObject(object) {}

	uint32_t AgentBlackboard::GetTargetId() const {
		return mTargetId;
	}

	void AgentBlackboard::SetTargetId(uint32_t id) {
		mTargetId = id;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateAgentBlackboardData);
	}

	uint32_t AgentBlackboard::GetNumAttackers() const {
		return mNumAttackers;
	}

	void AgentBlackboard::SetNumAttackers(uint32_t attackers) {
		if (mNumAttackers == attackers) {
			return;
		}
		mNumAttackers = attackers;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateAgentBlackboardData);
	}

	StealthType AgentBlackboard::GetStealthType() const {
		return mStealthType;
	}

	void AgentBlackboard::SetStealthType(StealthType stealthType) {
		mStealthType = stealthType;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateAgentBlackboardData);
	}

	bool AgentBlackboard::IsInCombat() const {
		return mInCombat;
	}

	void AgentBlackboard::SetInCombat(bool inCombat) {
		if (mInCombat == inCombat) {
			return;
		}
		mInCombat = inCombat;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateAgentBlackboardData);
	}

	bool AgentBlackboard::IsTargetable() const {
		return mTargetable;
	}

	void AgentBlackboard::SetTargetable(bool targetable) {
		mTargetable = targetable;
		mObject->SetFlags(mObject->GetFlags() | Object::Flags::UpdateAgentBlackboardData);
	}

	void AgentBlackboard::WriteTo(RakNet::BitStream& stream) const {
		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x598);

		auto writeOffset = ReallocateStream(stream, size);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x550));
		Write(stream, mTargetId);
		Write(stream, mInCombat);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x556));
		Write(stream, mStealthType);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x578));
		Write(stream, mTargetable);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x57C));
		Write(stream, mNumAttackers);

		stream.SetWriteOffset(writeOffset + size);
	}

	void AgentBlackboard::WriteReflection(RakNet::BitStream& stream) const {
		RakNet::reflection_serializer<5> reflector(stream);
		reflector.begin();
		reflector.write<0>(mTargetId);
		reflector.write<1>(mInCombat);
		reflector.write<2>(mStealthType);
		reflector.write<3>(mTargetable);
		reflector.write<4>(mNumAttackers);
		reflector.end();
	}

	// Modifier
	Modifier::Modifier(const ObjectPtr& object, uint32_t id) : mObject(object), mId(id) {
		// 
	}

	uint32_t Modifier::GetDuration() const {
		return mDuration;
	}

	void Modifier::SetDuration(uint32_t duration) {
		mDuration = duration;
	}

	void Modifier::ResetDuration() {
		mTimestamp = mObject->GetGame().GetTime();
		mDirty = true;
	}

	uint8_t Modifier::GetStackCount() const {
		return mStackCount;
	}

	void Modifier::SetStackCount(uint8_t count) {
		mStackCount = count;
		mDirty = true;
	}

	// AI
	AI::AI(Object& object) : mObject(object), mBehavior(object) {}

	namespace {
		// What marks an elite, and gives it its health and damage.
		const uint32_t eliteModifier = utils::hash_id("EliteModifier");

		// Turns smaller than this are not worth an orientation update.
		constexpr float turnRadians = 0.01f;

		// The longest alertRange in the game's data: how far to look for allies that hear a call.
		constexpr float furthestAlert = 25.f;

		TargetCandidate Describe(const Object& object) {
			return {
				.id = object.GetId(),
				.position = object.GetPosition(),
				.team = object.GetTeam(),
				.alive = !object.IsMarkedForDeletion() && !object.IsInSquadReserve() && object.GetHealth() > 0,
				.targetable = object.IsTargetable(),
				.stealthed = object.GetStealthType() != StealthType::None
			};
		}

		// Attribute 0x22 lets the agent see stealthed targets (0x9e3e50).
		bool DetectsStealth(const Object& object) {
			return object.GetAttributeValue(AttributeType::StealthDetection) > 0;
		}
	}

	void AI::OnTick() {
		if (mObject.IsDead()) {
			if (!mDied) {
				mDied = true;
				Die();
			}
			LieDead();
			return;
		}
		mDied = false;

		if (mObject.GetGame().GetModifiers().GetManager().GetController(mObject.GetId()) != 0) {
			// Free again, it takes a moment to choose. The Citadel's enemies queue to charge a friend; one that
			// chose at once began its discharge between two charges, and the second, a stun, always ended it.
			mThinkClock.Hold(mObject.GetGame().GetTime());
			return;
		}

		if (mObject.GetGame().GetCheats().enemiesAreFrozen && !IsHeroSummon(mObject)) {
			return;
		}

		if (RunsGambits(mObject)) {
			Think();
		} else {
			// A summon whose hero is gone leaves its behavior with its gambits.
			mBehavior.Exit();
			TickWithoutGambits();
		}
	}

	void AI::LoseControl() {
		mBehavior.Exit();
		auto& lua = mObject.GetGame().GetLua();
		if (lua.HasCastNeedingAgent(mObject.GetId())) {
			lua.EndCast(mObject.GetLuaThread());
		}
	}

	void AI::Die() {
		mBehavior.Exit();
		auto& lua = mObject.GetGame().GetLua();
		if (!lua.HasCastOutlivingAgent(mObject.GetId())) {
			lua.EndCast(mObject.GetLuaThread());
		}

		TellAlliesOfDeath();

		const auto* definition = Definition();
		if (definition && definition->GetDeathAbility() != 0) {
			Cast(definition->GetDeathAbility(), nullptr, mObject.GetPosition());
		}
	}

	// As the client does (0xa21160): once the last cast that outlives it is over, a dead creature runs
	// the game's own behavior, which shows its death, and takes the corpse away after a while.
	// One with a death ability has a death of its own, and that takes the corpse away. A film of 3-4 shows Orcus wither for
	// 15 s and leave his mask; with both at once he lay there whole and was gone after 10.
	// Knocked back, pulled or lifted, it lands first (all of those say finishOnDeath). One that died in Gravity Storm lay
	// down at once, was slammed after that and stood up again when the lift let go of it.
	void AI::LieDead() {
		const auto& noun = mObject.GetNoun();
		if (!noun || !noun->IsCreature() || mObject.IsMarkedForDeletion()) {
			return;
		}
		const auto* definition = Definition();
		const auto& lua = mObject.GetGame().GetLua();
		const bool diesItsOwnWay = definition && definition->GetDeathAbility() != 0 && lua.HasCastOf(mObject.GetId(), definition->GetDeathAbility());
		const bool isInTheAir = mObject.GetGame().GetModifiers().GetManager().HoldsTheDead(mObject.GetId());
		if (!diesItsOwnWay && !isInTheAir && !lua.HasCastOutlivingAgent(mObject.GetId())) {
			mBehavior.Run("nBehavior_Death");
		}
	}

	namespace {
		// Whether it circles, flees or wanders between its attacks, however close somebody is. In the client a combatIdle comes
		// after dying, attacking and following, with no other condition (0xa21160, 0xa21990, 0xa20f10, 0xa21e20).
		// A hero's summons stay in the fight instead: theirs is FollowOwner.
		bool MovesBetweenAttacks(const Object& agent, const AIDefinition& definition) {
			return !IsHeroSummon(agent) && !definition.GetCombatIdle().empty();
		}
	}

	void AI::Think() {
		auto& game = mObject.GetGame();
		if (!mThinkClock.IsTime(game.GetTime(), mObject.GetLuaThread() != nullptr, mObject.GetCooldowns())) {
			return;
		}

		const auto* definition = Definition();
		if (!definition) {
			return;
		}

		Perceive();
		const bool isOpening = Open(*definition);
		mObject.SetInCombat(IsFighting(*definition));
		if (isOpening) {
			return;
		}

		ChangePhase(*definition);
		const auto* phase = CurrentPhase(*definition);
		if (!phase) {
			RunIdle(*definition);
			return;
		}

		const GambitRunner runner(mObject, game.GetLua(), [this] { return GetBestTarget(); });
		const auto cast = runner.Choose(*phase, mGambit);

		// Out of reach: walk up to the target, and cast once there. Left to idle, Sage's saplings
		// (a 0.75 bite) only followed Sage while it fought.
		if (cast && !cast->inReach) {
			Pursue(*cast, runner.ReachDistance(*cast));
			return;
		}
		const bool wasPursuing = std::exchange(mPursuedId, 0) != 0;
		if (const auto& locomotion = mObject.GetLocomotionData(); locomotion && locomotion->GetWalkDistanceLeft() > 0) {
			if (!cast || (!wasPursuing && !MovesBetweenAttacks(mObject, *definition))) {
				return;
			}
			// In reach before it got where it was going: its target came to meet it. It attacks now, as the client's
			// follow ends in reach. Walking on, it was hit for seconds before it answered.
			locomotion->Stop();
		}

		// Paid as a player's cast is (cooldown and mana; a manual ability pays in its script), or the
		// same gambit would go again on the next think.
		// Between attacks it stays in the fight while an enemy is still inside its perception circle
		// (around its owner, as PetTargeting checks); its idle (FollowOwner) ran it back to Sage
		// between every bite. Once the owner walks off, the enemy leaves the circle and it follows.
		if (!cast && !MovesBetweenAttacks(mObject, *definition)) {
			const auto target = GetBestTarget();
			if (target && InPerceptionCircle(target->GetPosition(), target->GetFootprintRadius())) {
				return;
			}
		}
		if (!cast || !game.PayForCast(mObject.shared_from_this(), cast->ability->GetId(), mObject.GetNPCRank(), 0).allowed) {
			RunIdle(*definition);
			return;
		}

		// The ability takes over the agent's movement, so the idle is left first: its exit step
		// stops the agent, which would undo the turn and the ability's own moves.
		mBehavior.Exit();
		if (definition->FaceTarget() && cast->ability->FacesTarget() && cast->target && cast->target.get() != &mObject) {
			TurnToward(cast->target);
		}
		// The client walks every creature by itself (0x9ea1a0), and bodies or a corner cut short can leave
		// it steps away. An attack shall come from where the creature is seen, and be answered there.
		game.SendPlace(mObject.shared_from_this());
		if (cast->target && cast->target.get() != &mObject) {
			game.TraceReach(mObject.shared_from_this(), cast->target, cast->ability->GetId(), runner.Range(*cast));
		}
		// Its answer to what it heard, as the client drops a stimulus once it acted on it (0xa64780).
		mStimuli.Clear(StimulusFlag::AllyDied | StimulusFlag::AllyOfSameTypeDied);
		Cast(cast->ability, cast->target, cast->position);
	}

	bool AI::Open(const AIDefinition& definition) {
		if (!KeepsThreat()) {
			return false;
		}

		auto& opening = Opening(definition);
		const auto target = GetBestTarget();
		if (opening.IsFighting()) {
			// The opening ability still runs: no attack cuts it short.
			const bool busy = mObject.GetLuaThread() != nullptr;
			if (target || busy) {
				return busy;
			}
			opening.LoseEveryone();
		}

		if (!target || mObject.GetGame().GetTime() < mReactAt) {
			if (definition.AlwaysRun()) {
				return false;
			}
			const auto& idle = opening.Idle();
			mBehavior.Run(idle.empty() ? definition.GetPassiveIdle() : idle);
			return true;
		}

		mBehavior.Exit();
		const auto ability = opening.Notice(mAlerted);
		mObject.GetGame().TraceNotice(mObject.shared_from_this(), target, ability, mAlerted);
		if (!mAlerted) {
			CallAllies(*target);
		}
		mAlerted = false;
		return ability != 0 && Cast(ability, target, target->GetPosition());
	}

	bool AI::IsFighting(const AIDefinition& definition) {
		// An enemy that has only just seen someone still walks calmly; a hero's summon has no such moment.
		return GetBestTarget() && (!KeepsThreat() || Opening(definition).IsFighting());
	}

	AIOpening& AI::Opening(const AIDefinition& definition) {
		if (!mOpening) {
			mOpening.emplace(
				AIOpening::Start { definition.GetPreAggroIdle(), definition.GetFirstAggroAbility(), definition.GetFirstAlertAbility() },
				AIOpening::Start { definition.GetSecondaryPreAggroIdle(), definition.GetSecondaryFirstAggroAbility() },
				definition.GetSubsequentAggroAbility(), definition.GetSecondaryStartChance(), utils::random::get(0.f, 1.f));
		}
		return *mOpening;
	}

	void AI::Perceive() {
		const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
		if (!data || !KeepsThreat()) {
			return;
		}

		// Nearly every NPC's drop range is endless: once it has noticed someone it does not let go.
		const auto& objects = mObject.GetObjectManager();
		mThreat.RemoveIf([&](uint32_t id) {
			const auto target = objects.Get(id);
			return !target || !Describe(*target).alive
				|| glm::distance(target->GetPosition(), mObject.GetPosition()) > data->GetDropAggroRange();
		});

		for (const auto id : HostilesWithin(data->GetAggroRange())) {
			if (!mThreat.Contains(id)) {
				Hate(*objects.Get(id), ThreatList::noticed);
			}
		}
	}

	void AI::CallAllies(const Object& target) {
		const auto& position = mObject.GetPosition();
		for (const auto& ally : mObject.GetObjectManager().GetObjectsInRadius(BoundingSphere(position, furthestAlert), { NounType::Creature })) {
			if (ally.get() != &mObject && ally->GetTeam() == mObject.GetTeam() && ally->GetAI()) {
				ally->GetAI()->HearCall(target, glm::distance(position, ally->GetPosition()));
			}
		}
	}

	void AI::TellAlliesOfDeath() const {
		for (const auto& ally : mObject.GetObjectManager().GetObjectsInRadius(BoundingSphere(mObject.GetPosition(), furthestAlert), { NounType::Creature })) {
			if (ally.get() != &mObject && ally->GetTeam() == mObject.GetTeam() && ally->GetAI()) {
				ally->GetAI()->HearOfDeath(mObject);
			}
		}
	}

	void AI::HearOfDeath(const Object& ally) {
		const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
		if (!data || mObject.IsDead() || glm::distance(ally.GetPosition(), mObject.GetPosition()) > data->GetAlertRange()) {
			return;
		}
		const auto now = mObject.GetGame().GetTime();
		mStimuli.Raise(StimulusFlag::AllyDied, now);
		// A kind has several nouns, one for each strength, that share one definition.
		if (ally.GetNoun()->GetAIDefinition() == mObject.GetNoun()->GetAIDefinition()) {
			mStimuli.Raise(StimulusFlag::AllyOfSameTypeDied, now);
		}
	}

	bool AI::HasAbilityWith(Descriptors descriptors) const {
		const auto* definition = Definition();
		const auto* phase = definition ? CurrentPhase(*definition) : nullptr;
		return phase && std::ranges::any_of(phase->GetGambit(), [&](const GambitDefinition& gambit) {
			const auto ability = mObject.GetGame().GetLua().GetAbility(gambit.GetAbility());
			return ability && (static_cast<uint32_t>(ability->GetDescriptors()) & static_cast<uint32_t>(descriptors)) != 0;
		});
	}

	bool AI::HasStimulus(uint32_t flags) const {
		return mStimuli.IsActive(flags, mObject.GetGame().GetTime());
	}

	void AI::HearCall(const Object& target, float distance) {
		const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
		if (!data || !KeepsThreat() || !mThreat.IsEmpty() || distance > data->GetAlertRange() || Opening(*Definition()).IsFighting()) {
			return;
		}
		Alert(target);

		// Friends do not all jump at once (0x9e4640: 500 ms and up to 750 more).
		mReactAt = mObject.GetGame().GetTime() + static_cast<uint64_t>(utils::random::get(500.f, 1250.f));
	}

	void AI::TookDamageFrom(const Object& attacker, float amount) {
		if (!KeepsThreat() || attacker.GetTeam() == mObject.GetTeam()) {
			return;
		}
		// Hurt, it answers for itself and at once.
		mAlerted = false;
		mReactAt = 0;
		Hate(attacker, amount);
	}

	void AI::AddThreat(const Object& target, float amount) {
		if (!KeepsThreat()) {
			return;
		}
		if (mThreat.IsEmpty()) {
			SkipOpening();
		}
		Hate(target, amount);
	}

	float AI::GetThreat(uint32_t target) const {
		return mThreat.Get(target);
	}

	void AI::ReplaceTarget(uint32_t from, uint32_t to) {
		mThreat.Replace(from, to);
	}

	void AI::Alert(const Object& target) {
		if (!KeepsThreat() || mThreat.Contains(target.GetId())) {
			return;
		}
		mAlerted = mThreat.IsEmpty();
		mThreat.Add(target.GetId(), ThreatList::noticed, 0, 0);
	}

	void AI::OverrideOpening(uint32_t ability) {
		if (KeepsThreat()) {
			Opening(*Definition()).Override(ability);
		}
	}

	void AI::SkipOpening() {
		if (KeepsThreat()) {
			Opening(*Definition()).Skip();
		}
	}

	const AIDefinition* AI::Definition() const {
		const auto& noun = mObject.GetNoun();
		return noun ? noun->GetAIDefinition().get() : nullptr;
	}

	bool AI::KeepsThreat() const {
		const auto* definition = Definition();
		return definition && definition->CanFight() && RunsGambits(mObject) && !IsHeroSummon(mObject);
	}

	void AI::Hate(const Object& target, float amount) {
		mThreat.Add(target.GetId(), amount,
			target.GetAttributeValue(AttributeType::AggroIncrease), target.GetAttributeValue(AttributeType::AggroDecrease));
	}

	void AI::Pursue(const GambitCast& cast, float distance) {
		const auto& locomotion = mObject.GetLocomotionData();
		if (!locomotion || !cast.target) {
			return;
		}
		// Sent again once the target has moved a step, as a follow is, or something (a knockback) took
		// the agent off its way.
		constexpr float resendDistance = 1.f;
		const auto target = cast.target->GetPosition();
		const bool isWalking = locomotion->GetWalkDistanceLeft() > 0;
		const bool hasArrived = !isWalking && glm::distance(mObject.GetPosition(), locomotion->GetPartialGoalPosition()) < resendDistance;
		const bool isSameWalk = mPursuedId == cast.target->GetId() && glm::distance(mPursuedAt, target) < resendDistance;
		if (isWalking && isSameWalk) {
			return;
		}
		// Arrived and still out of reach: something keeps it from the side it wanted.
		mPursuitAttempt = hasArrived && isSameWalk ? mPursuitAttempt + 1 : 0;

		glm::vec3 away = mObject.GetPosition() - target;
		away.z = 0;
		if (glm::length(away) <= 0.0001f) {
			return;
		}

		// A walk to a point beside the target, not a follow: the client walks a follow straight at the
		// target, and the turn before the bite (sent at the server's spot) then walked the pet back to
		// the side spot and broke the bite.
		const auto approach = ChooseApproach(mObject.GetId(), mPursuitAttempt, distance, glm::length(away));
		const glm::vec3 side = glm::angleAxis(approach.angle, glm::vec3(0.f, 0.f, 1.f)) * glm::normalize(away);

		// The idle's exit stops the agent, so it goes before the walk, not after. That stop is not
		// sent: the client still walked the follow, and a stop at the server's guess of where it was
		// snapped the pet back up to 3 units as it turned to the enemy.
		{
			const MoveHold hold(mObject.GetGame(), mObject.GetId());
			mBehavior.Exit();
		}
		locomotion->SetGoalPosition(target + side * approach.distance);
		mPursuedId = cast.target->GetId();
		mPursuedAt = target;
		mObject.GetGame().MoveObject(mObject.shared_from_this(), *locomotion);
	}

	void AI::RunIdle(const AIDefinition& definition) {
		// An ability of the agent's that still runs owns its movement.
		if (mObject.GetLuaThread()) {
			return;
		}
		mBehavior.Run(mObject.IsInCombat() ? definition.GetCombatIdle() : definition.GetPassiveIdle());
	}

	void AI::OnRemoved() {
		mBehavior.Exit();
	}

	void AI::ChangePhase(const AIDefinition& definition) {
		auto& phases = Phases(definition);
		const auto before = phases.Current();
		auto& game = mObject.GetGame();
		phases.Advance([&](size_t index) {
			const auto& condition = *definition.GetNodes()[index].GetConditionData();
			return game.GetLua().GetConditions().Evaluate(condition.GetScript(), condition.GetProperties(), mObject.GetId()).passed;
		});
		if (phases.Current() != before) {
			mGambit = 0;
			game.GetLua().Trace(std::format("PHASE object={} node={}", mObject.GetId(), *phases.Current()));
		}
	}

	const Phase* AI::CurrentPhase(const AIDefinition& definition) const {
		const auto node = Phases(definition).Current();
		return node ? definition.GetNodes()[*node].GetPhaseData().get() : nullptr;
	}

	AIPhases& AI::Phases(const AIDefinition& definition) const {
		if (!mPhases) {
			std::vector<AIPhases::Node> nodes;
			for (const auto& node : definition.GetNodes()) {
				const auto& phase = node.GetPhaseData();
				const auto& condition = node.GetConditionData();
				// A condition whose file is missing leads nowhere, as holding always would be the wrong guess.
				nodes.push_back({
					.outputs = phase || condition ? node.GetOutputs() : std::vector<int32_t> {},
					.isPhase = phase != nullptr,
					.isStart = phase && phase->IsStartNode(),
					.activatesOnce = condition && condition->ActivatesOnce()
				});
			}
			mPhases.emplace(std::move(nodes));
		}
		return *mPhases;
	}

	std::vector<uint32_t> AI::GetAggroList() const {
		if (!KeepsThreat()) {
			const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
			return data ? HostilesWithin(data->GetAggroRange()) : std::vector<uint32_t> {};
		}

		auto targets = mThreat.Ordered();
		const bool detectsStealth = DetectsStealth(mObject);
		std::erase_if(targets, [&](uint32_t id) {
			const auto target = mObject.GetObjectManager().Get(id);
			return !target || !CanFight(Describe(*target), mObject.GetTeam(), detectsStealth, mObject.GetId());
		});
		return targets;
	}

	std::vector<uint32_t> AI::HostilesWithin(float radius) const {
		if (radius <= 0) {
			return {};
		}

		const auto objects = mObject.GetObjectManager().GetObjectsInRadius(BoundingSphere(mObject.GetPosition(), radius), { NounType::Creature });

		std::vector<TargetCandidate> candidates;
		candidates.reserve(objects.size());
		for (const auto& object : objects) {
			candidates.push_back(Describe(*object));
		}
		return OrderHostiles(mObject.GetPosition(), mObject.GetTeam(), radius, DetectsStealth(mObject), candidates, mObject.GetId());
	}

	bool AI::InPerceptionCircle(const glm::vec3& point, float radius) const {
		const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
		const float circle = data ? data->GetAggroRange() : 0.f;

		const auto owner = mObject.GetOwnerObject();
		const auto& center = owner ? owner->GetPosition() : mObject.GetPosition();
		return circle > glm::distance(point, center) - radius;
	}

	bool AI::MayWakeBehavior() const {
		return mObject.IsDead() || !mObject.IsInCombat() || GetBestTarget();
	}

	ObjectPtr AI::GetBestTarget() const {
		const auto ids = GetAggroList();
		return ids.empty() ? nullptr : mObject.GetObjectManager().Get(ids.front());
	}

	void AI::TurnToward(const ObjectPtr& target) {
		if (mObject.HasLocomotionData()) {
			mObject.GetLocomotionData()->SetFacing(target->GetPosition());
			return;
		}

		// A turret has no locomotion, so its own orientation turns it.
		const auto orientation = OrientationFromDirection(target->GetPosition() - mObject.GetPosition());
		if (orientation && AngleBetween(mObject.GetOrientation(), *orientation) > turnRadians) {
			mObject.SetOrientation(*orientation);
		}
	}

	void AI::TickWithoutGambits() {
		auto target = mTarget.lock();
		if (!target) {
			target = FindPlayerInAggroRange();
			if (!target) {
				return;
			}
			mTarget = target;
		}

		const auto& aidefinition = mObject.GetNoun()->GetAIDefinition();
		if (!aidefinition) {
			return;
		}

		// First time we see a target.
		if (!mFirstAggro) {
			Cast(aidefinition->GetFirstAggroAbility(), target, target->GetPosition());
			mFirstAggro = true;
		}

		if (aidefinition->FaceTarget() && mObject.HasLocomotionData()) {
			mObject.GetLocomotionData()->SetFacing(target->GetPosition());
		}
	}

	ObjectPtr AI::FindPlayerInAggroRange() const {
		const auto& data = mObject.GetNoun()->GetNonPlayerClassData();
		if (!data) {
			// If we don't have class data then we cannot have a target.
			return nullptr;
		}

		const auto& objects = mObject.GetObjectManager().GetObjectsInRadius(BoundingSphere(mObject.GetPosition(), data->GetAggroRange()), { NounType::Creature });
		for (const auto& possibleTarget : objects) {
			if (possibleTarget->IsPlayerControlled()) {
				return possibleTarget;
			}
		}
		return nullptr;
	}

	bool AI::Cast(uint32_t abilityId, const ObjectPtr& target, const glm::vec3& position) {
		if (mObject.HasCooldown(abilityId)) {
			return false;
		}

		const auto& ability = mObject.GetGame().GetLua().GetAbility(abilityId);
		if (!ability) {
			return false;
		}
		return Cast(ability, target, position);
	}

	bool AI::Cast(const AbilityPtr& ability, const ObjectPtr& target, const glm::vec3& position) {
		// Before the script runs, as for players (Instance::UseAbility).
		mObject.GetGame().ReportCastStarted(mObject.GetId(), *ability);
		const bool isScripted = ability->Tick(mObject.shared_from_this(), target, position, mObject.GetNPCRank());
		mObject.GetGame().ShowBotsAttack(mObject, target, position, *ability, mObject.GetNPCRank());
		return isScripted;
	}

	// Object
	Object::Object(ObjectManager& manager, uint32_t id, uint32_t noun) : mManager(manager), mId(id), mNounId(noun) {
		mNoun = NounDatabase::Instance().Get(mNounId);

		mBoundingBox.center = glm::vec3(0);
		mBoundingBox.extent = glm::vec3(1);
	}

	void Object::Initialize() {
		if (!mNoun) {
			return;
		}

		mAssetId = mNoun->GetAssetId();
		mLifetimeLeft = mNoun->GetLifetime();
		mTeam = mNoun->GetTeam();
		mMovementType = mNoun->GetMovementType();

		// BoundingBox stuff
		switch (mNoun->GetPresetExtents()) {
			case PresetExtents::None: {
				mBoundingBox = mNoun->GetBoundingBox();
				break;
			}

			// All others
			default: {
				break;
			}
		}

		if (mNoun->HasLocomotion()) {
			CreateLocomotionData();
		}

		// Mob data
		const auto& playerClassData = mNoun->GetPlayerClassData();
		const auto& npcClassData = mNoun->GetNonPlayerClassData();
		const auto& aiDefinition = mNoun->GetAIDefinition();
		if (playerClassData || npcClassData || aiDefinition) {
			CreateAgentBlackboardData();
		}

		if (mNoun->IsCreature() || mNoun->HasCombatant()) {
			CreateCombatantData();
		}

		if (aiDefinition) {
			// Create "ai brain" (thats what they called it)
		}

		if (const auto& projectile = mNoun->GetProjectileData()) {
			const auto& otherCollision = projectile->GetOtherCollisionVolume();
			if (otherCollision) {
				switch (otherCollision->GetShape()) {
					case CollisionShape::Sphere:
						mBoundingBox.extent = glm::vec3(otherCollision->GetSphereRadius());
						break;

					case CollisionShape::Box:
						mBoundingBox.extent = otherCollision->GetBoxExtents() * 0.5f;
						break;
				}
			}
		}

		if (mNoun->IsPlayer()) {
			const auto& data = mNoun->GetPlayerClassData();
			if (!data) {
				return;
			}

			// Otherwise enemies can't use any abilities on you.
			SetTargetable(true);

			const auto& attributes = data->GetAttributes();
			if (attributes) {
				// Primary stats first, since the others grow with them (see StatShares).
				SetAttributeValue(AttributeType::Strength, attributes->GetBaseAttribute(ClassAttribute::Strength));
				SetAttributeValue(AttributeType::Dexterity, attributes->GetBaseAttribute(ClassAttribute::Dexterity));
				SetAttributeValue(AttributeType::Mind, attributes->GetBaseAttribute(ClassAttribute::Mind));

				SetStatShareBase(AttributeType::MaxHealth, attributes->GetBaseAttribute(ClassAttribute::Health));
				SetStatShareBase(AttributeType::MaxMana, attributes->GetBaseAttribute(ClassAttribute::Mana));
				SetStatShareBase(AttributeType::PhysicalDefense, attributes->GetBaseAttribute(ClassAttribute::PhysicalDefense));
				SetStatShareBase(AttributeType::EnergyDefense, attributes->GetBaseAttribute(ClassAttribute::EnergyDefense));
				SetStatShareBase(AttributeType::CriticalRating, attributes->GetBaseAttribute(ClassAttribute::Critical));
				// MagicalDefense is in the class data but has no attribute.

				SetHealth(GetMaxHealth());
				SetMana(GetMaxMana());

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::NonCombatSpeed); value > 0) {
					SetAttributeValue(AttributeType::NonCombatSpeed, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::CombatSpeed); value > 0) {
					SetAttributeValue(AttributeType::CombatSpeed, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::StealthDetection); value > 0) {
					SetAttributeValue(AttributeType::StealthDetection, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::MovementSpeedBuff); value > 0) {
					SetAttributeValue(AttributeType::MovementSpeedBuff, value);
				}

				mAttributes->SetWeaponDamage(data->GetWeaponMinDamage(), data->GetWeaponMaxDamage());
			}
		} else {
			// All nonplayer objects should have an AI object
			mAI = std::make_unique<AI>(*this);

			const auto& data = mNoun->GetNonPlayerClassData();
			if (!data) {
				return;
			}

			SetTargetable(data->IsTargetable());

			const auto& attributes = data->GetAttributes();
			if (attributes) {
				auto health = attributes->GetBaseAttribute(ClassAttribute::Health);
				if (health > 0) {
					health *= GetGame().GetHealthMultiplier();
					health *= PartyStrength::Health(GetGame().GetPlayers().size(), data->GetPlayerCountHealthScale(), GameRules::Get().partyStrength);
					if (mNoun->IsCreature()) {
						// Taken back if it turns out to be a hero's pet (SetOwnerObject)
						mUsualHealth = health;
						health *= GameRules::Get().enemyHealth;
					}

					// Zero leaves mobs as they are. Otherwise they survive being tested on in the real game.
					if (const auto testHealth = Config::GetU32(ConfigKey::CONFIG_TEST_MOB_HEALTH); testHealth > 0 && mNoun->IsCreature()) {
						health = static_cast<decltype(health)>(testHealth);
					}

					SetAttributeValue(AttributeType::MaxHealth, health);
					SetHealth(GetMaxHealth());
				}

				auto mana = attributes->GetBaseAttribute(ClassAttribute::Mana);
				if (mana > 0) {
					SetAttributeValue(AttributeType::MaxMana, mana);
					SetMana(GetMaxMana());
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::Strength); value > 0) {
					SetAttributeValue(AttributeType::Strength, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::Dexterity); value > 0) {
					SetAttributeValue(AttributeType::Dexterity, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::Mind); value > 0) {
					SetAttributeValue(AttributeType::Mind, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::PhysicalDefense); value > 0) {
					SetAttributeValue(AttributeType::PhysicalDefense, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::MagicalDefense); value > 0) {
					// Unused
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::EnergyDefense); value > 0) {
					SetAttributeValue(AttributeType::EnergyDefense, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::Critical); value > 0) {
					SetAttributeValue(AttributeType::CriticalRating, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::NonCombatSpeed); value > 0) {
					SetAttributeValue(AttributeType::NonCombatSpeed, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::CombatSpeed); value > 0) {
					SetAttributeValue(AttributeType::CombatSpeed, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::StealthDetection); value > 0) {
					SetAttributeValue(AttributeType::StealthDetection, value);
				}

				if (auto value = attributes->GetBaseAttribute(ClassAttribute::MovementSpeedBuff); value > 0) {
					SetAttributeValue(AttributeType::MovementSpeedBuff, value);
				}
			}
		}
	}

	bool Object::IsCreature() const {
		return mNoun ? mNoun->IsCreature() : false;
	}

	void Object::OnActivate() {
		if (mPassiveAbility) {
			mPassiveAbility->Activate(shared_from_this());
		}
	}

	void Object::OnDeactivate() {
		if (mPassiveAbility) {
			mPassiveAbility->Deactivate(shared_from_this());
		}
	}

	void Object::OnTick(float deltaTime) {
		if (mLifetimeLeft > 0) {
			mLifetimeLeft -= deltaTime;
			if (mLifetimeLeft <= 0) {
				MarkForDeletion();
				return;
			}
		}

		if (mLocomotionData) {
			mLocomotionData->Update(deltaTime);
		}

		if (mTickOverride != sol::nil) {
			mTickOverride.call<void>(mPassiveAbility, shared_from_this());
		} else if (mPassiveAbility) {
			mPassiveAbility->Tick(shared_from_this(), nullptr, glm::zero<glm::vec3>(), 1);
		}

		if (mAI) {
			mAI->OnTick();
		}
	}

	void Object::SetTickOverride(sol::protected_function func) {
		mTickOverride = func;
		mPassiveAbility = nullptr;
	}

	void Object::SetPassiveAbility(const AbilityPtr& ability) {
		mPassiveAbility = ability;
		if (mPassiveAbility) {
			mTickOverride = sol::nil;
		}
	}

	ObjectManager& Object::GetObjectManager() {
		return mManager;
	}

	const ObjectManager& Object::GetObjectManager() const {
		return mManager;
	}

	Instance& Object::GetGame() {
		return mManager.GetGame();
	}

	const Instance& Object::GetGame() const {
		return mManager.GetGame();
	}

	LuaThread* Object::GetLuaThread() const {
		return mLuaThread;
	}

	void Object::SetLuaThread(LuaThread* thread) {
		mLuaThread = thread;
	}

	bool Object::HasCombatantData() const {
		return static_cast<bool>(mCombatantData);
	}

	const std::unique_ptr<CombatantData>& Object::CreateCombatantData() {
		if (!mCombatantData) {
			mCombatantData = std::make_unique<CombatantData>();
			SetFlags(GetFlags() | Flags::UpdateCombatant);
		}
		return GetCombatantData();
	}

	const std::unique_ptr<CombatantData>& Object::GetCombatantData() const {
		return mCombatantData;
	}

	bool Object::HasInteractableData() const {
		return static_cast<bool>(mInteractableData);
	}

	const std::unique_ptr<InteractableData>& Object::CreateInteractableData() {
		if (!mInteractableData) {
			mInteractableData = std::make_unique<InteractableData>(shared_from_this());
			SetFlags(GetFlags() | Flags::UpdateInteractableData);
		}
		return GetInteractableData();
	}

	const std::unique_ptr<InteractableData>& Object::GetInteractableData() const {
		return mInteractableData;
	}

	bool Object::HasAttributeData() const {
		return static_cast<bool>(mAttributes);
	}

	const std::unique_ptr<Attributes>& Object::GetAttributeData() const {
		return mAttributes;
	}

	const AttributesPtr& Object::GetAttributeSnapshot() const {
		return mAttributeSnapshot;
	}

	void Object::SetAttributeSnapshot(const AttributesPtr& snapshot) {
		mAttributeSnapshot = snapshot;
	}

	bool Object::HasLootData() const {
		return static_cast<bool>(mLootData);
	}

	const std::unique_ptr<LootData>& Object::CreateLootData() {
		if (!mLootData) {
			mLootData = std::make_unique<LootData>(shared_from_this());
			SetFlags(GetFlags() | Flags::UpdateLootData);
		}
		return GetLootData();
	}

	const std::unique_ptr<LootData>& Object::GetLootData() const {
		return mLootData;
	}

	bool Object::HasLocomotionData() const {
		return static_cast<bool>(mLocomotionData);
	}

	const std::unique_ptr<Locomotion>& Object::CreateLocomotionData() {
		if (!mLocomotionData) {
			mLocomotionData = std::make_unique<Locomotion>(shared_from_this());
			SetFlags(GetFlags() | Flags::UpdateLocomotion);
		}
		return GetLocomotionData();
	}

	const std::unique_ptr<Locomotion>& Object::GetLocomotionData() const {
		return mLocomotionData;
	}

	bool Object::HasAgentBlackboardData() const {
		return static_cast<bool>(mAgentBlackboardData);
	}

	const std::unique_ptr<AgentBlackboard>& Object::CreateAgentBlackboardData() {
		if (!mAgentBlackboardData) {
			mAgentBlackboardData = std::make_unique<AgentBlackboard>(shared_from_this());
			SetFlags(GetFlags() | Flags::UpdateAgentBlackboardData);
		}
		return GetAgentBlackboardData();
	}

	const std::unique_ptr<AgentBlackboard>& Object::GetAgentBlackboardData() const {
		return mAgentBlackboardData;
	}

	AI* Object::GetAI() {
		return mAI.get();
	}

	const AI* Object::GetAI() const {
		return mAI.get();
	}

	void Object::OnRemoved() {
		if (mAI) {
			mAI->OnRemoved();
		}
	}

	uint64_t Object::GetAssetId() const {
		return mAssetId;
	}

	void Object::SetAssetId(uint64_t assetId) {
		mAssetId = assetId;
	}

	const NounPtr& Object::GetNoun() const {
		return mNoun;
	}

	uint32_t Object::GetId() const {
		return mId;
	}

	uint32_t Object::GetNounId() const {
		return mNounId;
	}

	NounType Object::GetType() const {
		return mNoun ? mNoun->GetType() : NounType::None;
	}

	NpcType Object::GetNpcType() const {
		if (mNoun) {
			const auto& npcData = mNoun->GetNonPlayerClassData();
			if (npcData) {
				return npcData->GetType();
			}
		}
		return NpcType::Invalid;
	}

	const glm::vec3& Object::GetPosition() const {
		return mBoundingBox.center;
	}

	void Object::SetPosition(const glm::vec3& position) {
		SetPositionSimulated(position);
		mDataBits.set(ObjectDataBits::Position);
	}

	void Object::SetPositionSimulated(const glm::vec3& position) {
		bool dirty = position != mBoundingBox.center;
		mBoundingBox.center = position;
		if (dirty) {
			SetDirty(true);
		}
	}

	const glm::quat& Object::GetOrientation() const {
		return mOrientation;
	}

	void Object::SetOrientation(const glm::quat& orientation) {
		mOrientation = orientation;
		mDataBits.set(ObjectDataBits::Orientation);
	}

	const glm::vec3& Object::GetLinearVelocity() const {
		return mLinearVelocity;
	}

	void Object::SetLinearVelocity(const glm::vec3& velocity) {
		mLinearVelocity = velocity;
		mDataBits.set(ObjectDataBits::LinearVelocity);
	}

	glm::vec3 Object::GetVelocity() const {
		const auto walk = mLocomotionData ? mLocomotionData->GetWalkVelocity() : glm::vec3(0);
		return walk == glm::vec3(0) ? mLinearVelocity : walk;
	}

	const glm::vec3& Object::GetAngularVelocity() const {
		return mAngularVelocity;
	}

	void Object::SetAngularVelocity(const glm::vec3& velocity) {
		mAngularVelocity = velocity;
		mDataBits.set(ObjectDataBits::AngularVelocity);
	}

	const BoundingBox& Object::GetBoundingBox() const {
		return mBoundingBox;
	}

	BoundingSphere Object::GetBoundingSphere() const {
		float radius = glm::length(mBoundingBox.extent);
		if (mNoun && !mNoun->GetProjectileData()) {
			const auto& [size, scale] = Noun::GetExtents(mNoun->GetPresetExtents());
			if (scale == 0) {
				const auto& box = mNoun->GetBoundingBox();
				radius = BodySphere::RadiusOfBox(box.GetMin(), box.GetMax()) * GetScale();
			} else {
				radius = BodySphere::RadiusOfSize(size) * GetScale();
			}
		}
		return BoundingSphere(GetPosition(), radius);
	}

	const glm::vec3& Object::GetExtent() const {
		return mBoundingBox.extent;
	}

	void Object::SetExtent(const glm::vec3& extent) {
		bool dirty = extent != mBoundingBox.extent;
		mBoundingBox.extent = glm::abs(extent);
		if (dirty) {
			SetDirty(true);
		}
	}

	uint32_t Object::GetCreatureType() const {
		if (!mNoun) {
			return 0;
		}
		if (const auto& playerClass = mNoun->GetPlayerClassData()) {
			return playerClass->GetCreatureType();
		}
		if (const auto& nonPlayerClass = mNoun->GetNonPlayerClassData()) {
			return nonPlayerClass->GetCreatureType();
		}
		return 0;
	}

	float Object::GetFootprintRadius() const {
		return GetPlainFootprint() * GetScale();
	}

	float Object::GetWalkingRadius() const {
		return GetPlainFootprint() * mMarkerScale;
	}

	float Object::GetPlainFootprint() const {
		float result = 0;
		if (mNoun) {
			const auto& [extent, scale] = Noun::GetExtents(mNoun->GetPresetExtents());
			if (scale == 0) {
				const auto& bBox = mNoun->GetBoundingBox();

				auto min = bBox.GetMin();
				auto max = bBox.GetMax();

				// The longer half each way, as a box need not lie in the middle (0x9d70e0).
				const auto half = glm::max(glm::abs(min), glm::abs(max));
				result = glm::length(glm::vec2(half));
			} else {
				result = glm::sqrt(glm::dot(extent.x, extent.x) * 2) * 0.5f;
			}
		}
		return result;
	}

	float Object::GetBodyRadius() const {
		float result = 0;
		if (mNoun) {
			const auto& [extent, scale] = Noun::GetExtents(mNoun->GetPresetExtents());
			if (scale == 0) {
				const auto size = mNoun->GetBoundingBox().GetSize();
				result = std::min(size.x, size.y) * 0.5f;
			} else {
				result = extent.x * 0.5f;
			}
		}

		return result * GetScale();
	}

	glm::vec3 Object::GetCenterPoint() const {
		glm::vec3 center(0, 0, 1);
		if (mNoun) {
			const auto& [extent, scale] = Noun::GetExtents(mNoun->GetPresetExtents());
			if (scale == 0) {
				center.z = mNoun->GetBoundingBox().GetMax().z;
			} else {
				center.z = extent.z;
			}
		}

		center = GetPosition() + GetScale() * center * 0.5f;
		return std::move(center);
	}

	float Object::GetCurrentSpeed() const {
		auto speed = mLinearVelocity;
		if (mMovementType != MovementType::Default && HasAttributeData()) {
			speed *= GetAttributeValue(AttributeType::MovementSpeedBuff) + 1.0f;
		}
		return glm::length(speed);
	}

	float Object::GetModifiedMovementSpeed() const {
		if (!HasAttributeData()) {
			return 0;
		}

		AttributeType attribute = AttributeType::NonCombatSpeed;
		if (IsInCombat()) { // || GetGame().GetType() == GameType::Arena
			attribute = AttributeType::CombatSpeed;
		}

		// As the client walks it: the buff is a fraction on top (read in game: 8.2 plain, 24.8 with
		// Wild Charge's buff). Multiplied by the bare buff, an object with none read 0.
		return GetAttributeValue(attribute) * (1.f + GetAttributeValue(AttributeType::MovementSpeedBuff));
	}

	float Object::GetWalkingSpeed() const {
		// A pet's speed reads 0 (its MovementSpeedBuff is 0) though the client walks it at its speed
		// attribute; timed at 0 it counted as there at once and bit from afar while still running.
		const float speed = GetModifiedMovementSpeed();
		if (speed > 0 || !HasAttributeData()) {
			return speed;
		}
		return GetAttributeValue(IsInCombat() ? AttributeType::CombatSpeed : AttributeType::NonCombatSpeed);
	}

	// Physics
	std::vector<ObjectPtr> Object::GetCollidingObjectsWith(const CollisionVolume& collisionVolume, const std::vector<NounType>& types) const {
		static thread_local BoundingSphere localSphere {};
		static thread_local BoundingBox localBox {};

		std::vector<ObjectPtr> result;
		switch (collisionVolume.GetShape()) {
			case CollisionShape::Sphere: {
				localSphere.center = mBoundingBox.center;
				localSphere.radius = collisionVolume.GetSphereRadius();
				result = mManager.GetObjectsInRadius(localSphere, types);

				// Line of sight for sphere
				break;
			}

			case CollisionShape::Box: {
				localBox.center = mBoundingBox.center;
				localBox.extent = collisionVolume.GetBoxExtents();
				result = mManager.GetObjectsInRegion(localBox, types);

				// Line of sight for box
				break;
			}
		}

		return result;
	}

	// The noun decides, because a lob only gets its movement type once it is thrown.
	bool Object::IsProjectile() const {
		return mNoun && mNoun->GetProjectileData();
	}

	glm::vec3 Object::GetRestingPosition() const {
		return mMovementType == MovementType::Lobbed && mLocomotionData ? mLocomotionData->GetLobLanding().value_or(GetPosition()) : GetPosition();
	}

	bool Object::FliesByItself() const {
		return IsProjectile() || mMovementType == MovementType::Lobbed;
	}

	bool Object::IsColliding() const {
		if (!mNoun) {
			return false;
		}

		const auto& projectile = mNoun->GetProjectileData();
		if (!projectile) {
			return false;
		}

		const auto& otherCollision = projectile->GetOtherCollisionVolume();
		if (!otherCollision) {
			return false;
		}

		return !GetCollidingObjectsWith(*otherCollision, {}).empty();
	}

	// Effects
	std::optional<uint8_t> Object::AddEffect(uint32_t effect) {
		if (!mEffects) {
			mEffects = std::make_unique<EffectList>();
		}
		return mEffects->Add(effect);
	}

	std::optional<uint8_t> Object::RemoveEffect(uint32_t effect) {
		return mEffects ? mEffects->Remove(effect) : std::nullopt;
	}

	bool Object::RemoveEffectAt(uint8_t place) {
		return mEffects && mEffects->RemoveAt(place);
	}

	// Cooldown
	bool Object::HasCooldown(uint32_t abilityId) const {
		return mCooldowns.IsCooling(abilityId, GetGame().GetTime());
	}

	uint32_t Object::GetCooldownLeft(uint32_t abilityId) const {
		return mCooldowns.Left(abilityId, GetGame().GetTime());
	}

	void Object::HoldFor(uint32_t milliseconds) {
		mHeldUntil = GetGame().GetTime() + milliseconds;
	}

	uint32_t Object::GetHoldLeft() const {
		const auto now = GetGame().GetTime();
		return mHeldUntil > now ? static_cast<uint32_t>(mHeldUntil - now) : 0;
	}

	float Object::GetAbilityAttributeValue(const Ability& ability) const {
		// An ability without its own scaling attribute scales with the caster's primary one.
		auto scalingAttribute = utils::enum_wrapper { ability.GetScalingAttribute() };
		if (scalingAttribute.value() == decltype(scalingAttribute)().bnot().value()) {
			scalingAttribute = static_cast<AttributeType>(GetPrimaryAttribute());
		}
		return GetAttributeValue(scalingAttribute);
	}

	// Properties
	float Object::GetAttributeValue(uint8_t idx) const {
		if (mAttributes) {
			return mAttributes->GetValue(idx);
		}
		return 0.f;
	}

	float Object::GetAttributeValue(AttributeType type) const {
		return GetAttributeValue(static_cast<uint8_t>(type));
	}

	void Object::SetAttributeValue(uint8_t idx, float value) {
		if (!mAttributes) {
			mAttributes = std::make_unique<Attributes>();
			mAttributes->SetOwnerObject(shared_from_this());
		}
		// The value by itself is kept apart from its limit: a hero whose gear gives more than allowed still has
		// some left when a curse takes from it.
		mAttributeStack.SetBase(idx, value);
		const bool isOrdinaryEnemy = !IsPlayerControlled() && !IsHeroSummon(*this);
		value = AttributeLimits::Final(static_cast<AttributeType>(idx), mAttributeStack.Resolve(idx), isOrdinaryEnemy);

		const auto before = mAttributes->GetValue(idx);
		mAttributes->SetValue(idx, value);
		SetFlags(GetFlags() | Flags::UpdateAttributes);
		FollowMaximum(static_cast<AttributeType>(idx), before);
		if (idx == static_cast<uint8_t>(AttributeType::BodyScale)) {
			// The client only shows the size it is sent; the original set it here too (0x9e3300).
			SetScale(mMarkerScale + GetAttributeValue(idx));
		}

		if (!mStatShareBases.empty()) {
			RefreshStatShares(static_cast<AttributeType>(idx));
		}
	}

	void Object::FollowMaximum(AttributeType changed, float before) {
		// A hero stays as healthy as it was, by its share of the maximum (0x9e33a0, 0x9c2d80).
		if (IsPlayerControlled() && before > 0) {
			if (changed == AttributeType::MaxHealth) {
				SetHealth(GetHealth() / before * GetMaxHealth());
			} else if (changed == AttributeType::MaxMana) {
				SetMana(GetMana() / before * GetMaxMana());
			}
			return;
		}
		if (changed == AttributeType::MaxHealth && GetHealth() > GetMaxHealth()) {
			SetHealth(GetMaxHealth());
		} else if (changed == AttributeType::MaxMana && GetMana() > GetMaxMana()) {
			SetMana(GetMaxMana());
		}
	}

	void Object::SetAttributeValue(AttributeType type, float value) {
		SetAttributeValue(static_cast<uint8_t>(type), value);
	}

	namespace {
		const StatShares& GameStatShares() {
			static const StatShares shares(MagicNumbers::Game());
			return shares;
		}
	}

	void Object::SetStatShareBase(AttributeType derived, float classBase) {
		const auto share = GameStatShares().For(derived);
		if (!share) {
			SetAttributeValue(derived, classBase);
			return;
		}
		mStatShareBases[derived] = classBase;
		SetAttributeValue(derived, StatShares::Value(*share, classBase, GetAttributeValue(share->primary)));
	}

	void Object::PutOn(const HeroGear& gear, float limitScale, float extraHealth) {
		const auto& hero = mNoun ? mNoun->GetPlayerClassData() : nullptr;
		const auto& attributes = hero ? hero->GetAttributes() : nullptr;
		if (!attributes) {
			return;
		}

		// A class without a limit has 0 there (0x9e2800).
		const auto within = [&](float value, ClassAttribute::Key key) {
			const float limit = attributes->GetMaxAttribute(key) * limitScale;
			return limit > 0 ? std::min(value, limit) : value;
		};

		using Stat = std::pair<AttributeType, ClassAttribute::Key>;
		constexpr std::array primaries {
			Stat(AttributeType::Strength, ClassAttribute::Strength), Stat(AttributeType::Dexterity, ClassAttribute::Dexterity),
			Stat(AttributeType::Mind, ClassAttribute::Mind)
		};
		constexpr std::array derived {
			Stat(AttributeType::MaxHealth, ClassAttribute::Health), Stat(AttributeType::MaxMana, ClassAttribute::Mana),
			Stat(AttributeType::PhysicalDefense, ClassAttribute::PhysicalDefense), Stat(AttributeType::EnergyDefense, ClassAttribute::EnergyDefense),
			Stat(AttributeType::CriticalRating, ClassAttribute::Critical)
		};

		for (const auto& [type, key] : primaries) {
			SetAttributeValue(type, within(attributes->GetBaseAttribute(key) + gear.GetValue(type), key));
		}
		for (const auto& [type, key] : derived) {
			const float base = attributes->GetBaseAttribute(key) + gear.GetValue(type);
			SetStatShareBase(type, base);
			const float total = GetAttributeValue(type);
			const float extra = type == AttributeType::MaxHealth ? extraHealth : 0.f;
			SetStatShareBase(type, base + within(total, key) - total + extra);
		}

		const auto isStat = [](size_t attribute, const auto& stats) {
			return std::ranges::any_of(stats, [&](const Stat& stat) { return static_cast<size_t>(stat.first) == attribute; });
		};
		for (size_t i = 0; i < gear.GetValues().size(); ++i) {
			if (const float value = gear.GetValues()[i]; value != 0 && !isStat(i, primaries) && !isStat(i, derived)) {
				const auto type = static_cast<AttributeType>(i);
				SetAttributeValue(type, AttributeLimits::Worn(type, GetUnbuffedAttributeValue(type) + value));
			}
		}

		const auto [least, most] = gear.GetWeaponDamage(hero->GetWeaponMinDamage(), hero->GetWeaponMaxDamage());
		mAttributes->SetWeaponDamage(least, most);

		SetHealth(GetMaxHealth());
		SetMana(GetMaxMana());
	}

	void Object::RefreshStatShares(AttributeType primary) {
		for (const auto& share : GameStatShares().All()) {
			if (share.primary != primary) {
				continue;
			}
			if (const auto it = mStatShareBases.find(share.derived); it != mStatShareBases.end()) {
				SetAttributeValue(share.derived, StatShares::Value(share, it->second, GetAttributeValue(primary)));
			}
		}
	}

	uint32_t Object::AddAttributeChange(uint8_t idx, float value, AttributeOp op) {
		const auto handle = mAttributeStack.Add(idx, value, op);
		SetAttributeValue(idx, mAttributeStack.GetBase(idx));
		return handle;
	}

	float Object::GetUnbuffedAttributeValue(AttributeType type) const {
		// A stat worked out from a primary stat (a hero's health from Strength) comes from the
		// unbuffed primary, or a Strength buff at summon time would stay in the pet's health.
		if (const auto it = mStatShareBases.find(type); it != mStatShareBases.end()) {
			if (const auto share = GameStatShares().For(type)) {
				return StatShares::Value(*share, it->second, GetUnbuffedAttributeValue(share->primary));
			}
		}

		return mAttributeStack.GetBase(static_cast<uint8_t>(type));
	}

	void Object::MirrorBaseAttributes(const ObjectPtr& source) {
		// The client mirrors onto summons only, never onto a hero (0x9e2e70).
		const auto& data = mNoun ? mNoun->GetNonPlayerClassData() : nullptr;
		const auto& shares = data ? data->GetAttributes() : nullptr;
		if (!source || !shares) {
			return;
		}

		const float health = GetHealth();
		const float oldMaxHealth = GetMaxHealth();
		const float petHealth = source->GetAttributeValue(AttributeType::PetHealth);
		for (const auto& stat : AttributeMirror::stats) {
			const float value = AttributeMirror::Value(stat, shares->GetBaseAttribute(stat.share), source->GetUnbuffedAttributeValue(stat.type), petHealth);
			SetAttributeValue(stat.type, value);
		}
		SetHealth(AttributeMirror::Health(health, oldMaxHealth, GetMaxHealth()));
	}

	void Object::RemoveAttributeChange(uint32_t handle) {
		if (const auto idx = mAttributeStack.Remove(handle)) {
			SetAttributeValue(*idx, mAttributeStack.GetBase(*idx));
		}
	}

	PrimaryAttribute Object::GetPrimaryAttribute() const {
		if (mNoun) {
			const auto& playerClassData = mNoun->GetPlayerClassData();
			if (playerClassData) {
				return playerClassData->GetPrimaryAttribute();
			}
		}
		return PrimaryAttribute::Invalid;
	}

	float Object::GetPrimaryAttributeValue() const {
		switch (GetPrimaryAttribute()) {
			case PrimaryAttribute::Strength: return GetAttributeValue(AttributeType::Strength);
			case PrimaryAttribute::Dexterity: return GetAttributeValue(AttributeType::Dexterity);
			case PrimaryAttribute::Mind: return GetAttributeValue(AttributeType::Mind);
		}
		return 0.f;
	}

	std::optional<AttributeType> Object::GetScalingAttribute() const {
		std::shared_ptr<const Object> owner;
		auto kind = GetPrimaryAttribute();
		if (kind == PrimaryAttribute::Invalid && IsHeroSummon(*this)) {
			for (owner = GetOwnerObject(); owner && kind == PrimaryAttribute::Invalid; owner = owner->GetOwnerObject()) {
				kind = owner->GetPrimaryAttribute();
			}
		}
		switch (kind) {
			case PrimaryAttribute::Strength: return AttributeType::Strength;
			case PrimaryAttribute::Dexterity: return AttributeType::Dexterity;
			case PrimaryAttribute::Mind: return AttributeType::Mind;
			default: return std::nullopt;
		}
	}

	bool Object::StrikesAsHero() const {
		return GetPlayerIndex() != 0xFF || IsHeroSummon(*this);
	}

	float Object::GetHealth() const {
		if (HasCombatantData()) {
			return mCombatantData->mHitPoints;
		}
		return 0.f;
	}

	float Object::GetMaxHealth() const {
		if (mAttributes) {
			return mAttributes->GetValue(AttributeType::MaxHealth);
		}
		return 100.f;
	}

	void Object::SetHealth(float newHealth) {
		if (HasCombatantData()) {
			mCombatantData->mHitPoints = std::max<float>(0, std::min<float>(newHealth, GetMaxHealth()));
			SetFlags(GetFlags() | Flags::UpdateCombatant);
		}
	}

	bool Object::IsDead() const {
		return HasCombatantData() && GetHealth() <= 0;
	}

	void Object::Kill() {
		if (!HasCombatantData() || GetHealth() <= 0) {
			return;
		}

		mCombatantData->mLastHit = {};
		SetHealth(0);
		GetGame().OnObjectDeath(shared_from_this());
	}

	float Object::GetMana() const {
		if (HasCombatantData()) {
			return mCombatantData->mManaPoints;
		}
		return 0.f;
	}

	float Object::GetMaxMana() const {
		if (mAttributes) {
			return mAttributes->GetValue(AttributeType::MaxMana);
		}
		return 100.f;
	}

	void Object::SetMana(float newMana) {
		if (HasCombatantData()) {
			mCombatantData->mManaPoints = std::max<float>(0, std::min<float>(newMana, GetMaxMana()));
			SetFlags(GetFlags() | Flags::UpdateCombatant);
		}
	}

	ObjectPtr Object::GetOwnerObject() const {
		return mOwnerObject.lock();
	}

	uint32_t Object::GetAggroDelegate() const {
		return mAggroDelegate;
	}

	void Object::SetAggroDelegate(uint32_t id) {
		mAggroDelegate = id;
	}

	void Object::SetOwnerObject(const ObjectPtr& object) {
		mOwnerObject = object;
		mDataBits.set(ObjectDataBits::OwnerId);

		// Made as every other creature, and only now it is known that it is on the heroes' side: what the host gives enemies is not for it.
		const float enemyHealth = GameRules::Get().enemyHealth;
		if (mUsualHealth > 0.f && enemyHealth != 1.f && IsHeroSummon(*this) && std::abs(GetAttributeValue(AttributeType::MaxHealth) - mUsualHealth * enemyHealth) < 1.f) {
			SetAttributeValue(AttributeType::MaxHealth, std::exchange(mUsualHealth, 0.f));
			SetHealth(GetMaxHealth());
		}
	}

	uint32_t Object::GetSpawnModifier() const {
		return mSpawnModifier;
	}

	void Object::SetSpawnModifier(uint32_t modifierId) {
		mSpawnModifier = modifierId;
	}

	uint64_t Object::GetAnimationScriptStart() const {
		return mAnimationScriptStart;
	}

	void Object::SetAnimationScriptStart(uint64_t startedMs) {
		mAnimationScriptStart = startedMs;
	}

	uint32_t Object::GetInputSyncStamp() const {
		return mInputSyncStamp;
	}

	void Object::SetInputSyncStamp(uint32_t inputSyncStamp) {
		mInputSyncStamp = inputSyncStamp;
		mDataBits.set(ObjectDataBits::InputSyncStamp);
	}

	uint32_t Object::GetInteractableState() const {
		return mInteractableState;
	}

	void Object::SetInteractableState(uint32_t interactableState) {
		mInteractableState = interactableState;
		mDataBits.set(ObjectDataBits::InteractableState);
	}

	uint32_t Object::GetMarkerId() const {
		return mMarkerId;
	}

	void Object::SetMarkerId(uint32_t markerId) {
		mMarkerId = markerId;
		mDataBits.set(ObjectDataBits::MarkerId);
	}

	void Object::SetOverrideMoveAnimation(uint32_t state) {
		mOverrideMoveIdleAnimationState = state;
		mDataBits.set(ObjectDataBits::OverrideMoveIdleAnimationState);
	}

	float Object::GetScale() const {
		return mScale;
	}

	float Object::GetMarkerScale() const {
		return mMarkerScale;
	}

	void Object::SetMarkerScale(float scale) {
		mMarkerScale = scale;
		SetScale(mMarkerScale + GetAttributeValue(AttributeType::BodyScale));
	}

	void Object::SetScale(float scale) {
		mScale = scale;
		mDataBits.set(ObjectDataBits::Scale);
	}

	void Object::HoldGrowth(bool isHeld) {
		mIsGrowthHeld = isHeld;
		if (!isHeld && mScale != mMarkerScale) {
			mDataBits.set(ObjectDataBits::Scale);
		}
	}

	uint8_t Object::GetTeam() const {
		return mTeam;
	}

	void Object::SetTeam(uint8_t team) {
		mTeam = team;
		mDataBits.set(ObjectDataBits::Team);
	}

	MovementType Object::GetMovementType() const {
		return mMovementType;
	}

	void Object::SetMovementType(MovementType movementType) {
		mMovementType = movementType;
		mDataBits.set(ObjectDataBits::MovementType);
	}

	PlayerPtr Object::GetPlayer() const {
		return mManager.GetGame().GetPlayerByIndex(mPlayerIndex);
	}

	uint8_t Object::GetPlayerIndex() const {
		return mPlayerIndex;
	}

	void Object::SetPlayerIndex(uint8_t playerIndex) {
		mPlayerIndex = playerIndex;
		mbPlayerControlled = mPlayerIndex < 0xFF;
		mDataBits.set(ObjectDataBits::PlayerIndex);
		mDataBits.set(ObjectDataBits::PlayerControlled);
	}

	bool Object::IsPlayerControlled() const {
		return mbPlayerControlled;
	}

	bool Object::IsImmobilized() const {
		return GetAttributeValue(AttributeType::Immobilized) > 0;
	}

	bool Object::HasCollision() const {
		return mbHasCollision;
	}

	void Object::SetHasCollision(bool collision) {
		mbHasCollision = collision;
		mDataBits.set(ObjectDataBits::HasCollision);
		GetGame().UpdateObstacle(*this);
	}

	void Object::SetNavCollision(bool collides) {
		if (!HasLocomotionData()) {
			return;
		}
		mDisableRepulsion = !collides;
		mDataBits.set(ObjectDataBits::DisableRepulsion);
	}

	bool Object::IsVisible() const {
		return mVisible;
	}

	void Object::SetVisible(bool visible) {
		mVisible = visible;
		mDataBits.set(ObjectDataBits::Visible);
	}

	void Object::SetInSquadReserve(bool reserve) {
		mInSquadReserve = reserve;
		SetVisible(!reserve);
		// Hidden is not enough: the client keeps the body of whatever has collision (0x9bc9d0), and
		// enemies stood still behind a hero nobody could see.
		SetHasCollision(!reserve);
	}

	void Object::Undeploy() {
		SetInSquadReserve(true);
		if (const auto player = GetPlayer()) {
			player->Undeploy();
		}
	}

	bool Object::IsDirty() const {
		return mFlags & Flags::Dirty;
	}

	void Object::SetDirty(bool dirty) {
		if (dirty) {
			SetFlags(GetFlags() | Flags::Dirty);
		} else {
			SetFlags(GetFlags() & ~Flags::Dirty);
		}
	}

	bool Object::IsMarkedForDeletion() const {
		return mFlags & Flags::MarkedForDeletion;
	}

	void Object::MarkForDeletion() {
		mManager.MarkForDeletion(shared_from_this());
		SetFlags(GetFlags() | Flags::MarkedForDeletion);
	}

	// Combatant functions
	bool Object::IsOverdriveActive() const {
		if (IsPlayerControlled()) {
			const auto& player = GetPlayer();
			return player && player->GetOverdrive().IsActive();
		}
		return false;
	}

	float Object::BonusFromBehind(const AttributesPtr& attacker, const glm::vec3& direction) const {
		if (!attacker) {
			return 0.f;
		}
		const float behind = attacker->GetValue(AttributeType::BehindDirectDamageIncrease);
		const float behindOrSide = attacker->GetValue(AttributeType::BehindOrSideDirectDamageIncrease);
		if (behind <= 0 && behindOrSide <= 0) {
			return 0.f;
		}
		const auto side = SideHit(GetOrientation() * glm::vec3(0, 1, 0), direction);
		return (side == HitSide::Back ? behind : 0.f) + (side != HitSide::Front ? behindOrSide : 0.f);
	}

	bool Object::IsHeroHitByItsType(const AttributesPtr& attackerAttributes) const {
		const auto attacker = attackerAttributes ? attackerAttributes->GetOwnerObject() : nullptr;
		return attacker && IsPlayerControlled() && !attacker->IsPlayerControlled() && attacker->GetTeam() != GetTeam() &&
			VictimDamage::IsSameType(attacker->GetCreatureType(), GetCreatureType());
	}

	DamageResult Object::TakeDamage(
		const AttributesPtr& attackerAttributes,
		const std::tuple<float, float>& damageRange,
		DamageType damageType, DamageSource damageSource, float damageCoefficient,
		Descriptors descriptors, float damageMultiplier, const glm::vec3& direction
	) {
		DamageResult result;
		const auto descriptorFlags = utils::enum_wrapper { descriptors };
		const auto& numbers = MagicNumbers::Game();

		// Whether it lands at all
		HitDefense defense;
		defense.physicalDefense = GetAttributeValue(AttributeType::PhysicalDefense);
		defense.energyDefense = GetAttributeValue(AttributeType::EnergyDefense);
		defense.isIncorporeal = GetAttributeValue(AttributeType::Incorporeal) > 0;
		auto& modifiers = GetGame().GetModifiers();
		const auto towardsAttacker = -direction;
		const auto* arena = GetGame().GetArena();
		defense.immune = (arena && !arena->IsFighting()) || GetAttributeValue(AttributeType::Immune) > 0 || modifiers.IsImmuneToDamage(
			GetId(), static_cast<uint32_t>(damageType), static_cast<uint32_t>(descriptors), towardsAttacker
		);
		result.outcome = HitRoll::Roll(
			damageSource == DamageSource::Physical, descriptorFlags.test(Descriptors::IsDoT), defense,
			GetRatingPerPercent(), numbers.dodgePercentCap, numbers.resistPercentCap, utils::random::get<float>(0.f, 1.f)
		);
		if (result.outcome != HitOutcome::Hit) {
			return result;
		}

		// How hard. The range already has the attacker's side (ScaleForAttacker).
		float damage = utils::random::get<float>(std::get<0>(damageRange), std::get<1>(damageRange));
		damage *= std::max(0.f, damageMultiplier);

		result.critical = CheckCritical(attackerAttributes);
		if (result.critical) {
			damage *= HitRoll::CriticalMultiplier(numbers.criticalDamageBonus, attackerAttributes->GetValue(AttributeType::CriticalDamageIncrease));
		}

		if (!descriptorFlags.test(Descriptors::IsDoT)) {
			damage *= 1.f + BonusFromBehind(attackerAttributes, direction);
		}

		const bool isPhysical = damageSource == DamageSource::Physical;
		VictimTraits traits;
		traits.increase = GetAttributeValue(isPhysical ? AttributeType::PhysicalDamageIncrease : AttributeType::EnergyDamageIncrease);
		traits.flat = GetAttributeValue(isPhysical ? AttributeType::PhysicalDamageIncreaseFlat : AttributeType::EnergyDamageIncreaseFlat);
		if (const auto resistance = VictimDamage::ResistanceTo(damageType); resistance) {
			traits.typeResistance = GetAttributeValue(*resistance);
		}
		traits.isOfEnemysType = IsHeroHitByItsType(attackerAttributes);
		damage = VictimDamage::Apply(damage, traits);

		// Reductions are fractions (a full physical shield sets 1). Approximate: each one
		// takes its share of what is left.
		auto reduce = [&damage, this](AttributeType attribute) {
			damage *= 1.f - std::clamp(GetAttributeValue(attribute), 0.f, 1.f);
		};
		reduce(AttributeType::DamageReduction);
		reduce(damageSource == DamageSource::Physical ? AttributeType::PhysicalDamageReduction : AttributeType::EnergyDamageReduction);
		if (descriptorFlags.test(Descriptors::IsAoE)) {
			reduce(AttributeType::AoEResistance);
		}

		const float beforeShields = damage;
		damage = modifiers.AbsorbDamage(GetId(), damage, towardsAttacker);
		result.absorbed = beforeShields - damage;

		if (GetAttributeValue(AttributeType::DistributeDamageAmongSquad) > 0) {
			damage = ShareWithSquad(damage, SquadSharing::Hurt);
		}

		result.landed = true;
		result.damage = damage;
		if (HasCombatantData()) {
			mCombatantData->mLastHit = HitDescription::Of(result.critical, damageSource, damageType, descriptors, direction);
			if (const auto attacker = attackerAttributes ? attackerAttributes->GetOwnerObject() : nullptr) {
				mCombatantData->mLastHit.attacker = attacker->GetId();
			}
		}
		const bool keepsHealth = IsPlayerControlled() && GetGame().GetCheats().heroesKeepHealth;
		if (damage > 0 && !keepsHealth) {
			// Only the hit that kills runs the death, not later ones on the corpse (a damage over time).
			const bool wasAlive = GetHealth() > 0;
			SetHealth(GetHealth() - damage);
			if (wasAlive && GetHealth() <= 0) {
				result.isKill = true;
				GetGame().OnObjectDeath(shared_from_this());
			}
		}
		return result;
	}

	std::tuple<float, float> ScaleForAttacker(
		const Object* attacker, const AttributesPtr& snapshot, const std::tuple<float, float>& range,
		DamageType type, DamageSource source, float coefficient, Descriptors descriptors
	) {
		if (!snapshot && !attacker) {
			return range;
		}

		const auto value = [&](AttributeType attribute) {
			return snapshot ? snapshot->GetValue(attribute) : attacker->GetAttributeValue(attribute);
		};

		AttackerBonuses bonuses;
		bonuses.damageBuff = value(AttributeType::DamageBuff);
		bonuses.typeDamage = {
			value(AttributeType::TechnologyTypeDamage), value(AttributeType::SpacetimeTypeDamage),
			value(AttributeType::LifeTypeDamage), value(AttributeType::ElementsTypeDamage),
			value(AttributeType::SupernaturalTypeDamage)
		};
		bonuses.projectileDamage = value(AttributeType::ProjectileDamageIncrease);
		bonuses.energyDamageBuff = value(AttributeType::EnergyDamageBuff);
		bonuses.areaDamage = value(AttributeType::AoEDamage);
		bonuses.damageOverTimeIncrease = value(AttributeType::DoTDamageDoneIncrease);
		bonuses.directAttackPercent = value(AttributeType::DirectAttackDamagePercent);
		bonuses.physicalDamageDone = value(AttributeType::PhysicalDamageDoneIncrease);
		bonuses.physicalDamageByAbility = value(AttributeType::PhysicalDamageDoneByAbilityIncrease);
		bonuses.energyDamageDone = value(AttributeType::EnergyDamageDoneIncrease);
		bonuses.energyDamageByAbility = value(AttributeType::EnergyDamageDoneByAbilityIncrease);
		bonuses.physicalDefense = value(AttributeType::PhysicalDefense);
		bonuses.energyDefense = value(AttributeType::EnergyDefense);
		bonuses.defenseBoostBasicDamage = value(AttributeType::DefenseBoostBasicDamage);
		bonuses.defenseBoostPhysicalDamage = value(AttributeType::DefenseBoostPhysicalDamage);
		if (attacker && bonuses.defenseBoostPhysicalDamage != 0.f) {
			const auto& numbers = MagicNumbers::Game();
			const float perPercent = attacker->GetRatingPerPercent();
			bonuses.defenseChance = 100.f * (HitRoll::AvoidChance(bonuses.physicalDefense, perPercent, numbers.dodgePercentCap) +
				HitRoll::AvoidChance(bonuses.energyDefense, perPercent, numbers.resistPercentCap));
		}
		bonuses.directAttackDamage = value(AttributeType::DirectAttackDamage);

		float scale = 1.f;
		if (attacker && coefficient != 0.f) {
			if (const auto primary = attacker->GetScalingAttribute()) {
				scale = AttackerDamage::PrimaryScale(value(*primary), MagicNumbers::Game().primaryAttributeIgnoreAmount, coefficient);
			}
		}

		const auto flags = static_cast<uint32_t>(descriptors);
		scale *= AttackerDamage::Multiplier(bonuses, flags, type, source);
		if (attacker) {
			scale *= attacker->GetDamageMultiplier(descriptors);
		}
		const float direct = AttackerDamage::DirectAttack(bonuses, flags);
		const auto scaled = [&](float amount) {
			return std::max(0.f, amount * scale + direct);
		};
		return { scaled(std::get<0>(range)), scaled(std::get<1>(range)) };
	}

	uint32_t CombatSourceFor(const Object* attacker) {
		const auto noun = attacker ? attacker->GetNoun() : nullptr;
		return noun && (noun->GetPlayerClassData() || noun->GetNonPlayerClassData()) ? attacker->GetId() : 0;
	}

	CombatEventFlags CombatFlagsFor(const DamageResult& result, Descriptors descriptors) {
		switch (result.outcome) {
			case HitOutcome::Dodged: return CombatEventFlags::Dodge;
			case HitOutcome::Resisted: return CombatEventFlags::Resist;
			case HitOutcome::Immune: return CombatEventFlags::Immune;
			default: break;
		}

		auto flags = result.damage > 0 ? CombatEventFlags::Damage : CombatEventFlags::None;
		if (result.isKill) {
			flags = flags | CombatEventFlags::KillingBlow;
		}
		if (result.critical) {
			flags = flags | CombatEventFlags::Critical;
		}
		if (static_cast<uint32_t>(descriptors) & static_cast<uint32_t>(Descriptors::HitReactNone)) {
			flags = flags | CombatEventFlags::NoReaction;
		}
		return flags;
	}

	namespace {
		// For the damage and healing of everything but heroes.
		float GetLevelStrength(const Instance& game) {
			return DifficultyTuning::Game().GetDamageMultiplier(game.GetChainData().GetLevelIndex(), game.GetChainData().GetStarLevel());
		}

		float GetPartyStrength(const Instance& game) {
			return PartyStrength::Damage(game.GetPlayers().size(), GameRules::Get().partyStrength);
		}
	}

	float Object::GetDamageMultiplier(Descriptors descriptors) const {
		if (StrikesAsHero()) {
			return 1.f;
		}
		// Thorns throw back a part of a hit that is as strong as the level already.
		const bool ignoresLevel = utils::enum_helper<Descriptors>::test(descriptors, Descriptors::IgnoreDifficulty);
		const bool ignoresPlayers = utils::enum_helper<Descriptors>::test(descriptors, Descriptors::IgnorePlayerCount);
		return (ignoresLevel ? 1.f : GetLevelStrength(GetGame())) * (ignoresPlayers ? 1.f : GetPartyStrength(GetGame()))
			* (ignoresLevel ? 1.f : GameRules::Get().enemyDamage);
	}

	float Object::GetRatingPerPercent() const {
		return DifficultyTuning::Game().GetRatingConversion(GetGame().GetChainData().GetLevelIndex());
	}

	std::tuple<float, bool> Object::Heal(
		const AttributesPtr& attackerAttributes,
		const std::tuple<float, float>& healRange,
		float healCoefficient,
		Descriptors descriptors,
		bool isScaled,
		bool ignoreCritical
	) {
		if (!HasCombatantData()) {
			return { 0.f, false };
		}

		float value = utils::random::get<float>(std::get<0>(healRange), std::get<1>(healRange));
		bool critical = false;

		if (isScaled) {
			const auto healer = attackerAttributes ? attackerAttributes->GetOwnerObject() : nullptr;
			Healing healing { .coefficient = healCoefficient };
			healing.isByHero = healer && healer->StrikesAsHero();
			if (healing.isByHero) {
				const auto main = healer->GetScalingAttribute();
				healing.mainAttribute = main ? healer->GetAttributeValue(*main) : 0.f;
				healing.ignoredPoints = MagicNumbers::Game().primaryAttributeIgnoreAmount;
			} else {
				healing.levelMultiplier = GetLevelStrength(GetGame()) * GetPartyStrength(GetGame());
			}
			if (attackerAttributes) {
				healing.increase = attackerAttributes->GetValue(AttributeType::HealIncrease);
				if (utils::enum_helper<Descriptors>::test(descriptors, Descriptors::IsHoT)) {
					healing.increase += attackerAttributes->GetValue(AttributeType::HoTDoneIncrease);
				}
			}

			value *= healing.Scale();
			if (!ignoreCritical) {
				critical = CheckCritical(attackerAttributes);
				if (critical) {
					value *= MagicNumbers::Game().criticalDamageBonus;
				}
			}
		}

		value *= 1.f - GetAttributeValue(AttributeType::HealingReduction);

		float maxHealth = GetMaxHealth();
		float health = GetHealth();

		SetHealth(health + value);
		if (value > 0 && health <= 0) {
			OnResurrect();
		}

		if (const float link = GetAttributeValue(AttributeType::DistributeDamageAmongSquad); link > 0) {
			ShareWithSquad((health + value - maxHealth) * link, [](auto reserves, float amount) {
				SquadSharing::Heal(reserves, amount);
				return 0.f;
			});
		}

		return { value, critical };
	}

	bool Object::CheckCritical(const AttributesPtr& attackerAttributes) const {
		if (!attackerAttributes) {
			return false;
		}

		if (attackerAttributes->GetValue(AttributeType::AutoCrit) > 0) {
			return true;
		}

		const auto& attacker = attackerAttributes->GetOwnerObject();
		if (!attacker) {
			return false;
		}

		// A hero's rating goes through the level's rating table, and anything else's counts in
		// whole percents (from the client: RatingConversion is only read for players).
		const float perPercent = attacker->StrikesAsHero() ? GetRatingPerPercent() : 0.f;
		return utils::random::get<float>(0.f, 1.f) < HitRoll::CriticalChance(attackerAttributes->GetValue(AttributeType::CriticalRating), perPercent);
	}

	float Object::ShareWithSquad(float amount, const std::function<float(std::span<SquadSharing::Reserve>, float)>& share) {
		const auto player = GetPlayer();
		if (!player || amount <= 0) {
			return amount;
		}

		std::vector<uint32_t> indexes;
		std::vector<SquadSharing::Reserve> reserves;
		for (uint32_t index = 0; index < 3; ++index) {
			const auto hero = player->GetCharacterObject(index);
			if (hero && hero.get() != this && !hero->IsDead()) {
				indexes.push_back(index);
				reserves.push_back({ hero->GetHealth(), hero->GetMaxHealth() });
			}
		}

		const float rest = share(reserves, amount);
		for (size_t i = 0; i < indexes.size(); ++i) {
			player->GetCharacterObject(indexes[i])->SetHealth(reserves[i].health);
			player->SyncCharacterData(indexes[i]);
		}
		return rest;
	}

	const HitDescription& Object::GetLastHit() const {
		static const HitDescription none;
		return HasCombatantData() ? mCombatantData->mLastHit : none;
	}

	bool Object::IsCorpseFadingAway() const {
		return HasCombatantData() && mCombatantData->mIsFadingAway;
	}

	void Object::SetCorpseFadingAway() {
		if (HasCombatantData()) {
			mCombatantData->mIsFadingAway = true;
		}
	}

	void Object::SetDeathTimer(float seconds) {
		if (HasCombatantData()) {
			mCombatantData->mDeathTimerEnd = seconds > 0 ? utils::get_milliseconds() + static_cast<uint64_t>(seconds * 1000.f) : 0;
		}
	}

	bool Object::IsDeathTimerOver() const {
		return HasCombatantData() && mCombatantData->mDeathTimerEnd > 0 && utils::get_milliseconds() >= mCombatantData->mDeathTimerEnd;
	}

	void Object::OnResurrect() {
		// Set corpse state to "Not dead"
		if (HasCombatantData()) {
			mCombatantData->mCorpseState = CorpseState::Alive;
			mCombatantData->mIsFadingAway = false;
		}

		// Death took its collision, and with that the client removes the body it walks with (0x9bc9d0).
		// Without one a hero answers every click with a walk to 0, 0, 0. One in reserve gets it on its return.
		SetHasCollision(!IsInSquadReserve());

		// Passives usually end on death, so it starts again.
		GetGame().StartPassive(shared_from_this());
	}

	// Interactable data
	bool Object::HasInteractableUsesLeft() const {
		if (mNoun) {
			if (mNoun->GetDoorData() != nullptr ||
				mNoun->GetSwitchData() != nullptr ||
				mNoun->GetPressureSwitchData() != nullptr
			) {
				return true;
			}
		}

		if (HasInteractableData()) {
			return mInteractableData->GetTimesUsed() < mInteractableData->GetUsesAllowed();
		}
		return false;
	}

	// Agent Blackboard
	uint32_t Object::GetTargetId() const {
		return HasAgentBlackboardData() ? mAgentBlackboardData->GetTargetId() : 0;
	}

	void Object::SetTargetId(uint32_t id) {
		if (HasAgentBlackboardData()) {
			mAgentBlackboardData->SetTargetId(id);
		}
	}

	StealthType Object::GetStealthType() const {
		return HasAgentBlackboardData() ? mAgentBlackboardData->GetStealthType() : StealthType::None;
	}

	void Object::SetStealthType(StealthType stealthType) {
		if (HasAgentBlackboardData()) {
			mAgentBlackboardData->SetStealthType(stealthType);
		}
	}

	bool Object::IsInCombat() const {
		return HasAgentBlackboardData() ? mAgentBlackboardData->IsInCombat() : 0;
	}

	void Object::SetInCombat(bool inCombat) {
		if (HasAgentBlackboardData()) {
			mAgentBlackboardData->SetInCombat(inCombat);
		}
	}

	void Object::SetAttackers(uint32_t attackers) {
		if (HasAgentBlackboardData()) {
			mAgentBlackboardData->SetNumAttackers(attackers);
			mAgentBlackboardData->SetInCombat(attackers > 0);
		}
	}

	// The client's MakeElite (0xa03fd0) is empty, so what it did is read from its callers: the captain's
	// own bonuses are what is left after EliteModifier's, and a captain's class lists its affixes.
	void Object::MakeElite() {
		auto& modifiers = GetGame().GetModifiers();
		modifiers.RequestByGuid(eliteModifier, GetId(), {});

		const auto difficulty = static_cast<int32_t>(GetGame().GetChainData().GetLevelIndex());
		if (const auto data = mNoun ? mNoun->GetNonPlayerClassData() : nullptr) {
			for (const auto& elite : data->GetEliteAffixes()) {
				if (elite.GetAffix() && elite.IsFor(difficulty)) {
					modifiers.RequestByGuid(utils::hash_id(elite.GetAffix()->GetModifier()), GetId(), {});
				}
			}
		}
	}

	bool Object::CanDropLoot() const {
		return mCanDropLoot;
	}

	void Object::SetCanDropLoot(bool canDropLoot) {
		mCanDropLoot = canDropLoot;
	}

	bool Object::IsWorthExperience() const {
		return mIsWorthExperience;
	}

	void Object::SetWorthExperience(bool isWorthExperience) {
		mIsWorthExperience = isWorthExperience;
	}

	bool Object::IsElite() const {
		return GetGame().GetModifiers().GetManager().HasAny(GetId(), eliteModifier);
	}

	// One more for an elite, and at most 3 (0x9e4b50).
	int32_t Object::GetNPCRank() const {
		constexpr int32_t highestRank = 3;
		const auto* data = mNoun ? mNoun->GetNonPlayerClassData().get() : nullptr;
		const auto rank = data ? data->GetRank() : 1;
		return IsElite() ? std::min(rank + 1, highestRank) : rank;
	}

	bool Object::IsTargetable() const {
		return HasAgentBlackboardData() ? mAgentBlackboardData->IsTargetable() : 0;
	}

	void Object::SetTargetable(bool targetable) {
		if (HasAgentBlackboardData()) {
			mAgentBlackboardData->SetTargetable(targetable);
		}
	}

	// Network & reflection
	void Object::WriteTo(RakNet::BitStream& stream) const {
		// This seems unused.

		using RakNet::bytes_to_bits;
		using RakNet::ReallocateStream;

		constexpr auto size = bytes_to_bits(0x308);
		const auto writeOffset = ReallocateStream(stream, size);

		// Find a nicer solution but... just dont store an extra int because i dont wanna.
		const auto& owner = GetOwnerObject();

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x010));
		Write<float>(stream, mScale);
		Write<float>(stream, mMarkerScale);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x018));
		Write(stream, GetPosition());
		Write(stream, mOrientation);
		Write(stream, mLinearVelocity);
		Write(stream, mAngularVelocity);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x050));
		Write<uint32_t>(stream, owner ? owner->GetId() : 0);
		Write<uint8_t>(stream, mTeam);
		Write<uint8_t>(stream, mPlayerIndex);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x058));
		Write<uint32_t>(stream, mInputSyncStamp);
		Write<bool>(stream, mbPlayerControlled);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x05F));
		Write<bool>(stream, mVisible);
		Write<bool>(stream, mbHasCollision);
		Write<uint8_t>(stream, static_cast<uint8_t>(mMovementType));

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x088));
		Write(stream, mMarkerId);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x0AC));
		Write(stream, mLastAnimationState);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x0B8));
		Write(stream, mLastAnimationPlayTime);
		Write(stream, mOverrideMoveIdleAnimationState);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x258));
		Write(stream, mGraphicsState);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x260));
		Write(stream, mGraphicsStateStartTime);
		Write(stream, mNewGraphicsStateStartTime);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x284));
		Write(stream, mDisableRepulsion);

		stream.SetWriteOffset(writeOffset + bytes_to_bits(0x288));
		Write(stream, mInteractableState);

		stream.SetWriteOffset(writeOffset + size);
	}

	void Object::WriteReflection(RakNet::BitStream& stream, Extent extent) const {
		RakNet::reflection_serializer<23> reflector(stream);
		reflector.begin();
		auto bits = mDataBits;
		// To one who did not see it thrown, a thing lies where it lands.
		const bool isTold = extent == Extent::Everything;
		if (isTold) {
			bits.set();
			// Without one the client keeps what the object is made with.
			bits.set(10, mLastAnimationState != 0);
			bits.set(11, mLastAnimationState != 0);
			bits.set(12, mOverrideMoveIdleAnimationState != 0);
			bits.set(13, mGraphicsState != 0);
			bits.set(14, mGraphicsState != 0);
			bits.set(15, mNewGraphicsStateStartTime != 0);
		}
		if (bits.any()) {
			if (bits.test(0)) { reflector.write<0>(mTeam); }
			if (bits.test(1)) { reflector.write<1>(mbPlayerControlled); }
			if (bits.test(2)) { reflector.write<2>(mInputSyncStamp); }
			if (bits.test(3)) { reflector.write<3>(mPlayerIndex); }
			if (bits.test(4)) { reflector.write<4>(mLinearVelocity); }
			if (bits.test(5)) { reflector.write<5>(mAngularVelocity); }
			if (bits.test(6)) { reflector.write<6>(isTold ? GetRestingPosition() : GetPosition()); }
			if (bits.test(7)) { reflector.write<7>(mOrientation); }
			if (bits.test(8)) { reflector.write<8>(mIsGrowthHeld ? mMarkerScale : mScale); }
			if (bits.test(9)) { reflector.write<9>(mMarkerScale); }
			if (bits.test(10)) { reflector.write<10>(mLastAnimationState); }
			if (bits.test(11)) { reflector.write<11>(mLastAnimationPlayTime); }
			if (bits.test(12)) { reflector.write<12>(mOverrideMoveIdleAnimationState); }
			if (bits.test(13)) { reflector.write<13>(mGraphicsState); }
			if (bits.test(14)) { reflector.write<14>(mGraphicsStateStartTime); }
			if (bits.test(15)) { reflector.write<15>(mNewGraphicsStateStartTime); }
			if (bits.test(16)) { reflector.write<16>(mVisible); }
			if (bits.test(17)) { reflector.write<17>(mbHasCollision); }

			if (bits.test(18)) {
				const auto& owner = GetOwnerObject();
				reflector.write<18>(owner ? owner->GetId() : 0);
			}

			if (bits.test(19)) { reflector.write<19>(isTold && mMovementType == MovementType::Lobbed ? MovementType::Default : mMovementType); }
			if (bits.test(20)) { reflector.write<20>(mDisableRepulsion); }
			if (bits.test(21)) { reflector.write<21>(mInteractableState); }
			if (bits.test(22)) { reflector.write<22>(mMarkerId); }
		}
		reflector.end();
	}

	void Object::ResetUpdateBits() {
		mDataBits.reset();
	}

	bool Object::NeedUpdate() const {
		return (mFlags & Object::UpdateFlags) || mDataBits.any();
	}

	uint16_t Object::GetFlags() const {
		return mFlags;
	}

	void Object::SetFlags(uint16_t flags) {
		mFlags = static_cast<Flags>(flags);
	}
}
