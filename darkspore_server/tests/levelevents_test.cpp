// Include
#include <doctest/doctest.h>

#include "game/levelevents.h"

TEST_CASE("everyone who listens to an event hears it, in any case") {
	Game::LevelEvents events;
	int doors = 0;
	int spawners = 0;
	events.Listen("horde triggered", [&doors] { ++doors; });
	events.Listen("Horde Triggered", [&spawners] { ++spawners; });
	events.Listen("horde complete", [&doors] { doors += 10; });

	events.Announce("horde triggered");
	CHECK(doors == 1);
	CHECK(spawners == 1);
	events.Announce("nobody listens");
	CHECK(doors == 1);
}
