// Include
#include <doctest/doctest.h>

#include "game/matchroster.h"

#include <ostream>

using Game::MatchRoster;

TEST_CASE("A match gives each player a place of their own") {
	MatchRoster roster;
	CHECK(roster.IsEmpty());
	CHECK(roster.Join(70, "127.0.0.1") == 0);
	CHECK(roster.Join(50, "127.0.0.2") == 1);
	CHECK(roster.Join(70, "127.0.0.1") == 0); // Again, and still the same
	CHECK(roster.GetUsers() == std::vector<int64_t> { 70, 50 });
}

TEST_CASE("A place is free again when its player leaves, and nobody else moves") {
	MatchRoster roster;
	for (int64_t user = 1; user <= MatchRoster::mostPlayers; ++user) {
		CHECK(roster.Join(user, "127.0.0.1") == user - 1);
	}
	CHECK_FALSE(roster.Join(9, "127.0.0.1"));
	roster.Leave(2);
	CHECK(roster.Join(9, "127.0.0.1") == 1);
	CHECK(roster.Enter(3, "127.0.0.1") == 2);
}

TEST_CASE("Only a player of the match enters the level, and only from where they signed in") {
	MatchRoster roster;
	roster.Join(70, "127.0.0.1");
	roster.Join(50, "127.0.0.2");
	CHECK(roster.Enter(50, "127.0.0.2") == 1);
	CHECK_FALSE(roster.Enter(50, "127.0.0.1")); // Player 70, or anybody there, says they are player 50
	CHECK_FALSE(roster.Enter(60, "127.0.0.1"));
	roster.Leave(50);
	CHECK_FALSE(roster.Enter(50, "127.0.0.2"));
}

TEST_CASE("A guest does not become the host") {
	MatchRoster roster;
	CHECK_FALSE(roster.IsHost(70));
	roster.Join(70, "127.0.0.1");
	roster.Join(50, "127.0.0.2");
	CHECK(roster.IsHost(70));
	roster.Leave(70);
	CHECK_FALSE(roster.IsHost(50));
	CHECK_FALSE(roster.IsEmpty());
}

TEST_CASE("Nobody new joins a match that has begun, but its players come back") {
	MatchRoster roster;
	roster.Join(70, "127.0.0.1");
	roster.Join(50, "127.0.0.2");
	roster.Join(60, "127.0.0.3");
	roster.Leave(50);
	CHECK(roster.GetPlaces() == 0b101);
	roster.Close();
	CHECK_FALSE(roster.Join(80, "127.0.0.4"));
	CHECK(roster.Join(60, "127.0.0.9") == 2); // From a new address
	CHECK(roster.Enter(60, "127.0.0.9") == 2);
	CHECK(roster.GetPlace(60) == 2);
}

TEST_CASE("A place is kept for a player whose connection broke") {
	Game::MatchRoster roster;
	roster.Join(1, "here");
	roster.Join(2, "there");
	roster.Close();
	roster.SetAway(2, true);

	SUBCASE("Nobody waits for them") {
		CHECK(roster.GetPlaces() == 0b01);
		CHECK(roster.Has(2));
		CHECK(roster.IsAway(2));
		CHECK_FALSE(roster.IsAway(1));
	}
	SUBCASE("They come back to it from another address, and are away until they are in the level") {
		CHECK(roster.Join(2, "elsewhere") == 1);
		CHECK(roster.IsAway(2));
		CHECK(roster.Enter(2, "elsewhere") == 1);
		CHECK_FALSE(roster.Enter(2, "there"));
		roster.SetAway(2, false);
		CHECK(roster.GetPlaces() == 0b11);
	}
	SUBCASE("Nobody else gets it") {
		CHECK_FALSE(roster.Join(3, "here"));
	}
	SUBCASE("A match with nobody but them is empty") {
		roster.Leave(1);
		CHECK(roster.IsEmpty());
	}
	SUBCASE("It is free once they leave for good") {
		roster.Leave(2);
		CHECK_FALSE(roster.IsAway(2));
		CHECK_FALSE(roster.Has(2));
	}
}

TEST_CASE("Only the places the players are signed in from are known") {
	MatchRoster roster;
	CHECK_FALSE(roster.HasAddress("10.0.0.1"));
	roster.Join(1, "10.0.0.1");
	roster.Join(2, "10.0.0.2");
	CHECK(roster.HasAddress("10.0.0.2"));
	CHECK_FALSE(roster.HasAddress("10.0.0.3"));
	roster.Leave(2);
	CHECK_FALSE(roster.HasAddress("10.0.0.2"));
}

TEST_CASE("Only bots left in a match are as good as nobody") {
	Game::MatchRoster roster;
	roster.Join(10, "1.2.3.4");
	const auto place = roster.Join(90, "", true);
	REQUIRE(place);
	CHECK(roster.IsBot(90));
	CHECK_FALSE(roster.IsBot(10));
	CHECK(roster.GetPlaces() == 3); // The match waits for its steps like for anybody's
	CHECK_FALSE(roster.IsEmpty());
	roster.Leave(10);
	CHECK(roster.IsEmpty());
}
