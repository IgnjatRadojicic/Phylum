
#ifndef _BLAZE_ONLINECLIENTS_HEADER
#define _BLAZE_ONLINECLIENTS_HEADER

// Include
#include "functions.h"

#include <cstdint>
#include <functional>
#include <set>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// Blaze
namespace Blaze {
	class Client;

	// OnlineClients
	// The connections of the players who are logged in, so that a running game can tell a player something
	// without being asked. Clients live and write on the network's thread only; a game calls from its own.
	class OnlineClients {
		public:
			static OnlineClients& Instance();

			void Add(int64_t userId, Client& client);
			void Remove(const Client& client);
			// Whether this is the connection its player uses now.
			bool IsOnline(const Client& client);
			bool IsOnline(int64_t userId);
			// Where the player is signed in from. Nothing for one who is not there.
			std::optional<std::string> GetAddress(int64_t userId);

			std::optional<uint32_t> GetServerAddress(int64_t userId);

			std::vector<int64_t> GetUsers();

			// Whether this is the first time since the player signed in. They come back to the ships' room after each level.
			bool Greet(int64_t userId);

			// Nothing for a player who is not there.
			void Notify(int64_t userId, std::shared_ptr<const TDF::Packet> packet, uint16_t component, uint16_t command);
			// On the network's thread. Nothing for a player who is not there.
			void Run(int64_t userId, std::function<void()> work);

			// Only on the network's thread. Nothing for a player who is not there.
			void HangUp(int64_t userId);

		private:
			Client* Find(int64_t userId);

		private:
			std::mutex mMutex;
			std::map<int64_t, Client*> mClients;
			std::set<int64_t> mGreeted;
	};
}

#endif
