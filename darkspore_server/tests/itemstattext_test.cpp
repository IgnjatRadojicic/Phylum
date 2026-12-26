// Include
#include <doctest/doctest.h>

#include "game/itemstattext.h"

#include <ostream>

using Game::AttributeType;

TEST_CASE("an item's values are written as the page reads them, shares as percents") {
	Game::AttributeValues values {};
	values[static_cast<size_t>(AttributeType::Strength)] = 12;
	values[static_cast<size_t>(AttributeType::CriticalDamageIncrease)] = 0.05f;
	CHECK(Game::ItemStatText(values) == "STR,12,0;CRTD,5,0;");
}

TEST_CASE("an item that raises nothing has no text") {
	CHECK(Game::ItemStatText({}).empty());
}
