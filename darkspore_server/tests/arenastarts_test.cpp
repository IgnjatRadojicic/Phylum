// Include
#include <doctest/doctest.h>

#include "game/arenastarts.h"

using Game::ArenaStarts;
using Part = Game::ArenaStarts::Part;
using Team = Game::ArenaStarts::Team;

TEST_CASE("The map's names for the places of each team") {
	CHECK(ArenaStarts::GetNoun(Part::Waiting, Team::First) == "SpawnPoint_Team1.Noun");
	CHECK(ArenaStarts::GetNoun(Part::Waiting, Team::Second) == "SpawnPoint_Team2.Noun");
	CHECK(ArenaStarts::GetNoun(Part::Fight, Team::First) == "SpawnPoint_Team3.Noun");
	CHECK(ArenaStarts::GetNoun(Part::Fight, Team::Second) == "SpawnPoint_Team4.Noun");
}

TEST_CASE("Two of a team never get the same place") {
	ArenaStarts starts;
	for (float x = 0.f; x < 4.f; ++x) {
		starts.Add(Part::Fight, Team::First, { { x, 0.f, 0.f }, 0.f });
	}
	for (uint32_t turn = 0; turn < 8; ++turn) {
		CHECK(starts.Get(Part::Fight, Team::First, 0, turn)->position != starts.Get(Part::Fight, Team::First, 1, turn)->position);
	}
	CHECK_FALSE(starts.Get(Part::Fight, Team::Second, 0));
	CHECK_FALSE(starts.Get(Part::Waiting, Team::First, 0));
}

TEST_CASE("With one place for a team they stand side by side") {
	ArenaStarts starts;
	starts.Add(Part::Fight, Team::Second, { { 10.f, 20.f, 1.f }, 0.f });
	const auto first = starts.Get(Part::Fight, Team::Second, 0, 1);
	const auto second = starts.Get(Part::Fight, Team::Second, 1, 1);
	CHECK(first->position == glm::vec3(10.f, 20.f, 1.f));
	CHECK(second->position.x == doctest::Approx(10.f));
	CHECK(second->position.y == doctest::Approx(23.f));
}
