
#ifndef _RAKNET_LEVELPEER_HEADER
#define _RAKNET_LEVELPEER_HEADER

// Include
#include "game/levelports.h"

#include <RakPeerInterface.h>

#include <cstdint>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// RakNet
namespace RakNet {
	// RakNet counts its peers without a lock, for what they share. Levels start and end at the same time, so all of
	// them are made and ended through this.
	struct EndPeer {
		void operator()(RakPeerInterface* peer) const;
	};
	using PeerPtr = std::unique_ptr<RakPeerInterface, EndPeer>;

	PeerPtr MakePeer();

	// Whether a level could listen there. Another program may have the port.
	bool CanOpenPort(const std::string& address, uint16_t port);

	// PeerCloser
	// Says goodbye to a level's players and closes its port. That takes up to a third of a second, so it is not done on
	// the thread that ends the level: the same one answers everybody who signs in.
	class PeerCloser {
		public:
			~PeerCloser() { WaitForAll(); }

			// The port is let go of once nothing listens there any more.
			void Close(PeerPtr peer, Game::LevelPorts::Lease port);
			void WaitForAll();

		private:
			std::mutex mMutex;
			std::vector<std::future<void>> mClosing;
	};
}

#endif
