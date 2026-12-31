
#ifndef _RAKNET_SERVER_HEADER
#define _RAKNET_SERVER_HEADER

// #define PACKET_LOGGING

// Include
#include "predefined.h"
#include "types.h"

#include "game/config.h"
#include "arenamessages.h"
#include "client.h"
#include "levelpeer.h"

#include "game/catalyst.h"
#include "game/interaction.h"
#include "game/modifiermanager.h"
#include "game/objectives.h"
#include "game/partysteps.h"

#include "blaze/types.h"

#ifdef PACKET_LOGGING
#	include <PacketLogger.h>
#endif

#define __BITSTREAM_NATIVE_END
#include <BitStream.h>

#include <cstdint>
#include <thread>
#include <mutex>
#include <optional>
#include <vector>
#include <map>
#include <array>
#include <queue>
#include <functional>
#include <string_view>

// RakNet
namespace RakNet {
	// Packet
	/*namespace PacketID {
		constexpr MessageID HelloPlayerRequest = 0x7F;
		constexpr MessageID HelloPlayer = 0x80;
		constexpr MessageID ReconnectPlayer = 0x81;
		constexpr MessageID Connected = 0x82;
		constexpr MessageID Goodbye = 0x83;
		constexpr MessageID PlayerJoined = 0x84;
		constexpr MessageID PartyMergeComplete = 0x85;
		constexpr MessageID PlayerDeparted = 0x86;
		constexpr MessageID VoteKickStarted = 0x87;
		constexpr MessageID PlayerStatusUpdate = 0x88;
		constexpr MessageID GameAborted = 0x89;
		constexpr MessageID GameState = 0x8A;
		constexpr MessageID DirectorState = 0x8B;
		constexpr MessageID ObjectCreate = 0x8C;
		constexpr MessageID ObjectUpdate = 0x8D;
		constexpr MessageID ObjectDelete = 0x8E;
		constexpr MessageID ObjectJump = 0x8F;
		constexpr MessageID ObjectTeleport = 0x90;
		constexpr MessageID ObjectPlayerMove = 0x91;
		constexpr MessageID ForcePhysicsUpdate = 0x92;
		constexpr MessageID PhysicsChanged = 0x93;
		constexpr MessageID LocomotionDataUpdate = 0x94;
		constexpr MessageID LocomotionDataUnreliableUpdate = 0x95;
		constexpr MessageID AttributeDataUpdate = 0x96;
		constexpr MessageID CombatantDataUpdate = 0x97;
		constexpr MessageID InteractableDataUpdate = 0x98;
		constexpr MessageID AgentBlackboardUpdate = 0x99;
		constexpr MessageID LootDataUpdate = 0x9A;
		constexpr MessageID ServerEvent = 0x9B;
		constexpr MessageID ActionCommandMsgs = 0x9C;
		constexpr MessageID PlayerDamage = 0x9E;
		constexpr MessageID LootSpawned = 0x9F;
		constexpr MessageID LootAcquired = 0xA0;
		constexpr MessageID LabsPlayerUpdate = 0xA1;
		constexpr MessageID ModifierCreated = 0xA2;
		constexpr MessageID ModifierUpdated = 0xA3;
		constexpr MessageID ModifierDeleted = 0xA4;
		constexpr MessageID SetAnimationState = 0xA5;
		constexpr MessageID SetObjectGfxState = 0xA6;
		constexpr MessageID PlayerCharacterDeploy = 0xA7;
		constexpr MessageID ActionCommandResponse = 0xA8;
		constexpr MessageID ChainVoteMsgs = 0xA9;
		constexpr MessageID ChainLevelResultsMsgs = 0xAA;
		constexpr MessageID ChainCashOutMsgs = 0xAB;
		constexpr MessageID ChainPlayerMsgs = 0xAC;
		constexpr MessageID ChainGameMsgs = 0xAD;
		constexpr MessageID ChainGameOverMsgs = 0xAE;
		constexpr MessageID QuickGameMsgs = 0xAF;
		constexpr MessageID GamePrepareForStart = 0xB0;
		constexpr MessageID GameStart = 0xB1;
		constexpr MessageID CheatMessageDontUseInReleaseButDontChangeTheIndexOfTheMessagesBelowInCaseWeAreRunningOnADevServer = 0xB2;
		constexpr MessageID ArenaPlayerMsgs = 0xB3;
		constexpr MessageID ArenaLobbyMsgs = 0xB4;
		constexpr MessageID ArenaGameMsgs = 0xB5;
		constexpr MessageID ArenaResultsMsgs = 0xB6;
		constexpr MessageID ObjectivesInitForLevel = 0xB7;
		constexpr MessageID ObjectiveUpdated = 0xB8;
		constexpr MessageID ObjectivesComplete = 0xB9;
		constexpr MessageID CombatEvent = 0xBA;
		constexpr MessageID JuggernautPlayerMsgs = 0xBB;
		constexpr MessageID JuggernautLobbyMsgs = 0xBC;
		constexpr MessageID JuggernautGameMsgs = 0xBD;
		constexpr MessageID JuggernautResultsMsgs = 0xBE;
		constexpr MessageID ReloadLevel = 0xBF;
		constexpr MessageID GravityForceUpdate = 0xC0;
		constexpr MessageID CooldownUpdate = 0xC1;
		constexpr MessageID CrystalDragMessage = 0xC2;
		constexpr MessageID CrystalMessage = 0xC3;
		constexpr MessageID KillRacePlayerMsgs = 0xC4;
		constexpr MessageID KillRaceLobbyMsgs = 0xC5;
		constexpr MessageID KillRaceGameMsgs = 0xC6;
		constexpr MessageID KillRaceResultsMsgs = 0xC7;
		constexpr MessageID TutorialGameMsgs = 0xC8;
		constexpr MessageID CinematicMsgs = 0xC9;
		constexpr MessageID ObjectiveAdd = 0xCA;
		constexpr MessageID LootDropMessage = 0xCB;
		constexpr MessageID DebugPing = 0xCC;
	}*/

	//
	struct CrystalData {
		uint32_t slot = 0;
		uint32_t unk = 0;
		uint32_t color = 0;
		uint32_t level = 0;
	};

	// Server
	class Server {
		public:
			Server(Game::Instance& game);
			~Server();

			// The next page of a PvP match, for everybody.
			void SendToArenaLobby();
			void SendToArenaResults();

			// False if the port cannot be opened. Then nothing runs.
			bool start(const std::string& address, uint16_t port);
			// Ends the level's loop, and hands over its connections to be closed. Nothing if it never ran.
			PeerPtr stop();
			bool is_running();
			// For the thread that starts it.
			bool HasStarted() const { return mThread.joinable(); }

			void run_one();
			// As if the only player of an offline match had sent it (PacketCheck).
			void ReceiveOffline(std::span<uint8_t> bytes);

			void add_task(std::function<void(void)> task);
			void add_client_task(uint8_t id, PacketID packet);

			Game::Instance& GetGame();

			// Their heroes are gone already.
			void OnPlayerLeft(const Game::PlayerPtr& player);
			// Closes the connection of a player who is not in the level.
			void Dismiss(int64_t userId);

			// Every client in the level answers once it has read all that was sent before.
			void AskForReaders();
			bool IsWaitingForReaders() const;

		private:
			void Take(Packet* packet);
			void ParseRakNetPackets(Packet* packet, uint8_t packetType);
			void ParseSporeNetPackets(Packet* packet, uint8_t packetType);

			ClientPtr AddClient(Packet* packet);
			void RemoveClient(Packet* packet);
			// Those who connected, and do not say who they are.
			void DismissStrangers();
			void Disconnect(const ClientPtr& client);
			ClientPtr GetClient(Packet* packet) const;
			ClientPtr GetClient(uint8_t id) const;

			const auto& GetClients() const { return mClients; }

			void Send(BitStream& stream, const ClientPtr& client);

			// Connects one client with no network and reports what would be sent to it, for checks.
			using PacketObserver = std::function<void(std::string_view)>;
			void ConnectOffline(const SporeNet::UserPtr& user, PacketObserver observer);
			void SendBroadcast(BitStream& stream);
			
			// RakNet
			void OnNewIncomingConnection(Packet* packet);

			// SporeNet
			void OnHelloPlayerRequest(const ClientPtr& client);
			void WelcomeBack(const ClientPtr& client, const Game::PlayerPtr& player);
			void DescribeParty(const ClientPtr& client);
			void StartReturning(const ClientPtr& client);
			bool IsReturning(const ClientPtr& client) const;
			void OnPlayerStatusUpdate(const ClientPtr& client);
			void OnActionCommandMsgs(const ClientPtr& client);
			void UseCharacterAbility(const ClientPtr& client, const Game::ObjectPtr& object, const ActionCommandData& command, uint64_t expiresAt = 0);
			// A player orders its hero to use an obelisk or a switch, or to take an item.
			void OrderInteraction(const ClientPtr& client, const ActionCommandData& command, uint32_t objectId);
			void AnswerInteraction(const ClientPtr& client, uint8_t sequence, uint32_t heroId, const Game::Interaction& interaction);
			// The hero's walk to an object is over: the client gets the last answer to that order.
			void EndInteractionWalk(const Game::Player& player, uint32_t heroId, const Game::Interaction& interaction);
			void UseSquadAbility(const ClientPtr& client, const Game::ObjectPtr& object, const ActionCommandData& command, uint64_t expiresAt = 0);
			// Answers a cast that was refused (Instance::CastAnswer): it waits for its turn, or the client is told no.
			void AnswerRefusedCast(const ClientPtr& client, const ActionCommandData& command, std::optional<uint32_t> readyInMs, uint64_t expiresAt);
			void RejectPendingCast(const ClientPtr& client);
			void UpdatePendingCasts();
			// Tells the client to walk its hero there first, and again for a moment (PursuitReminder).
			void OrderPursuit(const ClientPtr& client, uint8_t sequence, uint32_t objectId);
			void UpdatePursuitReminders();
			void OnChainPlayerMsgs(const ClientPtr& client);
			void OnArenaPlayerMsgs(const ClientPtr& client);
			void OnCrystalDragMessage(const ClientPtr& client);
			void OnLootDropMessage(const ClientPtr& client);
			void OnDebugPing(const ClientPtr& client);

			void ChooseSquad(const ClientPtr& client, uint32_t squadId);

			// A player is ready to go on. The match does once everybody is (PartySteps).
			void ReachStep(const ClientPtr& client, Game::PartySteps::Step step);
			void TakeSteps();
			// The places of those who play themselves, one bit each.
			uint8_t GetPeople() const;
			// Bots have no connection that would bring them in.
			void SeatBots();
			// They do each step once one of the people has: so nobody has less time for it because of them, and they decide
			// nothing, as whether the party flies on.
			void LetBotsFollow();
			void MergeParty();
			// The match ends for all, each with their own ship.
			void SendEverybodyHome();
			// Everybody brings the squad that is chosen on the ship.
			void TellSquads();
			// How long a silent connection is waited for: with others in the match, not for ever.
			void SetPatience();
			// Goes on without those who keep the others waiting for too long.
			void LeaveLateBehind();
			void PrepareLevel();
			void StartLevel();
			void EnterLevel();

			// Packet commands
			void SendHelloPlayer(const ClientPtr& client);
			void SendReconnectPlayer(const ClientPtr& client, GameState gameState);
			void SendConnected(const ClientPtr& client);
			void SendPlayerJoined(const ClientPtr& client, uint8_t place);
			void SendPlayerDeparted(const ClientPtr& client, uint8_t place);
			void SendPlayerStatusUpdate(const ClientPtr& client, uint8_t playerState);
			void SendGameState(const ClientPtr& client, const GameStateData& data);
			void SendGameState();
			void SendPlayerCharacterDeploy(const ClientPtr& client, const Game::PlayerPtr& player, uint32_t creatureIndex);
			void SendLabsPlayerUpdate(const ClientPtr& client, const Game::PlayerPtr& player);
			// All there is to know of a player, for this client alone.
			void DescribePlayer(const ClientPtr& client, const Game::PlayerPtr& player);

			void SendObjectCreate(const ClientPtr& client, const Game::ObjectPtr& object, Game::Extent extent = Game::Extent::Changes);
			void SendObjectUpdate(const ClientPtr& client, const Game::ObjectPtr& object);
			void SendObjectDelete(const ClientPtr& client, const Game::ObjectPtr& object);
			void SendObjectDelete(const ClientPtr& client, const std::vector<Game::ObjectPtr>& objects);

			void SendActionCancel(const ClientPtr& client, uint8_t value, uint32_t otherValue);

			void SendActionCommandResponse(const ClientPtr& client, uint8_t type);
			// Answers a cast with "pursue": the client walks the hero to its target, then sends the cast again.
			void SendActionReject(const ClientPtr& client, uint8_t sequence, uint32_t objectId);
			void SendActionPursuit(const ClientPtr& client, uint8_t sequence, uint32_t objectId);
			void SendActionCommandResponse(const ClientPtr& client, const AbilityCommandResponse& data, uint8_t sequence);
			void SendObjectJump(
				const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& destination, const glm::vec3& direction,
				float speed, float minJumpHeight, float maxJumpHeight, float rangeToHitMaxJumpHeight
			);
			void SendObjectTeleport(const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& position, const glm::quat& orientation);
			void SendObjectPlayerMove(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData);
			void SendForcePhysicsUpdate(const ClientPtr& client, const Game::ObjectPtr& object);
			void SendPhysicsChanged(const ClientPtr& client, const Game::ObjectPtr& object, bool hasCollision);
			void SendLocomotionDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData);
			// A move the server gives an object, sent so that the player's own hero takes it too
			// (the client drops ObjectPlayerMove for the local hero, 0x5393d0).
			void SendLocomotionMove(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData);
			void SendLocomotionDataUnreliableUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& position);
			void SendAttributeDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Attributes& attributes,
				Game::Extent extent = Game::Extent::Changes);
			void SendCombatantDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::CombatantData& combatantData);
			void SendInteractableDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::InteractableData& interactableData);
			void SendAgentBlackboardUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::AgentBlackboard& agentBlackboard);
			void SendLootDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::LootData& lootData);
			void SendCooldownUpdate(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t id, uint64_t start, uint32_t duration);
			void SendServerEvent(const ClientPtr& client, const Game::ServerEventBase& serverEvent);
			void SendActionCommandMessages(const ClientPtr& client, const Game::PlayerPtr& player);
			void SendCombatEvent(const ClientPtr& client, const Game::CombatEvent& combatEvent);
			void SendModifierCreated(const ClientPtr& client, const Game::ObjectPtr& object, const Game::ModifierInstance& modifier);
			void SendModifierUpdated(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t modifierId, uint64_t timestamp, uint32_t stackCount, bool bind);
			void SendModifierDeleted(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t modifierId);
			void SendAnimationState(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t state, uint64_t timestamp, bool overlay, float scale);
			void SendObjectGfxState(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t state, uint64_t timestamp);
			void SendGamePrepareForStart(const ClientPtr& client);
			void SendGameStart(const ClientPtr& client);
			void SendArena(const ClientPtr& client, PacketID message, const ArenaMessages::Body& body);
			void SendArenaLobby(const ClientPtr& client);
			bool IsPartyGoingHome() const;
			void SendChainVoteMessages(const ClientPtr& client, uint8_t value);
			void ShowMissionResults(const ClientPtr& client);
			void SendChainCashOutMessages(const ClientPtr& client);
			void SendObjectivesInitForLevel(const ClientPtr& client);
			void SendObjectiveAdd(const ClientPtr& client, const Game::ObjectiveRecord& added);
			void SendObjectiveUpdate(const ClientPtr& client, const Game::ObjectiveUpdate& update);
			void SendObjectivesComplete(const ClientPtr& client);
			void SendDirectorState(const ClientPtr& client, const cAIDirector& director);
			void SendPartyMergeComplete(const ClientPtr& client);
			void SendReloadLevel(const ClientPtr& client);
			void SendCrystalMessage(const ClientPtr& client, uint8_t moveType, uint32_t slot, uint32_t newSlot, const Game::Catalyst& catalyst);

			void SendQuickGame(const ClientPtr& client);
			void SendChainGame(const ClientPtr& client, uint8_t state);
			void SendJuggernautGame(const ClientPtr& client);
			void SendKillRaceGame(const ClientPtr& client);
			void SendCinematic(const ClientPtr& client, float seconds, const glm::vec3& focus, float radius);
			void SendGravityForce(const ClientPtr& client, uint32_t object, const GravityForce& force);
			void SendExternalForce(const ClientPtr& client, const Game::ObjectPtr& object);
			void SendTutorialComplete(const ClientPtr& client, uint32_t experience);

			void SendDebugPing(const ClientPtr& client);

			void SendTestPacket(const ClientPtr& client, MessageID id, const std::vector<uint8_t>& data);

		private:
			void WriteObjectives(BitStream& stream, bool isLevelOver) const;
			static void WriteObjective(BitStream& stream, const Game::ObjectiveRecord& record);

			Game::Instance& mGame;

			std::map<SystemAddress, ClientPtr> mClients;
			// Connected, but have not shown yet that they belong here. They are told nothing of the match.
			std::map<SystemAddress, ClientPtr> mStrangers;
			// Come back to a running level and still load it. What is sent to all is not for them yet: they would hear of
			// objects that they do not have.
			std::map<SystemAddress, ClientPtr> mReturning;
			PacketObserver mPacketObserver;
			Game::PartySteps mPartySteps;
			bool mIsOver = false; // Nobody is waited for any more

			// Thread
			std::thread mThread;
			// A line for each packet, some 5 MB in an hour of play (LOG_PACKETS).
			const bool mLogsPackets = Game::Config::GetBool(Game::CONFIG_LOG_PACKETS);
			std::mutex mMutex;

			// Task queue
			std::queue<std::function<void(void)>> mTasks;
			std::mutex mTaskMutex;

			// Misc
#ifdef PACKET_LOGGING
			PacketLogger mLogger;
#endif

			BitStream mInStream;

			PeerPtr mSelf;

			bool mRunning = true;

			friend class Game::Instance;
	};
}

#endif
