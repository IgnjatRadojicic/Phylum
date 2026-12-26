
#ifndef _GAME_GAME_MANAGER_HEADER
#define _GAME_GAME_MANAGER_HEADER

// Include
#include "instance.h"

#include <cstdint>
#include <string>
#include <vector>
#include <map>
#include <memory>

// RakNet
namespace RakNet { class Server; }

// Game
namespace Game {
	// GameManager
	class GameManager {
		public:
			// Game
			// Null if as many levels run as the server has ports for.
			static InstancePtr CreateGame();
			static void RemoveGame(uint32_t id);
			// Ends every game. For when the server closes, before what the games use is taken down.
			static void RemoveAllGames();

			static InstancePtr GetGame(uint32_t id);
			static void StartGame(uint32_t id);
			// The one started last, or null.
			static InstancePtr GetNewestGame();
			// One that still waits for players (TEST_PARTY_SIZE), or null.
			static InstancePtr GetWaitingGame();

			// Matchmaking
			static Matchmaking& StartMatchmaking();

		private:
			static std::map<uint32_t, InstancePtr> sGames;
			static std::map<std::string, Matchmaking> sMatchmaking;
	};
}

#endif
