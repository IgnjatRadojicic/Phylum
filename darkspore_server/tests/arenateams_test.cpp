// Include
#include <doctest/doctest.h>

#include "game/arenateams.h"

using Game::ArenaTeams;
using Team = Game::ArenaTeams::Team;

TEST_CASE("One against one") {
	const auto teams = ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam12", "" }, { "CustomTeam21", "20" } }, { 10, 20 });
	REQUIRE(teams);
	CHECK(teams->GetTeam(10) == Team::First);
	CHECK(teams->GetTeam(20) == Team::Second);
	CHECK_FALSE(teams->GetTeam(30));
}

TEST_CASE("Two against two") {
	const auto teams = ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam12", "20" }, { "CustomTeam21", "30" }, { "CustomTeam22", "40" } }, { 40, 30, 20, 10 });
	REQUIRE(teams);
	CHECK(teams->GetTeam(20) == Team::First);
	CHECK(teams->GetTeam(40) == Team::Second);
}

TEST_CASE("Teams that make no match are refused") {
	CHECK_FALSE(ArenaTeams::Read({}, {}));
	CHECK_FALSE(ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam12", "20" } }, { 10, 20 }));                             // Nobody to fight
	CHECK_FALSE(ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam21", "10" } }, { 10 }));                                 // Against oneself
	CHECK_FALSE(ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam21", "20" } }, { 10, 20, 30 }));                         // One without a team
	CHECK_FALSE(ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam21", "99" } }, { 10, 20 }));                             // A stranger
	CHECK_FALSE(ArenaTeams::Read({ { "CustomTeam11", "10" }, { "CustomTeam21", "20x" } }, { 10, 20 }));
}
