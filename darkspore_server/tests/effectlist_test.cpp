#include <doctest/doctest.h>

#include "game/effectlist.h"

using Game::EffectList;

TEST_CASE("each copy of one effect gets its own place, the lowest removed first") {
	EffectList effects;
	CHECK(effects.Add(7).value() == 0);
	CHECK(effects.Add(7).value() == 1);
	CHECK(effects.Remove(7).value() == 0);
	CHECK(effects.Remove(7).value() == 1);
	CHECK_FALSE(effects.Remove(7).has_value());
}

TEST_CASE("removing an effect never touches another effect's place") {
	EffectList effects;
	const auto rocks = effects.Add(1);
	const auto shield = effects.Add(2);
	CHECK(effects.Remove(2) == shield);
	CHECK(effects.Remove(1) == rocks);
}

TEST_CASE("a freed place is used again, and removing by place drops that copy") {
	EffectList effects;
	const auto first = effects.Add(7).value();
	effects.Add(7);
	CHECK(effects.RemoveAt(first));
	CHECK_FALSE(effects.RemoveAt(first));
	CHECK(effects.Add(9).value() == first);
	CHECK(effects.Remove(7).has_value());
	CHECK_FALSE(effects.Remove(7).has_value());
}

TEST_CASE("the client's 16 places are all there is") {
	EffectList effects;
	for (int count = 0; count < EffectList::PlaceCount; ++count) {
		CHECK(effects.Add(1).value() < EffectList::PlaceCount);
	}
	CHECK_FALSE(effects.Add(2).has_value());
	CHECK_FALSE(effects.RemoveAt(EffectList::PlaceCount));
	CHECK(effects.Remove(1).has_value());
	CHECK(effects.Add(2).has_value());
}

TEST_CASE("no effect takes no place") {
	EffectList effects;
	CHECK_FALSE(effects.Add(0).has_value());
	CHECK_FALSE(effects.Remove(0).has_value());
}
