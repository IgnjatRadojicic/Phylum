
// Include
#include <doctest/doctest.h>

#include "game/botsquad.h"

#include <algorithm>
#include <random>
#include <set>

using Game::BotSquad;

namespace {
	constexpr size_t places = 3;

	size_t First(size_t) {
		return 0;
	}

	// One of each type and role, by type first.
	std::vector<BotSquad::Hero> MakeHeroes() {
		std::vector<BotSquad::Hero> heroes;
		for (uint32_t type = 0; type < 5; ++type) {
			for (uint32_t role = 0; role < 3; ++role) {
				heroes.push_back({ type, role });
			}
		}
		return heroes;
	}
}

TEST_CASE("A bot leaves the heroes of the enemies' types at home") {
	const auto heroes = MakeHeroes();
	const std::vector<uint32_t> enemies { 0, 0, 3 };
	std::mt19937 engine(7);
	const auto random = [&](size_t count) { return std::uniform_int_distribution<size_t>(0, count - 1)(engine); };
	for (int i = 0; i < 100; ++i) {
		for (const auto place : BotSquad::Pick(heroes, enemies, places, random)) {
			CHECK(!std::ranges::contains(enemies, heroes[place].type));
		}
	}
}

TEST_CASE("A bot's squad has every role and three types") {
	const auto heroes = MakeHeroes();
	std::set<uint32_t> roles, types;
	for (const auto place : BotSquad::Pick(heroes, {}, places, First)) {
		roles.insert(heroes[place].role);
		types.insert(heroes[place].type);
	}
	CHECK(roles.size() == places);
	CHECK(types.size() == places);
}

TEST_CASE("When every type is among the enemies, a bot takes the rarest") {
	const std::vector<BotSquad::Hero> heroes { { 0, 0 }, { 1, 0 }, { 2, 0 } };
	CHECK(BotSquad::Pick(heroes, std::vector<uint32_t> { 0, 0, 1, 1, 1, 2 }, 1, First) == std::vector<size_t> { 2 });
}

TEST_CASE("Enemies without a type do not count") {
	const std::vector<BotSquad::Hero> heroes { { 5, 0 }, { 1, 0 } };
	CHECK(BotSquad::Pick(heroes, std::vector<uint32_t> { 5, 5, 1 }, 1, First) == std::vector<size_t> { 0 });
}

TEST_CASE("A bot takes what there is when the player has few heroes") {
	const std::vector<BotSquad::Hero> heroes { { 0, 0 }, { 0, 0 } };
	auto squad = BotSquad::Pick(heroes, std::vector<uint32_t> { 0 }, places, First);
	std::ranges::sort(squad);
	CHECK(squad == std::vector<size_t> { 0, 1 });
	CHECK(BotSquad::Pick({}, {}, places, First).empty());
}
