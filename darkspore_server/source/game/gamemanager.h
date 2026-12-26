
#ifndef _GAME_GAME_MANAGER_HEADER
#define _GAME_GAME_MANAGER_HEADER

// Include
#include "instance.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <map>
#include <memory>

// RakNet
namespace RakNet {
	class PeerCloser;
	class Server;
}

// Game
namespace Game {
	// GameManager
	class GameManager {
		public:
			// Game
			// Null if as many levels run as the server has ports for, or none of the others can be opened.
			static InstancePtr CreateGame();
			// For checks that play without a client. No port is opened, so it does not matter who has them.
			static InstancePtr CreateOfflineGame();
			static void RemoveGame(uint32_t id);
			// Ends every game. For when the server closes, before what the games use is taken down.
			static void RemoveAllGames();

			static InstancePtr GetGame(uint32_t id);
			// False if it cannot run. Then its players have to be sent home.
			static bool StartGame(uint32_t id);
			// The one started last, or null.
			static InstancePtr GetNewestGame();
			// One that still waits for players (TEST_PARTY_SIZE), or null.
			static InstancePtr GetWaitingGame();

			// Closes the ports of ended levels.
			static RakNet::PeerCloser& GetPeerCloser();

			// Matchmaking
			static Matchmaking& StartMatchmaking();

		private:
			static InstancePtr CreateGame(const std::function<bool(uint16_t)>& canOpen);

			static std::map<uint32_t, InstancePtr> sGames;
			static std::map<std::string, Matchmaking> sMatchmaking;
	};
}

#endif
