
#ifndef _BLAZE_COMPONENT_GAMEMANAGER_HEADER
#define _BLAZE_COMPONENT_GAMEMANAGER_HEADER

// Include
#include "predefined.h"
#include "blaze/component.h"
#include "blaze/functions.h"

#include <functional>
#include <vector>

// Blaze
namespace Blaze {
	struct Party;

	// GameManagerComponent
	class GameManagerComponent : public Component {
		public:
			enum : uint16_t { Id = 0x04 };

			uint16_t GetId() const override;

			std::string_view GetName() const override;
			std::string_view GetReplyPacketName(uint16_t command) const override;
			std::string_view GetNotificationPacketName(uint16_t command) const override;

			bool ParsePacket(Request& request) override;

		public:
			// Notifications
			static void NotifyMatchmakingFailed(Request& request, uint32_t id, MatchmakingResult result);
			static void NotifyMatchmakingAsyncStatus(Request& request, uint32_t id);
			static void NotifyGameCreated(Request& request, uint32_t gameId);
			static void NotifyGameRemoved(Request& request, uint32_t gameId, DestroyGameReason reason);
			// For a player who is in the match because the leader of their party started it.
			static void TellGameSetup(int64_t userId, const ReplicatedGameData& gameData, const std::vector<ReplicatedGamePlayer>& gamePlayers, uint32_t partyId);
			static void NotifyGameSetup(Request& request, ReplicatedGameData& gameData, std::vector<ReplicatedGamePlayer>& gamePlayers, DatalessSetup setup = DatalessSetup::CreateGame);
			static void NotifyPlayerJoining(Request& request, const ReplicatedGamePlayer& gamePlayer);
			static void NotifyPlayerJoinCompleted(Request& request, uint32_t gameId, uint32_t personaId);
			static void NotifyPlayerRemoved(Request& request, uint32_t gameId, uint32_t personaId, PlayerRemovedReason reason, const std::vector<int64_t>& others = {});
			// From anywhere, not as part of an answer.
			static void TellPlayerRemoved(const std::vector<int64_t>& users, uint32_t gameId, int64_t personaId, PlayerRemovedReason reason);
			static void WritePlayerRemoved(TDF::Packet& packet, uint32_t gameId, int64_t personaId, PlayerRemovedReason reason);
			static void NotifyPlatformHostInitialized(Request& request, uint64_t gameId);
			static void NotifyGameStateChange(Request& request, uint64_t gameId, GameState gameState);
			// From anywhere, not as part of an answer.
			static void NotifyGameStateChange(int64_t userId, uint64_t gameId, GameState gameState);
			// Takes the player out of the match they were in, and tells the others there.
			static void OnConnectionLost(const SporeNet::User& user);
			// The match no longer hears the player's game, which does not notice that itself as long as they stay signed in: it
			// stood in the level for half an hour. Signed out, it says that the connection is lost, and offers to connect again.
			static void SignOutLost(int64_t userId, uint32_t gameId);
			// The match goes on without them, or is over: their place is no longer kept, and their game returns to the ship if it is
			// in the match or still loading it. For any thread.
			static void SendHome(int64_t userId, uint32_t gameId);
			static void NotifyGameReset(Request& request, ReplicatedGameData& gameData);
			static void NotifyGameSessionUpdated(Request& request, uint32_t gameId);
			static void NotifyGamePlayerStateChange(Request& request, uint32_t gameId, uint32_t personaId, PlayerState playerState);
			static void NotifyCreateDynamicDedicatedServerGame(Request& request, GameManager::CreateGameRequest& gameData);

		private:
			// Responses
			static void WriteCreateGame(TDF::Packet& packet, uint32_t gameId);
			static void WriteJoinGame(TDF::Packet& packet, uint32_t gameId);
			static void WriteStartMatchmaking(TDF::Packet& packet, uint32_t id);
			static void WriteCancelMatchmaking(TDF::Packet& packet, uint32_t id);

			// Requests
			static void CreateGame(Request& request);
			static void DestroyGame(Request& request);
			static void SetPlayerAttributes(Request& request);
			static void JoinGame(Request& request);
			static void RemovePlayer(Request& request);
			// Takes a player out of a match, which ends with its last one.
			static void LeaveGame(int64_t userId, uint32_t gameId);
			// Brings the asking player into a match, and tells everybody in it.
			static void Join(Request& request, const Game::InstancePtr& game);
			// The others of the leader's party get places in it too. Who came.
			static std::vector<int64_t> TakeAlong(const Party& party, const Game::InstancePtr& game);
			// The match as a player is told of it who did not open it: at the address where they reach the server. The leader's
			// game names its own, which is nobody else's business, and often no more than 127.0.0.1.
			static ReplicatedGameData DescribeTo(int64_t userId, const ReplicatedGameData& gameInfo);
			static ReplicatedGamePlayer DescribePlayer(Request& request, const Game::Instance& game, const SporeNet::User& user);

			// Who else is in that match. Nobody, if the asking player is not in it.
			static std::vector<int64_t> GetOthers(const Request& request, uint32_t gameId);
			static void NotifyUsers(const std::vector<int64_t>& users, uint16_t command, const std::function<void(TDF::Packet&)>& write);
			static void StartMatchmaking(Request& request);
			static void CancelMatchmaking(Request& request);
			static void FinalizeGameCreation(Request& request);
			static void ResetDedicatedServer(Request& request);
			static void UpdateMeshConnection(Request& request);
			// No client of theirs says so.
			static void TellBotsConnected(int64_t userId, uint32_t gameId);
	};
}

#endif
