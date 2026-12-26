// Include
#include <doctest/doctest.h>

#include "sporenet/room.h"

#include <ostream> // MSVC prints the pointers of a CHECK with it

using SporeNet::Room;
using SporeNet::RoomManager;

TEST_CASE("Everybody who asks for the lobby comes into the same room") {
	RoomManager rooms;
	const auto first = rooms.FindLobby(3, 100);
	REQUIRE(first);
	CHECK(first->Join(100));
	const auto second = rooms.FindLobby(3, 200);
	CHECK(second == first);
	CHECK(second->Join(200));
	CHECK(first->GetMembers() == std::vector<int64_t> { 100, 200 });
	CHECK(rooms.GetRoomOf(200) == first);
	CHECK_FALSE(rooms.GetRoomOf(300));
	CHECK_FALSE(rooms.FindLobby(99, 100));
}

TEST_CASE("Who is in the lobby already stays in it, and only once") {
	RoomManager rooms;
	const auto room = rooms.FindLobby(3, 100);
	CHECK(room->Join(100));
	CHECK(rooms.FindLobby(3, 100) == room);
	CHECK_FALSE(room->Join(100));
	CHECK(room->GetMembers().size() == 1);
	CHECK(room->Leave(100));
	CHECK_FALSE(room->Leave(100));
	CHECK_FALSE(rooms.GetRoomOf(100));
}

TEST_CASE("A second room opens only when the first is full") {
	RoomManager rooms;
	const auto first = rooms.FindLobby(3, 1);
	for (size_t i = 1; i <= Room::mostMembers; ++i) {
		CHECK(first->Join(static_cast<int64_t>(i)));
	}
	CHECK_FALSE(first->Join(9'999));
	const auto second = rooms.FindLobby(3, 9'999);
	CHECK(second != first);
	CHECK(second->Join(9'999));
	CHECK(rooms.FindLobby(3, 5) == first);

	CHECK(first->Leave(7));
	CHECK(rooms.FindLobby(3, 10'000) == first);
}
