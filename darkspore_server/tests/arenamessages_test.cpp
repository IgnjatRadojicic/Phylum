// Include
#include <doctest/doctest.h>

#include "raknet/arenamessages.h"

using RakNet::ArenaMessages;
using RakNet::ArenaResults;
using Kind = RakNet::ArenaPlayerCommand::Kind;
using Body = RakNet::ArenaMessages::Body;

TEST_CASE("The results are as long as the client expects") {
	// 5 numbers, 6 times DNA, and 6 players of 37 bytes with 3 rounds of 56 each
	constexpr size_t length = 5 * 4 + 6 * 4 + 6 * (37 + 3 * 56);
	CHECK(ArenaMessages::Results({}).size() == 1 + length);
	CHECK(ArenaMessages::Lobby({}, true).size() == 1 + 1 + 4 + length);
}

TEST_CASE("The lobby has results to show after the first round") {
	ArenaResults results;
	CHECK(ArenaMessages::Lobby(results, true)[1] == 1);
	CHECK(ArenaMessages::Lobby(results, false)[1] == 0);
	CHECK(ArenaMessages::Lobby(results, true)[2] == 0);
	results.wins = { 0, 1 };
	CHECK(ArenaMessages::Lobby(results, true)[2] == 1);
}

TEST_CASE("Numbers go low byte first, and amounts without decimals") {
	ArenaResults results;
	results.players[0].userId = 0x0102;
	results.players[0].damageDealt = 1.4f;
	const auto body = ArenaMessages::Results(results);
	const size_t player = 1 + 5 * 4 + 6 * 4;
	CHECK(body[player] == 0x02);
	CHECK(body[player + 1] == 0x01);
	const size_t damage = player + 8 + 4 + 1 + 4 + 4;
	CHECK(Body(body.begin() + damage, body.begin() + damage + 4) == Body { 0, 0, 0x80, 0x3f }); // 1.0
}

TEST_CASE("What the player's game says") {
	CHECK(ArenaMessages::Read(Body { 0 })->kind == Kind::InLobby);
	CHECK(ArenaMessages::Read(Body { 1 })->kind == Kind::InResults);
	const auto choice = ArenaMessages::Read(Body { 2, 1, 3, 1, 0, 0 });
	REQUIRE(choice);
	CHECK(choice->kind == Kind::ChoseSquad);
	CHECK(choice->squadId == 0x103);
}

TEST_CASE("What it would never say is ignored") {
	for (const auto& body : { Body {}, Body { 0, 0 }, Body { 2 }, Body { 2, 0, 3, 0, 0, 0 }, Body { 2, 1, 3, 0, 0 }, Body { 2, 1, 3, 0, 0, 0, 0 }, Body { 3 } }) {
		CHECK_FALSE(ArenaMessages::Read(body));
	}
}
