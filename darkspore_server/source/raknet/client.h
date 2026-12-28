
#ifndef _RAKNET_CLIENT_HEADER
#define _RAKNET_CLIENT_HEADER

// Include
#include "lastcast.h"
#include "pingqueue.h"
#include "predefined.h"
#include "pursuitreminder.h"
#include "game/jumpwatch.h"
#include "types.h"

#include <RakPeerInterface.h>
#include <chrono>
#include <memory>
#include <optional>

enum class GameState : uint32_t {
	Invalid = 0xFFFFFFFF,
	Start = 0,

	Boot = Start,			// 0x00
	Login,					// 0x01
	Spaceship,				// 0x02
	Editor,					// 0x03
	LevelEditor,			// 0x04
	PreDungeon,				// 0x05
	Dungeon,				// 0x06
	Observer,				// 0x07
	Cinematic,				// 0x08
	Spectator,				// 0x09
	Replay,					// 0x0A
	ChainVoting,			// 0x0B
	ChainCashOut,			// 0x0C
	GameOver,				// 0x0D
	Quit,					// 0x0E
	ArenaLobby,				// 0x0F
	ArenaRoundResults,		// 0x10
	JuggernautLobby,		// 0x11
	JuggernautResults,		// 0x12
	KillRaceLobby,			// 0x13
	KillRaceResults,		// 0x14

	Count					// 0x15
};

// RakNet
namespace RakNet {
	// A cast the client asked for a moment too early: a held button asks again before its swing ends, and an
	// ability may be pressed in its last second of cooldown. It waits and is answered when the hero is free.
	struct PendingCast {
		ActionCommandData command {};
		uint64_t expiresAt = 0;
	};

	class Client {
		public:
			Client(Server& server, const SystemAddress& systemAddress);

			uint8_t GetId() const;

			const Game::PlayerPtr& GetPlayer() const;

			GameStateData& GetGameStateData();
			const GameStateData& GetGameStateData() const;

			GameState GetGameState() const;
			bool SetGameState(GameState newState);

			SporeNet::UserPtr GetUser() const;
			void SetUser(const SporeNet::UserPtr& user);
			// Played by the server: nobody is there to read what is sent.
			bool IsBot() const;
			// Of one who comes back to a level they were in.
			void TakeBack(const Game::PlayerPtr& player);

			const std::optional<PendingCast>& GetPendingCast() const;
			void SetPendingCast(std::optional<PendingCast> pending);

			LastCast& GetLastCast();
			PursuitReminder& GetPursuitReminder();
			Game::JumpWatch& GetJumpWatch() { return mJumpWatch; }

			// The number of the order to use something that the hero is still walking to: the client waits for its answer.
			void SetInteractionSequence(std::optional<uint8_t> sequence);
			std::optional<uint8_t> TakeInteractionSequence();
			PingQueue& GetPings();

			// Whether to answer its question for a PvP page. Each answer tells everybody everything, so not without end.
			bool TakePageQuestion();

		private:
			// Client To Server
			

		private:
			Server& mServer;

			SporeNet::UserPtr mUser;
			Game::PlayerPtr mPlayer;

			SystemAddress mSystemAddress;

			uint64_t mLastPing;
			uint64_t mConnectedAt = 0;

			uint8_t mId = 0xFF; // Its player's place in the match, once it has said who it is

			GameStateData mGameStateData;

			GameState mGameState = GameState::Invalid;

			uint32_t mSquadId = 0; // The one chosen for the next level
			std::optional<PendingCast> mPendingCast;
			LastCast mLastCast;
			PursuitReminder mPursuitReminder;
			Game::JumpWatch mJumpWatch;
			std::optional<uint8_t> mInteractionSequence;
			PingQueue mPings;
			std::optional<std::chrono::steady_clock::time_point> mPageAnsweredAt;

			friend class Server;
	};

	using ClientPtr = std::shared_ptr<Client>;
}

#endif
