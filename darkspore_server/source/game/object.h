
#ifndef _GAME_OBJECT_HEADER
#define _GAME_OBJECT_HEADER

// Include
#include "effectlist.h"
#include "noun.h"
#include "attributes.h"
#include "herogear.h"
#include "attributestack.h"
#include "aiopening.h"
#include "aiphases.h"
#include "stimuli.h"
#include "threatlist.h"
#include "behaviorrunner.h"
#include "hitdescription.h"
#include "cooldowntable.h"
#include "thinkclock.h"
#include "hitroll.h"
#include "locomotion.h"
#include "lua.h"
#include "serverevent.h"
#include "squadsharing.h"

#include <functional>
#include <map>
#include <span>
#include <tuple>

// Predefined
namespace SporeNet { class Part; }

// Game
namespace Game {

	// DamageResult
	// One hit: whether it landed (see HitRoll for dodge, resist and immune), and how hard.
	struct DamageResult {
		bool landed = false;
		float damage = 0;
		float absorbed = 0; // What shields took
		bool critical = false;
		bool isKill = false;
		HitOutcome outcome = HitOutcome::Hit;
	};

	// Who a CombatEvent may name as its source: a hero or an enemy. The client crashes on a prop, so that gives 0.
	uint32_t CombatSourceFor(const Object* attacker);
	// The client's combat flags for a hit: Damage, KillingBlow, Critical, Dodge, Resist or Immune, and NoReaction.
	CombatEventFlags CombatFlagsFor(const DamageResult& result, Descriptors descriptors);

	class Object;

	// A hit's damage range with the attacker's side applied (see AttackerDamage and docs/damage.md).
	// The bonuses come from the snapshot, else from the attacker now. The primary stat needs the
	// attacker's class, so without the attacker it is left out.
	std::tuple<float, float> ScaleForAttacker(
		const Object* attacker, const AttributesPtr& snapshot, const std::tuple<float, float>& range,
		DamageType type, DamageSource source, float coefficient, Descriptors descriptors);
	class ObjectManager;

	using ObjectPtr = std::shared_ptr<Object>;

	// StealthType
	enum class StealthType : uint8_t {
		None = 0,
		Technology,
		Supernatural,
		FullyInvisible
	};

	// CorpseState
	enum class CorpseState : uint32_t {
		Alive = 0,
		Unknown,
		Vaporized
	};

	// CombatantData
	class CombatantData {
		public:
			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream) const;

		private:
			CorpseState mCorpseState = CorpseState::Alive;
			bool mIsFadingAway = false; // Not sent
			uint64_t mDeathTimerEnd { 0 }; // When a corpse goes, 0 for never
			HitDescription mLastHit;    // Not sent

			float mHitPoints = 0;
			float mManaPoints = 0;

			bool mCorpseFadingAway = false;

			friend class Object;
	};

	// InteractableData
	class InteractableData {
		public:
			InteractableData(const ObjectPtr& object);

			uint32_t GetAbility() const;
			void SetAbility(uint32_t ability);

			int32_t GetTimesUsed() const;
			void SetTimesUsed(int32_t timesUsed);

			int32_t GetUsesAllowed() const;
			void SetUsesAllowed(int32_t usesAllowed);

			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream) const;

		private:
			ObjectPtr mObject;

			uint32_t mAbility = 0;

			int32_t mTimesUsed = 0;
			int32_t mUsesAllowed = 0;

			friend class Object;
	};

	// LootData
	class LootData {
		public:
			LootData(const ObjectPtr& object);

			uint32_t GetRigblockAsset() const;
			uint32_t GetPrefixAsset() const;
			uint32_t GetPrefixSecondaryAsset() const;
			uint32_t GetSuffixAsset() const;

			int32_t GetLevel() const;
			int32_t GetRarity() const;
			int32_t GetCatalystLevel() const;

			void SetId(uint64_t id);
			void SetInstanceId(uint64_t id);

			void SetPart(const SporeNet::Part& part);
			void SetDNAAmount(float amount);
			void SetCatalystLevel(int32_t level);

			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream) const;

		private:
			ObjectPtr mObject;

			uint64_t mId = 0;
			uint64_t mInstanceId = 0;

			uint32_t mRigblockAsset = 0;
			uint32_t mSuffixAssetId = 0;
			uint32_t mPrefixAssetId = 0;
			uint32_t mSecondaryPrefixAssetId = 0;

			int32_t mItemLevel = 0;
			int32_t mRarity = 0;
			int32_t mCatalystLevel = 0;

			float mDNAAmount = 0;

			friend class Object;
	};

	// AgentBlackboard
	class AgentBlackboard {
		public:
			AgentBlackboard(const ObjectPtr& object);

			uint32_t GetTargetId() const;
			void SetTargetId(uint32_t id);

			uint32_t GetNumAttackers() const;
			void SetNumAttackers(uint32_t attackers);

			StealthType GetStealthType() const;
			void SetStealthType(StealthType stealthType);

			bool IsInCombat() const;
			void SetInCombat(bool inCombat);

			bool IsTargetable() const;
			void SetTargetable(bool targetable);

			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream) const;

		private:
			ObjectPtr mObject;

			uint32_t mTargetId = 0;
			uint32_t mNumAttackers = 0;

			StealthType mStealthType = StealthType::None;

			bool mInCombat = false;
			bool mTargetable = false;
	};

	// Modifier
	class Modifier {
		public:
			Modifier(const ObjectPtr& object, uint32_t id);

			uint32_t GetDuration() const;
			void SetDuration(uint32_t duration);
			void ResetDuration();

			uint8_t GetStackCount() const;
			void SetStackCount(uint8_t count);

		private:
			ObjectPtr mObject;
			ObjectPtr mTargetObject;

			uint64_t mTimestamp = 0;

			uint32_t mId = 0;
			uint32_t mDuration = 0xFFFFFFFF;

			uint8_t mStackCount = 0;

			bool mBind = false;
			bool mDirty = true;
	};

	struct GambitCast;

	// AI
	// Runs an NPC's AI definition. Hero summons run their gambits (GambitRunner); other NPCs only do
	// with AI_MOBS on (RunsGambits), and otherwise keep what they did before.
	// Belongs to its object, so it holds it by reference (a shared pointer to its owner kept every
	// NPC alive), and its target weakly, so a target that is gone is dropped.
	class AI {
		public:
			explicit AI(Object& object);

			void OnTick();

			// Before the object goes: its behavior's exit step still finds it.
			void OnRemoved();

			// A modifier takes the agent over (a stun, a fear): it leaves its behavior and its cast. It has
			// no will of its own until no modifier controls it (0xa20e70, right after death in its list).
			void LoseControl();

			// nAgent's aggro list: everyone on its threat list that it can fight now, most hated first.
			// For a hero's summon, the live hostile creatures within its aggro range, nearest first
			// (OrderHostiles). The best target is the first of them.
			std::vector<uint32_t> GetAggroList() const;
			ObjectPtr GetBestTarget() const;

			// A behavior of the fight sleeps on when the last target is gone, until the AI's next thought ends it:
			// Behavior_Flee and Behavior_FleeFacing ask for a target again and again, without a wait.
			bool MayWakeBehavior() const;

			// Hurt by someone, or made to hate them by a script. A script's threat leaves the opening
			// out: the client raises no first aggro for it (0x9e4640's flags).
			void TookDamageFrom(const Object& attacker, float amount);
			void AddThreat(const Object& target, float amount);
			float GetThreat(uint32_t target) const;
			// A target that left the field, and who came in its place.
			void ReplaceTarget(uint32_t from, uint32_t to);

			// AlertObject (0x9e4870): it knows of the target now, and opens as if an ally had called.
			void Alert(const Object& target);
			// Whether something of these flags happened to it lately, and it has not acted since.
			bool HasStimulus(uint32_t flags) const;
			// Whether an ability its gambits use has any of these descriptors (0xa03930).
			bool HasAbilityWith(Descriptors descriptors) const;
			void OverrideOpening(uint32_t ability);
			void SkipOpening();

			// nAgent.InPerceptionCircle: whether a point, widened by a radius, touches the circle the
			// agent perceives (0xa0aea0). The client builds that circle from the camera around the
			// owner (0x9e4040); the server has no camera, so it is the aggro range around the owner,
			// or around the agent when it has none. Pets leave a fight that strays outside it.
			bool InPerceptionCircle(const glm::vec3& point, float radius) const;

		private:
			// Picks and casts a gambit, a few times a second rather than on every update: a
			// condition is a script, and a cast that fails before it pays its cooldown would
			// otherwise go again on the next update.
			// Leaves its behavior and cast, and runs its death ability.
			void Die();
			void LieDead();
			void Think();

			// A mob with nobody to fight idles, and opens on the first one it notices. Returns whether
			// that is all it does for now. A hero's summon has no such start here.
			bool Open(const AIDefinition& definition);
			AIOpening& Opening(const AIDefinition& definition);
			bool IsFighting(const AIDefinition& definition);

			// Forgets who died or got away, and notices who came near.
			void Perceive();
			std::vector<uint32_t> HostilesWithin(float radius) const;
			// Mobs that have not noticed anyone come to help (alertRange). The alarm goes one step: who
			// was called does not call others. How EA's server passed it on is not known.
			void CallAllies(const Object& target);
			void HearCall(const Object& target, float distance);
			// Those near enough to hear it know that it died. How far EA's server told it is not known; this is
			// as far as a call for help carries.
			void TellAlliesOfDeath() const;
			void HearOfDeath(const Object& ally);

			const AIDefinition* Definition() const;
			bool KeepsThreat() const;
			void Hate(const Object& target, float amount);

			// Goes on to its AI's next phase once a condition for that holds.
			void ChangePhase(const AIDefinition& definition);
			const Phase* CurrentPhase(const AIDefinition& definition) const;
			AIPhases& Phases(const AIDefinition& definition) const;
			// A turret has no locomotion to turn it, so it turns itself to its target.
			void TurnToward(const ObjectPtr& target);

			// The idle behavior (follow the owner) while no ability of the agent runs: combatIdle in
			// combat, passiveIdle out of it (0xa21c10, 0xa214d0).
			void RunIdle(const AIDefinition& definition);
			// Walks to within distance of the cast's target.
			void Pursue(const GambitCast& cast, float distance);

			// What every NPC did before gambits ran: the first-aggro cast at the first player in
			// aggro range, and turning to face them.
			void TickWithoutGambits();
			ObjectPtr FindPlayerInAggroRange() const;

			bool Cast(uint32_t abilityId, const ObjectPtr& target, const glm::vec3& position);
			bool Cast(const AbilityPtr& ability, const ObjectPtr& target, const glm::vec3& position);

		private:
			Object& mObject;
			std::weak_ptr<Object> mTarget;
			BehaviorRunner mBehavior;

			ThinkClock mThinkClock;
			bool mDied = false;

			// The target the last pursuit walked to, and where it stood then.
			uint32_t mPursuitAttempt = 0;
			glm::vec3 mPursuedAt {};
			uint32_t mPursuedId = 0;

			uint8_t mGambit = 0;

			std::optional<AIOpening> mOpening;
			// Made at its first use, since the AI definition is not known before.
			mutable std::optional<AIPhases> mPhases;
			ThreatList mThreat;
			Stimuli mStimuli;
			// An ally's alarm brought it into the fight, which it joins at this time.
			uint64_t mReactAt = 0;
			bool mAlerted = false;

			bool mFirstAggro = false;
	};

	// ObjectDataBits
	namespace ObjectDataBits {
		enum : uint8_t {
			Team = 0,
			PlayerControlled,
			InputSyncStamp,
			PlayerIndex,
			LinearVelocity,
			AngularVelocity,
			Position,
			Orientation,
			Scale,
			MarkerScale,
			LastAnimationState,
			LastAnimationPlayTime,
			OverrideMoveIdleAnimationState,
			GraphicsState,
			GraphicsStateStartTime,
			NewGraphicsStateStartTime,
			Visible,
			HasCollision,
			OwnerId,
			MovementType,
			DisableRepulsion,
			InteractableState,
			MarkerId,
			Count
		};
	}

	// Object
	class Object : public std::enable_shared_from_this<Object> {
		public:
			enum Flags : uint16_t {
				None							= 0,
				MarkedForDeletion				= 1 << 0,
				Created							= 1 << 1,
				Dirty							= 1 << 2,
				UpdateCombatant					= 1 << 3,
				UpdateAttributes				= 1 << 4,
				UpdateLootData					= 1 << 5,
				UpdateAgentBlackboardData		= 1 << 6,
				UpdateInteractableData			= 1 << 7,
				UpdateLocomotion				= 1 << 8,

				UpdateFlags = UpdateCombatant | UpdateAttributes | UpdateLootData | UpdateAgentBlackboardData | UpdateInteractableData | UpdateLocomotion
			};

		protected:
			Object(ObjectManager& manager, uint32_t id, uint32_t noun);

		public:
			virtual ~Object() = default;

			virtual void Initialize();

			bool IsCreature() const;

			virtual void OnActivate();
			virtual void OnDeactivate();
			virtual void OnTick(float deltaTime);

			void SetTickOverride(sol::protected_function func);
			void SetPassiveAbility(const AbilityPtr& ability);

			ObjectManager& GetObjectManager();
			const ObjectManager& GetObjectManager() const;

			Instance& GetGame();
			const Instance& GetGame() const;

			LuaThread* GetLuaThread() const;
			void SetLuaThread(LuaThread* thread);
			
			bool HasCombatantData() const;
			const std::unique_ptr<CombatantData>& CreateCombatantData();
			const std::unique_ptr<CombatantData>& GetCombatantData() const;

			bool HasInteractableData() const;
			const std::unique_ptr<InteractableData>& CreateInteractableData();
			const std::unique_ptr<InteractableData>& GetInteractableData() const;

			bool HasAttributeData() const;
			const std::unique_ptr<Attributes>& GetAttributeData() const;

			// What a projectile fights with, taken from its caster at launch.
			const AttributesPtr& GetAttributeSnapshot() const;
			void SetAttributeSnapshot(const AttributesPtr& snapshot);

			bool HasLootData() const;
			const std::unique_ptr<LootData>& CreateLootData();
			const std::unique_ptr<LootData>& GetLootData() const;

			bool HasLocomotionData() const;
			const std::unique_ptr<Locomotion>& CreateLocomotionData();
			const std::unique_ptr<Locomotion>& GetLocomotionData() const;

			bool HasAgentBlackboardData() const;
			const std::unique_ptr<AgentBlackboard>& CreateAgentBlackboardData();
			const std::unique_ptr<AgentBlackboard>& GetAgentBlackboardData() const;

			// The NPC's AI, or null for a player's creature.
			AI* GetAI();
			const AI* GetAI() const;

			// Called just before the object is removed, while scripts can still reach it.
			void OnRemoved();

			uint64_t GetAssetId() const;
			void SetAssetId(uint64_t assetId);

			const NounPtr& GetNoun() const;

			uint32_t GetId() const;
			uint32_t GetNounId() const;

			NounType GetType() const;
			NpcType GetNpcType() const;

			const glm::vec3& GetPosition() const;
			void SetPosition(const glm::vec3& position);
			void SetPositionSimulated(const glm::vec3& position);

			const glm::quat& GetOrientation() const;
			void SetOrientation(const glm::quat& orientation);

			const glm::vec3& GetLinearVelocity() const;
			void SetLinearVelocity(const glm::vec3& velocity);
			// How it moves now, a walk included. The client's physics keeps both in one (+0x34).
			glm::vec3 GetVelocity() const;

			const glm::vec3& GetAngularVelocity() const;
			void SetAngularVelocity(const glm::vec3& velocity);

			const BoundingBox& GetBoundingBox() const;

			// What an area around a point has to reach for the object to be in it (BodySphere).
			BoundingSphere GetBoundingSphere() const;

			const glm::vec3& GetExtent() const;
			void SetExtent(const glm::vec3& extent);

			float GetFootprintRadius() const;

			// How wide it is for the walking map and in a crowd: as it was made. The client settles this once, with
			// the creature's mover (0x9e7620), so an elite or a hero that grows still walks where it could before.
			float GetWalkingRadius() const;

			// Its element from its class, numbered as the scripts' nDamageTypes. 0 without a class.
			uint32_t GetCreatureType() const;
			// The radius of a round body that fits the noun's size: half its width, where the
			// footprint reaches the corner of that square.
			float GetBodyRadius() const;
			glm::vec3 GetCenterPoint() const;

			float GetCurrentSpeed() const;
			float GetModifiedMovementSpeed() const;
			// The speed the client walks it at.
			float GetWalkingSpeed() const;
			
			// Physics
			std::vector<ObjectPtr> GetCollidingObjectsWith(const CollisionVolume& collisionVolume, const std::vector<NounType>& types) const;
			bool IsColliding() const;
			bool IsProjectile() const;
			// Shot or thrown: the client moves it by itself, from the flight the server told it.
			bool FliesByItself() const;
			// Where a thrown thing comes down, and anything else is.
			glm::vec3 GetRestingPosition() const;

			// Effects
			std::optional<uint8_t> AddEffect(uint32_t effect); // its place, see EffectList
			std::optional<uint8_t> RemoveEffect(uint32_t effect);
			bool RemoveEffectAt(uint8_t place);

			// Cooldown
			bool HasCooldown(uint32_t abilityId) const;
			uint32_t GetCooldownLeft(uint32_t abilityId) const; // Milliseconds
			CooldownTable& GetCooldowns() { return mCooldowns; }
			// Busy with a cast for so long. Whether that cast still runs is not known here (Instance::GetHoldLeft).
			void HoldFor(uint32_t milliseconds);
			uint32_t GetHoldLeft() const; // Milliseconds

			// The attribute the ability scales with, as nAbility.GetAbilityAttributeValue gives it.
			float GetAbilityAttributeValue(const Ability& ability) const;

			// Properties
			float GetAttributeValue(uint8_t idx) const;
			float GetAttributeValue(AttributeType type) const;
			// The value before buffs and other changes (AttributeStack's base).
			float GetUnbuffedAttributeValue(AttributeType type) const;
			// nGameObject.MirrorBaseAttributes: a summon's stats as shares of its source's (AttributeMirror).
			void MirrorBaseAttributes(const ObjectPtr& source);
			void SetAttributeValue(uint8_t idx, float value);
			void SetAttributeValue(AttributeType type, float value);

			// A stat that grows with a primary stat (see StatShares) keeps its class base here,
			// and is worked out again whenever that primary stat changes.
			void SetStatShareBase(AttributeType derived, float classBase);

			// Adds a hero's gear to what its class gives, with the class's limits times limitScale, and heals it.
			// The extra health comes on top of the limits.
			void PutOn(const HeroGear& gear, float limitScale, float extraHealth = 0);

			// A change made by a script. The handle takes it off again.
			uint32_t AddAttributeChange(uint8_t idx, float value, AttributeOp op);
			void RemoveAttributeChange(uint32_t handle);

			PrimaryAttribute GetPrimaryAttribute() const;
			float GetPrimaryAttributeValue() const;
			// The one that its damage and healing grow with. A hero's summon takes over its hero's (0x9e3520), for its own value of it.
			std::optional<AttributeType> GetScalingAttribute() const;
			// Its blows and heals are a hero's: they grow with that attribute and not with the level, and its critical rating goes through
			// the level's table. So are those of a summon, which has the player of its hero (0x9e31f5).
			bool StrikesAsHero() const;

			float GetHealth() const;
			float GetMaxHealth() const;
			void SetHealth(float newHealth);

			// Dies the way a killing hit makes it die. Does nothing to the dead or to non-combatants.
			bool IsDead() const;
			void Kill();

			float GetMana() const;
			float GetMaxMana() const;
			void SetMana(float newMana);

			ObjectPtr GetOwnerObject() const;
			void SetOwnerObject(const ObjectPtr& object);

			// Who is hated for what this object does (a trap's or a drone's owner), 0 for itself. The
			// client puts it in the attribute snapshot of its hits (0x9e3140).
			uint32_t GetAggroDelegate() const;
			void SetAggroDelegate(uint32_t id);

			// The modifier whose script made this creature (Char's fire elemental), 0 for any other.
			uint32_t GetSpawnModifier() const;
			void SetSpawnModifier(uint32_t modifierId);

			// When the script that set the current animation started (ms), so an older one's reset
			// leaves it alone.
			uint64_t GetAnimationScriptStart() const;
			void SetAnimationScriptStart(uint64_t startedMs);

			uint32_t GetInputSyncStamp() const;
			void SetInputSyncStamp(uint32_t inputSyncStamp);

			uint32_t GetInteractableState() const;
			void SetInteractableState(uint32_t interactableState);

			// Shown instead of its walk and its idle, such as being pulled. 0 for its own.
			void SetOverrideMoveAnimation(uint32_t state);

			uint32_t GetMarkerId() const;
			void SetMarkerId(uint32_t markerId);

			float GetScale() const;
			// Its own size, which BodyScale adds to.
			float GetMarkerScale() const;
			void SetMarkerScale(float scale);
			void SetScale(float scale);
			// Whether clients are told only the size it was made with for now (Newcomers).
			void HoldGrowth(bool isHeld);

			uint8_t GetTeam() const;
			void SetTeam(uint8_t team);

			MovementType GetMovementType() const;
			void SetMovementType(MovementType movementType);

			PlayerPtr GetPlayer() const;
			uint8_t GetPlayerIndex() const;
			void SetPlayerIndex(uint8_t playerIndex);

			bool IsPlayerControlled() const;
			bool IsImmobilized() const;

			bool HasCollision() const;
			void SetHasCollision(bool collision);
			// Whether creatures that walk keep off each other here (0xa03cc0). A charge does not.
			void SetNavCollision(bool collides);
			bool HasNavCollision() const { return !mDisableRepulsion; }

			bool IsVisible() const;
			void SetVisible(bool visible);

			// A squad hero that is not deployed. The original deletes the object and keeps the hero's
			// health and power (0x9be400). Here it stays, but hidden, without a body, and out of reach for
			// searches, damage and modifiers.
			bool IsInSquadReserve() const { return mInSquadReserve; }
			void SetInSquadReserve(bool reserve);
			// For a hero who goes back to the ship while the others play on.
			void Undeploy();

			bool IsDirty() const;
			void SetDirty(bool dirty);

			bool IsMarkedForDeletion() const;
			void MarkForDeletion();

			// Combatant functions
			bool IsOverdriveActive() const;

			DamageResult TakeDamage(
				const AttributesPtr& attackerAttributes,
				const std::tuple<float, float>& damageRange,
				DamageType damageType, DamageSource damageSource, float damageCoefficient,
				Descriptors descriptors, float damageMultiplier, const glm::vec3& direction
			);

			std::tuple<float, bool> Heal(
				const AttributesPtr& attackerAttributes,
				const std::tuple<float, float>& healRange,
				float healCoefficient,
				Descriptors descriptors,
				bool isScaled,
				bool ignoreCritical
			);

			bool CheckCritical(const AttributesPtr& attackerAttributes) const;
			// Rating per percent of dodge, resist and critical chance at this level.
			float GetRatingPerPercent() const;
			// What this level and the number of players do to the damage and healing it deals: 1 for heroes.
			float GetDamageMultiplier(Descriptors descriptors) const;
			// For Soul Link: shares with the living heroes in reserve and returns what is left for this one.
			float ShareWithSquad(float amount, const std::function<float(std::span<SquadSharing::Reserve>, float)>& share);
			// The bonus of an attacker that hits harder from behind, or from the side. `direction` is where the hit goes.
			float BonusFromBehind(const AttributesPtr& attacker, const glm::vec3& direction) const;
			bool IsHeroHitByItsType(const AttributesPtr& attackerAttributes) const;

			// The last hit that landed, and nothing for one a script kills outright.
			const HitDescription& GetLastHit() const;

			// Its corpse is going, so it can no longer be brought back (scripts set it).
			bool IsCorpseFadingAway() const;
			void SetCorpseFadingAway();
			// How long the corpse still lies there (0x9d9030); a repair starts it again. 0 is for ever.
			void SetDeathTimer(float seconds);
			bool IsDeathTimerOver() const;

			void OnResurrect();

			// Interactable data
			bool HasInteractableUsesLeft() const;

			// Agent Blackboard
			uint32_t GetTargetId() const;
			void SetTargetId(uint32_t id);

			StealthType GetStealthType() const;
			void SetStealthType(StealthType stealthType);

			bool IsInCombat() const;
			void SetInCombat(bool inCombat);
			// How many enemies are after this hero. With any, it is in combat.
			void SetAttackers(uint32_t attackers);

			// Gives it the elites' strength and those its class names (nGameObject.MakeElite).
			void MakeElite();
			bool IsElite() const;
			// Copies and the resurrected give nothing (nGameObject.MarkCantDropLoot).
			bool CanDropLoot() const;
			void SetCanDropLoot(bool canDropLoot);
			// nGameObject.MarkNotWorthXP.
			bool IsWorthExperience() const;
			void SetWorthExperience(bool isWorthExperience);
			// The rank an NPC casts its abilities at.
			int32_t GetNPCRank() const;
			bool IsTargetable() const;
			void SetTargetable(bool targetable);

			// Network & reflection
			void WriteTo(RakNet::BitStream& stream) const;
			void WriteReflection(RakNet::BitStream& stream, Extent extent = Extent::Changes) const;

			void ResetUpdateBits();

		protected:
			bool NeedUpdate() const;

			uint16_t GetFlags() const;
			void SetFlags(uint16_t flags);

			void RefreshStatShares(AttributeType primary);
			// Health and power follow a maximum that changed: a hero keeps its share, others are only cut off.
			void FollowMaximum(AttributeType changed, float before);

		protected:
			// The width of its class, before any size of its own.
			float GetPlainFootprint() const;

			ObjectManager& mManager;

			// TODO: add some better way for handling the abilities
			LuaThread* mLuaThread { nullptr };

			sol::protected_function mTickOverride = sol::nil;
			AbilityPtr mPassiveAbility;

			BoundingBox mBoundingBox;

			std::unordered_map<uint32_t, std::shared_ptr<Modifier>> mModifiers;
			AttributesPtr mAttributeSnapshot;
			CooldownTable mCooldowns;
			uint64_t mHeldUntil = 0;

			std::unique_ptr<EffectList> mEffects;
			std::unique_ptr<Attributes> mAttributes;
			AttributeStack mAttributeStack;
			std::map<AttributeType, float> mStatShareBases;
			std::unique_ptr<CombatantData> mCombatantData;
			std::unique_ptr<InteractableData> mInteractableData;
			std::unique_ptr<LootData> mLootData;
			std::unique_ptr<Locomotion> mLocomotionData;
			std::unique_ptr<AgentBlackboard> mAgentBlackboardData;
			std::unique_ptr<AI> mAI;

			NounPtr mNoun;

			ObjectPtr::weak_type mOwnerObject;
			uint32_t mSpawnModifier = 0;
			uint32_t mAggroDelegate = 0;
			uint64_t mAnimationScriptStart = 0;

			uint64_t mAssetId;

			uint32_t mId;
			uint32_t mNounId;

			MovementType mMovementType = MovementType::Default;

			Flags mFlags = Flags::None;

			// mostly reflection for now
			glm::quat mOrientation {};
			glm::vec3 mLinearVelocity {};
			glm::vec3 mAngularVelocity {};

			uint64_t mLastAnimationPlayTime = 0;
			uint64_t mGraphicsStateStartTime = 0;
			uint64_t mNewGraphicsStateStartTime = 0;

			uint32_t mInputSyncStamp = 0;
			uint32_t mLastAnimationState = 0;
			uint32_t mOverrideMoveIdleAnimationState = 0;
			uint32_t mGraphicsState = 0;
			uint32_t mInteractableState = 0;
			uint32_t mMarkerId = 0;

			float mScale = 1;
			float mMarkerScale = 1;
			bool mIsGrowthHeld = false;
			float mLifetimeLeft = 0; // 0 for an object that stays

			uint8_t mTeam = 0;
			uint8_t mPlayerIndex = 0xFF;

			bool mbPlayerControlled = false;
			bool mVisible = true;
			bool mInSquadReserve = false;
			bool mCanDropLoot = true;
			float mUsualHealth = 0.f; // A creature's without the host's factor for enemies
			bool mIsWorthExperience = true;
			bool mbHasCollision = true;
			bool mDisableRepulsion = false;

			std::bitset<ObjectDataBits::Count> mDataBits;

			friend class Instance;
			friend class ObjectManager;
			friend class InteractableData;
			friend class LootData;
			friend class AgentBlackboard;
			friend class Locomotion;
	};
}

#endif
