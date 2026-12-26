// Include
#include <doctest/doctest.h>

#include "raknet/levelpeer.h"

#include <boost/asio.hpp>

#include <chrono>
#include <ostream> // MSVC needs it to print what a CHECK compares
#include <thread>
#include <vector>

using Game::LevelPorts;

namespace {
	const std::string home = "127.0.0.1";

	uint16_t FreePort() {
		namespace ip = boost::asio::ip;
		boost::asio::io_context context;
		return ip::udp::socket(context, { ip::make_address_v4(home), 0 }).local_endpoint().port();
	}

	RakNet::PeerPtr Listen(uint16_t port) {
		auto peer = RakNet::MakePeer();
		SocketDescriptor descriptor(port, home.c_str());
		return peer->Startup(2, 10, &descriptor, 1) ? std::move(peer) : nullptr;
	}
}

TEST_CASE("A port that somebody listens on cannot be opened for a level") {
	const auto port = FreePort();
	CHECK(RakNet::CanOpenPort(home, port));
	const auto peer = Listen(port);
	REQUIRE(peer);
	CHECK_FALSE(RakNet::CanOpenPort(home, port));
	CHECK_FALSE(RakNet::CanOpenPort("not an address", FreePort()));
}

TEST_CASE("The port of an ended level goes back once nothing listens there, and nobody waits for it") {
	const auto number = FreePort();
	LevelPorts ports({ number });
	auto host = Listen(number);
	REQUIRE(host);
	host->SetMaximumIncomingConnections(2);
	const auto guest = Listen(FreePort()); // Does not read, so the goodbye takes its full time
	REQUIRE(guest);
	REQUIRE(guest->Connect(home.c_str(), number, nullptr, 0));
	for (int i = 0; i < 200 && host->NumberOfConnections() == 0; ++i) {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
	}

	RakNet::PeerCloser closer;
	const auto before = std::chrono::steady_clock::now();
	closer.Close(std::move(host), std::move(*ports.Take()));
	CHECK(std::chrono::steady_clock::now() - before < std::chrono::milliseconds(100));

	bool isBack = false;
	for (int i = 0; i < 300 && !isBack; ++i) {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		isBack = ports.Take().has_value();
	}
	REQUIRE(isBack);
	CHECK(RakNet::CanOpenPort(home, number));
}

TEST_CASE("Peers can be made and ended by many levels at once") {
	std::vector<std::thread> levels;
	for (int i = 0; i < 8; ++i) {
		levels.emplace_back([] {
			for (int round = 0; round < 50; ++round) {
				RakNet::MakePeer();
			}
		});
	}
	for (auto& level : levels) {
		level.join();
	}
	CHECK(RakNet::MakePeer());
}
