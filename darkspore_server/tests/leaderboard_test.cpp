// Include
#include <doctest/doctest.h>

#include "sporenet/leaderboard.h"

#include <ostream>
#include <string>

using SporeNet::Leaderboard;
using SporeNet::LeaderboardEntry;

namespace {
	LeaderboardEntry Player(int64_t id, uint32_t xp, uint64_t kills) {
		LeaderboardEntry player { .id = id, .name = "player" + std::to_string(id), .progression = 5, .starLevel = 2, .xp = xp };
		player.stats.minionKills = kills;
		player.stats.pve.deaths = 4;
		player.stats.pve.damageMax = 187.6;
		return player;
	}

	const Leaderboard board({ Player(1, 100, 30), Player(2, 300, 10), Player(3, 200, 20) });

	std::string Names(const pugi::xml_node& response) {
		std::string names;
		for (const auto& player : response.child("players").children()) {
			names += player.child("id").text().get();
		}
		return names;
	}
}

TEST_CASE("the page finds a value for each column it names, in the same order") {
	pugi::xml_document document;
	auto response = document.append_child("response");
	board.Write(response, "xp", 0, 15);

	const auto player = response.child("players").first_child();
	auto value = player.child("stats").first_child();
	size_t columns = 0;
	for (const auto& name : response.child("stats").children("stat")) {
		CHECK(std::string(name.text().get()) == value.name());
		CHECK_FALSE(std::string(value.text().get()).empty());
		value = value.next_sibling();
		++columns;
	}
	CHECK(columns == 7);
	CHECK_FALSE(value);
	CHECK(response.child("count").text().as_uint() == 3);
	CHECK(player.child("stats").child("progression").text().as_uint() == ((5u << 16) | 2u)); // 2-1 and two stars
	CHECK(std::string(player.child("stats").child("damageMax").text().get()) == "188");
	CHECK(std::string(player.child("stats").child("killDeathRatio").text().get()) == "2.50");
}

TEST_CASE("it is sorted by the column the page asks for, a page at a time") {
	const auto order = [](const char* sortBy, uint32_t start, uint32_t count, int64_t centeredOn = 0) {
		pugi::xml_document document;
		auto response = document.append_child("response");
		board.Write(response, sortBy, start, count, centeredOn);
		return Names(response);
	};
	CHECK(order("xp", 0, 15) == "231");
	CHECK(order("kills", 0, 15) == "132");
	CHECK(order("xp", 1, 1) == "3");
	CHECK(order("xp", 9, 15) == "");
	CHECK(order("xp", 0, 2, 1) == "31");
}

TEST_CASE("who has done no level yet stands at 1-1, with stars or without") {
	auto beginner = Player(4, 0, 0);
	beginner.progression = 0;
	pugi::xml_document document;
	auto response = document.append_child("response");
	Leaderboard({ beginner }).Write(response, "xp", 0, 15);
	CHECK(response.child("players").first_child().child("stats").child("progression").text().as_uint() == ((1u << 16) | 2u));
}

TEST_CASE("the arena has columns of its own") {
	pugi::xml_document document;
	auto response = document.append_child("response");
	board.Write(response, "pvp_wins", 0, 15);
	CHECK(std::string(response.child("stats").first_child().text().get()) == "wins");
	CHECK(response.child("players").first_child().child("stats").child("playerKills"));
}
