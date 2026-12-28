// Include
#include <doctest/doctest.h>

#include "raknet/levelpeer.h"

#include <MessageIdentifiers.h>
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

TEST_CASE("A message in many pieces arrives, but not one in more pieces than the game ever sends") {
	constexpr MessageID ours = ID_USER_PACKET_ENUM + 1;
	const auto number = FreePort();
	const auto host = Listen(number);
	const auto guest = Listen(FreePort());
	REQUIRE(host);
	REQUIRE(guest);
	host->SetMaximumIncomingConnections(2);
	REQUIRE(guest->Connect(home.c_str(), number, nullptr, 0));

	const auto send = [&](size_t size) {
		std::vector<char> message(size, 'x');
		message[0] = static_cast<char>(ours);
		guest->Send(message.data(), static_cast<int>(message.size()), HIGH_PRIORITY, RELIABLE, 0, UNASSIGNED_SYSTEM_ADDRESS, true);
	};
	const auto receive = [&](MessageID kind, std::chrono::milliseconds patience) -> size_t {
		const auto end = std::chrono::steady_clock::now() + patience;
		while (std::chrono::steady_clock::now() < end) {
			for (auto* packet = host->Receive(); packet; packet = host->Receive()) {
				const size_t size = packet->data[0] == kind ? packet->length : 0;
				host->DeallocatePacket(packet);
				if (size > 0) {
					return size;
				}
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		return 0;
	};
	REQUIRE(receive(ID_NEW_INCOMING_CONNECTION, std::chrono::seconds(5)) > 0);
	while (auto* packet = guest->Receive()) {
		guest->DeallocatePacket(packet);
	}

	send(50'000);
	CHECK(receive(ours, std::chrono::seconds(10)) == 50'000);
	send(400'000);
	CHECK(receive(ours, std::chrono::seconds(2)) == 0);
}
