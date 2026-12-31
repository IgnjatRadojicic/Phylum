#include <doctest/doctest.h>

#include "game/newitems.h"
#include "sporenet/user.h"
#include "utils/functions.h"

using Game::NewItems;

TEST_CASE("Only a game with the launcher's package gets an object of ours, as another one ends at it") {
	const auto rocks = utils::hash_id("FireTempestSupport_Rocks.Noun");
	const auto fire = utils::hash_id("FireTempestSupport.Noun");
	SporeNet::User user;
	CHECK(NewItems::NounFor(nullptr, rocks) == fire);
	CHECK(NewItems::NounFor(&user, rocks) == fire);
	user.SetShowsNewItems(true);
	CHECK(NewItems::NounFor(&user, rocks) == rocks);
	CHECK(NewItems::NounFor(nullptr, fire) == fire);
	CHECK(NewItems::NounFor(nullptr, 5) == 5);
}
