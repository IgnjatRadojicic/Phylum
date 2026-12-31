
#ifndef _GAME_INSTANCE_HEADER
#define _GAME_INSTANCE_HEADER

// Include
#include "predefined.h"

#include "blaze/types.h"
#include "blaze/functions.h"

#include "raknet/arenamessages.h"
#include "raknet/types.h"

#include "player.h"
#include "level.h"
#include "levelgeometry.h"
#include "levelports.h"
#include "navigation.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <functional>

#include "campaign.h"
#include "cashout.h"
#include "absentplayers.h"
#include "arenamatch.h"
#include "bot.h"
#include "castpursuit.h"
#include "chainrun.h"
#include "devcommands.h"
#include "enemyspawner.h"
#include "gravityfields.h"
#include "newcomers.h"
#include "levelencounters.h"
#include "matchroster.h"
#include "missionend.h"
#include "missionstats.h"
#include "objectives.h"
#include "crystaleffects.h"
#include "enemydrops.h"
#include "experience.h"
#include "orbdrops.h"
#include "rewarddrops.h"
#include "interaction.h"
#include "interactionuse.h"
#include "interactionwalk.h"
#include "recentdamage.h"
#include "selfcheck.h"
#include "serverevent.h"

// Game
namespace Game {
	// GameInfo
	struct GameInfo {
		std::map<std::string, std::string> attributes;

		std::vector<uint32_t> capacity;
		std::vector<uint32_t> slots { 0 };

		std::string name;
		std::string level;
		std::string type;

		uint64_t settings = 0;

		int64_t clientId = 0;

		Blaze::IpAddress internalIP;
		Blaze::IpAddress externalIP;

		Blaze::PresenceMode presenceMode;
		Blaze::GameState state;
		Blaze::GameNetworkTopology networkTopology;
		Blaze::VoipTopology voipTopology;

		uint16_t maxPlayers = 0;
		uint16_t queueCapacity = 0;

		bool resetable = false;
		bool ignore = false;
	};

	using GameInfoPtr = std::shared_ptr<GameInfo>;

	// Rule
	struct Rule {
		std::string name;
		std::string thld;
		std::string value;
	};

	// Criteria
	struct Criteria {
		// Custom
		uint32_t ida;
		// NAT
		// PSR
		// RANK
		std::vector<Rule> rules;

	};

	// Matchmaking
	struct Matchmaking {
		GameInfoPtr gameInfo;
		std::string id;
	};

	// Predefined
	class ObjectManager;
	class Lua;
	class ModifierSystem;
	class ScriptTriggerVolumes;
	class JumpArc;
	struct ModifierInstance;
	class DamageEvents;
	class ActionEvents;
	class FightWatch;
	class HeroRecall;
	class SquadOverdrive;
	class AbilityEvent;
	class Ability;
	class AbilityEventDelivery;
	struct DamageReport;

	// Instance
	class Instance {
		private:
			static InstancePtr Create(uint32_t id, LevelPorts::Lease port);

			Instance(uint32_t id, LevelPorts::Lease port);

		public:
			~Instance();

			bool Start();
			bool HasStarted() const;
			// Its players are in a level, or at the end of one.
			bool IsUnderWay() const { return mGameStarted; }

			// Objects and scripts with no network, which is all a check needs.
			void CreateWorld();
			// Goes to a level of the campaign, with new enemies and paths. False when there is no such level.
			// A level that everybody has finished comes on one of the maps they know. Stars make the last level harder.
			bool ChooseLevel(uint32_t index, uint32_t stars = 0);
			// A layout for the level chosen, by how far the players are.
			uint32_t RollLayout(uint32_t finished) const;
			// Of anything but a hero, by the level and its stars.
			float GetHealthMultiplier() const;
			// A PvP match between these teams, on one of its own maps.
			void ChooseArena(ArenaTeams teams);
			// Nothing in a mission.
			ArenaMatch* GetArena() { return mArena.get(); }
			const ArenaMatch* GetArena() const { return mArena.get(); }
			// The teams and the score, as the lobby and the results show them.
			RakNet::ArenaResults DescribeArena() const;
			void UpdateArena();
			void KeepArenaHeroes();
			void PayArena();
			// The match is lost for a team that nobody is left of.
			void GiveUpWithout(int64_t id);
			// From the results to the planet on offer. The players and their connection stay.
			void FlyOn();
			void StartOffline(const SporeNet::UserPtr& user, std::function<void(std::string_view)> observer);
			void Stop();

			bool IsLevelLoaded() const;
			bool LoadLevel();
			// The breakables, doors and obelisks that the layout puts in the level.
			void CreateLevelObjects();
			// TEST_ENEMIES_AT_SPAWN: enemies of the level's kinds around the player's spawn point, for testing.
			void SpawnTestEnemies(const PlayerPtr& player);

			MarkerPtr GetMarker(uint32_t id) const;

			PlayerPtr GetPlayer(int64_t id) const;
			PlayerPtr GetPlayerByIndex(uint8_t index) const;
			PlayerPtr AddPlayer(const SporeNet::UserPtr& user, uint8_t index);
			void RemovePlayer(int64_t id);
			const std::map<int64_t, PlayerPtr>& GetPlayers() const;
			// From now on nobody, or a bot, plays this player's heroes.
			void SetBot(const PlayerPtr& player, std::optional<BotBrain::Skill> skill);
			// Who may play here. GetPlayers has those who are in the level.
			MatchRoster& GetRoster() { return mRoster; }
			const MatchRoster& GetRoster() const { return mRoster; }

			uint32_t GetId() const;
			uint64_t GetTime() const;
			uint64_t GetTimeElapsed() const;
			uint64_t GetLevelTime() const;
			// What the client's clock shows: from the start of the level to the death of its boss.
			uint64_t GetCompletionTime() const;
			void StopLevelClock();
			ChainRun& GetRun();

			ObjectManager& GetObjectManager();
			const ObjectManager& GetObjectManager() const;

			ModifierSystem& GetModifiers();
			const ModifierSystem& GetModifiers() const;
			SquadOverdrive& GetSquadOverdrive();
			// The player's Overdrive command. False when the bar is not full or the hero cannot act.
			bool UseOverdrive(const PlayerPtr& player);
			ScriptTriggerVolumes* GetTriggerVolumes();
			bool IsHordeActive() const;

			// A hit that landed, for the scripts that react to damage.
			void ReportDamage(const DamageReport& hit);
			void ReportNearbyDamage(const DamageReport& hit);
			void ReportHeal(uint32_t target, uint32_t healer, float amount);
			float GetRecentDamage(uint32_t victim, float cap, float seconds) const;
			void ReportDodge(uint32_t victim, uint32_t attacker);
			// Whoever is hurt by someone, or dodges them, hates them or whom they act for.
			void AngerVictim(uint32_t victimId, uint32_t attackerId, float amount) const;
			void ReportUsedAbility(uint32_t agent, uint32_t descriptors);
			// A cast is about to run: UsedAbility, then StartedNewAction for an ability that needs its agent.
			void ReportCastStarted(uint32_t agent, const Ability& ability);
			// Bots see an attack coming, as a person does. Told once its script runs.
			void ShowBotsAttack(const Object& attacker, const ObjectPtr& target, const glm::vec3& place, const Ability& ability, int32_t rank);
			// An event a script sends (nAbility.SendAbilityEvent), to the agent's casts and modifiers.
			void SendAbilityEvent(uint32_t agent, const AbilityEvent& event);
			// What raises the action events (StartedNewAction, BreakRoot and the rest). Null outside a world.
			ActionEvents* GetActionEvents();

			// Starts the always-on modifier the object's class names, if it has one.
			// Not on a parked hero: only the deployed one has its passive (Soul Link borrows the
			// parked ones' passives, which only makes sense if they are off).
			void StartPassive(const ObjectPtr& object);

			Lua& GetLua();
			const Lua& GetLua() const;

			DevCheats& GetCheats() { return mCheats; }
			const DevCheats& GetCheats() const { return mCheats; }

			auto& GetServer() { return *mServer; }
			const auto& GetServer() const { return *mServer; }

			auto& GetChainData() { return mChainData; }
			const auto& GetChainData() const { return mChainData; }
			bool IsTutorial() const { return mChainData.GetLevelIndex() == Campaign::tutorial; }
			Blaze::GameType GetGameType() const;

			auto& GetStateData() { return mStateData; }
			const auto& GetStateData() const { return mStateData; }

			auto& GetCashOutData() { return mCashOutData; }
			const auto& GetCashOutData() const { return mCashOutData; }

			// Where the level listens, for the client to be told.
			uint16_t GetPort() const { return mPort ? mPort->Get() : 0; }

			auto& GetInfo() { return mData; }
			const auto& GetInfo() const { return mData; }

			auto& GetObjectives() { return mObjectives; }
			const auto& GetObjectives() const { return mObjectives; }

			void AddServerTask(std::function<void(void)> task);
			void AddClientTask(uint8_t id, RakNet::PacketID packet);

			// Events
			void OnObjectCreate(const ObjectPtr& object);
			void OnObjectDestroy(const ObjectPtr& object);
			void OnObjectDeath(const ObjectPtr& object);

			// The living heroes on the field, as triggers ask for them.
			std::vector<LevelTrigger::Visitor> GetHeroVisitors() const;
			OrbDrops& GetOrbDrops();
			LevelEncounters& GetEncounters();
			EnemySpawner& GetEnemySpawner();
			const EnemySpawner& GetEnemySpawner() const;
			const MissionStats& GetMissionStats() const { return mMissionStats; }
			// Adds what the players did since the last time to their own statistics. Saved with the player's next save.
			void KeepPlayerStats();
			void ReportFoundDNA(const Player& player, uint32_t amount);
			Experience& GetExperience();
			// Its death animation, by the hit that killed it.
			void ShowDeath(const ObjectPtr& object);
			void ShowHitReaction(const DamageReport& hit);
			// Of the people: a bot goes on for nobody.
			bool IsAnyHeroAlive() const;
			void FailMission();

			// Everybody has loaded the level: it is filled, and their heroes with it.
			void OnPartyStart();
			void BringInHeroes();
			// Takes a player's heroes out of the level, and tells the others.
			void OnPlayerLeft(int64_t id);
			// As that, but in the middle of a level their place and their record are kept.
			void OnConnectionLost(int64_t id);
			// Who was kept may come back until the level is over. Null for anybody else.
			PlayerPtr GetAbsentPlayer(int64_t id) const;
			// Their client has loaded the level: it is told of all there is, and the hero lands beside a friend.
			void BringBack(const RakNet::ClientPtr& client);
			// The level is over, and nobody comes back into it.
			void ForgetAbsentPlayers();

			uint32_t AddTask(uint32_t delay, std::function<void(uint32_t)> task);
			void CancelTask(uint32_t id);

			// Network safe functions
			bool ServerUpdate() const;
			bool Update();

			// A player's own walk (the client already moves its hero), or a move the server gives,
			// such as a script's charge, which the client must be told to make.
			enum class MoveOrigin { Server, Player };
			void MoveObject(const ObjectPtr& object, const Locomotion& locomotionData, MoveOrigin origin = MoveOrigin::Server);
			// Tells the clients the next corner (the partial goal) of an object's walk.
			void SendWalkCorner(const ObjectPtr& object);
			// The other games hold a hero where its own game says it stopped, instead of walking it on.
			void SendHeroPlace(const ObjectPtr& hero);
			// Whether that game moves the object by itself. It has to be told of everything else.
			static bool IsOwnHero(const RakNet::ClientPtr& client, const Object& object);
			// Where creatures can stand and walk in this level.
			const Navigation& GetNavigation() const;
			const LevelGeometry& GetGeometry() const;
			// Puts an object in the way of walks while its collision is on, if it is one that blocks them.
			void UpdateObstacle(const Object& object);
			// Breaks its roots, stops it and puts it there.
			void TeleportObject(const ObjectPtr& object, const glm::vec3& position);
			void SendTeleport(const ObjectPtr& object);
			// Where an object is and which way it faces, for a client whose own walk may have gone astray.
			void SendPlace(const ObjectPtr& object);
			// The hero's cast of the object's own ability, when it can be used.
			void UpdateInteractionWalks();
			// How much nearer the caster has to come, or less than 0 within range.
			float GetWayToRange(const Object& caster, const Object& target, const RakNet::CombatData& cast) const;
			std::optional<RakNet::CombatData> MakeInteraction(const PlayerPtr& player, uint32_t objectId) const;
			// The boss's health bar and the calls on the screen.
			void SendMissionResults();
			// The tutorial has no results: the client fades out with the experience it is told, and leaves the game.
			void SendTutorialEnd();
			void SendDirectorState(const RakNet::cAIDirector& director);
			// While an object's moves are held, MoveObject still updates the server's state for it
			// but sends the clients nothing. For a move that another replaces in the same tick: a
			// stop sent before a walk teleported the pet to the server's guess of where it was.
			void HoldMoves(uint32_t objectId);
			void ReleaseMoves(uint32_t objectId);
			// Every client plays the jump from these values (ObjectJump).
			// The packet's second vector is where the object faces during the jump (client 0xa15240
			// stores it at loco+0x1c4), not where it goes; the destination says that.
			void SendObjectJump(const ObjectPtr& object, const JumpArc& arc, const glm::vec3& facing, float speed, float minHeight, float maxHeight, float rangeToHitMaxHeight);

			// Abilities / Combat / Etc
			// The answer to a hero's cast: whether it runs, and the cooldown the reply shows.
			// An ability with no script costs nothing and shows unscriptedCooldownMs.
			// readyInMs: refused only until the cast before it ends, which is its cooldown or its unpaid swing. The
			// latter ends at its hit, so it says 0.
			struct CastAnswer {
				bool allowed = false;
				uint32_t cooldownMs = 0;
				uint32_t holdMs = 0; // The hero is busy with it for so long
				std::optional<uint32_t> readyInMs {};
			};
			CastAnswer PayForCast(const ObjectPtr& object, uint32_t abilityId, int32_t rank, uint32_t unscriptedCooldownMs);

			// What PayForCast would allow now, without paying or tracing.
			bool IsCastReady(const ObjectPtr& object, uint32_t abilityId, int32_t rank) const;

			// Milliseconds until the hero's cast lets it do something else, 0 when it is free.
			uint32_t GetHoldLeft(const Object& hero) const;

			// Whether a hero's cast waits for the client to walk the hero into range (CastPursuit).
			// Asked before PayForCast: a waiting cast costs nothing. Gives the retry on arrival its target back.
			// Never while the hero is busy: PayForCast then refuses the cast, or has it wait and be asked about again.
			bool PursueBeforeCast(const ObjectPtr& object, RakNet::CombatData& combatData);

			// Trace lines for tools/ingame/probe.py: an object's footprint after its SPAWN line, and the
			// range and server gap (edge to edge) of a targeted cast as it is decided.
			void TraceNotice(const ObjectPtr& object, const ObjectPtr& target, uint32_t abilityId, bool alerted) const;
			void TraceFootprint(const ObjectPtr& object) const;
			void TraceReach(const ObjectPtr& caster, const ObjectPtr& target, uint32_t abilityId, float range) const;

			// Runs the ability's script. PayForCast decides first whether it may.
			bool UseAbility(const ObjectPtr& object, const RakNet::CombatData& combatData);
			// Turns a player's hero toward what it casts at (see UseAbility).
			void FaceCast(const ObjectPtr& caster, const ObjectPtr& target, const glm::vec3& cursor);
			void WeaponAttack(const ObjectPtr& attacker, uint32_t targetId, uint32_t abilityId, const std::tuple<float, float>& damageRange);
			// The player's hero leaves, then the other comes. SwapCharacter puts them in place at once.
			void SwitchHero(const PlayerPtr& player, uint32_t creatureIndex);
			void SwapCharacter(const PlayerPtr& player, uint32_t creatureIndex);
			Interaction InteractWithObject(const PlayerPtr& player, uint32_t objectId);
			// The same as the player orders it: from too far off the hero walks there first.
			Interaction WalkToInteract(const PlayerPtr& player, uint32_t objectId);
			void ForgetInteraction(uint32_t heroId);
			// Ends whatever the hero is casting.
			void CancelAction(const PlayerPtr& player, const ObjectPtr& object);
			// The player let go of the attack button: that ends a channelled cast, and leaves any other to finish.
			void LetGoOfAttack(const PlayerPtr& player, const ObjectPtr& object);

			// Loot
			// types are DropType bits. The finder is the hero whose luck counts, or null.
			void DropLoot(const ObjectPtr& source, const ObjectPtr& finder, uint32_t types);
			RewardDrops& GetRewardDrops();
			CrystalEffects& GetCrystalEffects();
			void SendClientEvent(const ClientEvent& event) const;
			void SendCatalystPickup(const Player& player, uint32_t slot, const Catalyst& catalyst) const;

			//
			// The player pressed "Return to ship".
			GravityFields& GetGravityFields();
			HeroRecall& GetHeroRecall() { return *mHeroRecall; }
			void SendGravityField(uint32_t object, const GravityField& field) const;
			void SendExternalForce(const ObjectPtr& object) const;
			// The players' cameras look at this place for as long, and nobody can act.
			void StartCinematic(float seconds, const glm::vec3& focus, float radius) const;
			// Tells a player something in the chat.
			void Say(int64_t userId, const std::string& text) const;
			void LeaveMission(const PlayerPtr& player);
			void CollectRewards(const PlayerPtr& player);
			MissionEnd& GetMissionEnd();

			// Server stuff
			void AddEffect();

			bool SendObjectCreate(const ObjectPtr& object);
			void SendFlight(const ObjectPtr& object);

			// A creature a script asks for (nObjectManager.CreateCreature), shown to every client.
			ObjectPtr SpawnCreature(uint32_t nounId, const glm::vec3& position, const glm::quat& orientation);
			void SendPendingCreates();
			bool IsAwaitingCreate(uint32_t objectId) const;
			void SendObjectDelete(const ObjectPtr& object);
			void SendObjectDelete(const std::vector<ObjectPtr>& objects);
			void SendObjectUpdate(const ObjectPtr& object);
			void SendAnimationState(const ObjectPtr& object, uint32_t state, bool overlay = false, float scale = 1.f);
			void SendObjectGfxState(const ObjectPtr& object, uint32_t state);
			void SendServerEvent(const ServerEventBase& serverEvent);

			// An effect on an object the client has not been sent yet waits for its create.
			void SendServerEvent(const ServerEvent& serverEvent);
			void SendServerEvent(const PlayerPtr& player, const ServerEventBase& serverEvent);
			void SendCombatEvent(const CombatEvent& combatEvent);
			void SendCooldownUpdate(const ObjectPtr& object, uint32_t id, uint64_t start, uint32_t duration);
			void SendModifierCreated(const ObjectPtr& object, const ModifierInstance& modifier);
			void SendModifierUpdated(const ObjectPtr& object, const ModifierInstance& modifier, bool restarted);
			void SendModifierDeleted(const ObjectPtr& object, uint32_t id);
			void SendLabsPlayerUpdate(const PlayerPtr& player);

		private:
			// Objectives
			void StartObjectives();
			void PlaceAtStart(const Player& player);
			// What a hero has summoned goes with it.
			void EndSummons(const Object& hero);
			bool HasWhatItNeeds(const std::string& objective) const;
			void ReportObjectiveDeath(const Object& victim);
			void SendObjectiveUpdate(const ObjectiveUpdate& update) const;
			void SendObjectiveAdd(const ObjectiveRecord& added) const;
			// The last level that each of the players has finished.
			uint32_t GetSharedProgress() const;
			void ShowWorld(const RakNet::ClientPtr& client);
			void RememberEffect(const ServerEvent& serverEvent);
			void TellOthers(int64_t id, ClientEventID message);
			void PlaceBesideFriend(const Player& player);

		private:
			void DestroyWorld();

		private:
			std::optional<LevelPorts::Lease> mPort; // Until it has stopped
			std::unique_ptr<RakNet::Server> mServer;
			std::unique_ptr<ObjectManager> mObjectManager;
			std::unique_ptr<Lua> mLua;
			std::unique_ptr<ModifierSystem> mModifiers;
			std::unique_ptr<ScriptTriggerVolumes> mTriggerVolumes;
			std::unique_ptr<AbilityEventDelivery> mEventDelivery;
			std::unique_ptr<DamageEvents> mDamageEvents;
			std::unique_ptr<ActionEvents> mActionEvents;
			std::unique_ptr<SquadOverdrive> mSquadOverdrive;
			std::unique_ptr<FightWatch> mFightWatch;
			std::unique_ptr<EnemySpawner> mEnemySpawner;
			std::unique_ptr<LevelEncounters> mEncounters;
			std::unique_ptr<OrbDrops> mOrbDrops;
			std::unique_ptr<RewardDrops> mRewardDrops;
			std::unique_ptr<SelfCheck> mSelfCheck; // None without development commands
			std::unique_ptr<CrystalEffects> mCrystalEffects;
			std::unique_ptr<EnemyDrops> mEnemyDrops;
			std::unique_ptr<Experience> mExperience;
			Objectives mObjectives;
			std::unique_ptr<MissionEnd> mMissionEnd;
			AbsentPlayers mAbsentPlayers;
			// The effects that last, by their object and place there, for a client who comes later.
			std::map<std::pair<uint32_t, uint8_t>, ServerEvent> mLastingEffects;
			RakNet::cAIDirector mDirectorState; // As the clients were last told
			bool mIsFailed = false;
			std::unique_ptr<GravityFields> mGravityFields;
			std::unique_ptr<HeroRecall> mHeroRecall;
			std::unique_ptr<Newcomers> mNewcomers;
			std::map<int64_t, Bot> mBots; // By the player whose heroes it plays
			MissionStats mMissionStats;
			uint64_t mStatsKeptAt = 0;
			bool mIsLevelCleared = false;
			RecentDamage mRecentDamage;
			CastPursuit mCastPursuit;
			InteractionWalk mInteractionWalk;
			InteractionUse mInteractionUse;
			DevCheats mCheats;

			std::unordered_map<uint32_t, MarkerPtr> mMarkers;
			std::map<int64_t, PlayerPtr> mPlayers;
			MatchRoster mRoster;

			std::set<uint32_t> mEvents;
			// Creatures a script made this step; sent once it has set their owner and team.
			std::vector<ObjectPtr> mPendingCreates;
			std::vector<ServerEvent> mEventsAwaitingCreate;

			struct WaitingAnimation {
				ObjectPtr object;
				uint32_t state;
				uint64_t timestamp;
				bool overlay;
				float scale;
			};
			std::vector<WaitingAnimation> mAnimationsAwaitingCreate;
			// Objects whose moves are held (MoveHold); one entry per hold, so holds may nest.
			std::vector<uint32_t> mHeldMoves;

			std::vector<ObjectPtr> mObjects;
			std::vector<glm::vec3> mPlayerSpawnpoints;
			std::unique_ptr<ArenaMatch> mArena;

			RakNet::ChainVoteData mChainData {};
			RakNet::GameStateData mStateData {};

			CashOutData mCashOutData {};
			ChainRun mRun {};

			Blaze::ReplicatedGameData mData {};

			uint64_t mLevelStartTime = 0;
			std::optional<uint64_t> mLevelEndTime;
			std::optional<uint64_t> mHeroesArriveAt; // Until then the level is there without them
			uint64_t mGameTime = 0;
			uint64_t mGameTimeLua = 0;

			Level mLevel {};
			Navigation mNavigation {};
			LevelGeometry mGeometry {};

			bool mScriptsReady = false;
			bool mGameStarted = false;
			bool mLevelLoaded = false;

			friend class GameManager;
	};

	using InstancePtr = std::shared_ptr<Instance>;

	// Holds an object's moves for its lifetime (Instance::HoldMoves), and releases them even if a
	// script call in between fails. Every move made meanwhile goes unsent, not only a stop.
	class MoveHold {
		public:
			MoveHold(Instance& game, uint32_t objectId) : mGame(game), mObjectId(objectId) { mGame.HoldMoves(mObjectId); }
			~MoveHold() { mGame.ReleaseMoves(mObjectId); }
			MoveHold(const MoveHold&) = delete;
			MoveHold& operator=(const MoveHold&) = delete;

		private:
			Instance& mGame;
			uint32_t mObjectId;
	};
}

#endif
