
// Include
#include "levelpeer.h"

#include <RakNetworkFactory.h>
#include <boost/asio.hpp>

#include <chrono>
#include <utility>

// RakNet
namespace RakNet {
	namespace {
		std::mutex& PeersLock() {
			static std::mutex mutex;
			return mutex;
		}
	}

	PeerPtr MakePeer() {
		const std::lock_guard lock(PeersLock());
		return PeerPtr(RakNetworkFactory::GetRakPeerInterface());
	}

	void EndPeer::operator()(RakPeerInterface* peer) const {
		peer->Shutdown(0); // Not under the lock: it waits for the peer's own threads
		const std::lock_guard lock(PeersLock());
		RakNetworkFactory::DestroyRakPeerInterface(peer);
	}

	bool CanOpenPort(const std::string& address, uint16_t port) {
		namespace ip = boost::asio::ip;
		boost::system::error_code error;
		const auto host = ip::make_address_v4(address, error);
		if (error) {
			return false;
		}
		boost::asio::io_context context;
		ip::udp::socket socket(context);
		socket.open(ip::udp::v4(), error);
		if (!error) {
			socket.bind({ host, port }, error);
		}
		return !error;
	}

	// PeerCloser
	void PeerCloser::Close(PeerPtr peer, Game::LevelPorts::Lease port) {
		const std::lock_guard lock(mMutex);
		std::erase_if(mClosing, [](const std::future<void>& closing) { return closing.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
		mClosing.push_back(std::async(std::launch::async, [port = std::move(port), peer = std::move(peer)]() mutable {
			const auto lease = std::move(port); // The future keeps what is captured, even after the end
			peer->Shutdown(300);
			peer.reset(); // Before the port goes back
		}));
	}

	void PeerCloser::WaitForAll() {
		const std::lock_guard lock(mMutex);
		mClosing.clear(); // Each waits for its end
	}
}
