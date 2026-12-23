#include <doctest/doctest.h>

#include "game/effectlist.h"

using Game::EffectList;

TEST_CASE("each copy of one effect gets its own index, removed newest first") {
	EffectList effects;
	const auto first = effects.Add(7);
	const auto second = effects.Add(7);
	const auto third = effects.Add(7);
	CHECK(first != second);
	CHECK(second != third);
	CHECK(effects.Remove(7) == third);
	CHECK(effects.Remove(7) == second);
	CHECK(effects.Remove(7) == first);
	CHECK(effects.Remove(7) == 0);
}

TEST_CASE("removing an effect never touches another effect's index") {
	EffectList effects;
	const auto rocks = effects.Add(1);
	const auto shield = effects.Add(2);
	CHECK(effects.Remove(2) == shield);
	CHECK(effects.Remove(1) == rocks);
}

TEST_CASE("a freed index is reused, and removing by index drops that copy") {
	EffectList effects;
	const auto first = effects.Add(7);
	effects.Add(7);
	CHECK(effects.RemoveByIndex(first));
	CHECK_FALSE(effects.RemoveByIndex(first));
	CHECK(effects.Add(9) == first);
	CHECK(effects.Remove(7) != 0);
	CHECK(effects.Remove(7) == 0);
}

TEST_CASE("one-shot effects never use up the indexes lasting effects need") {
	EffectList effects;
	const auto aura = effects.Add(1);
	for (int hit = 0; hit < 1000; ++hit) {
		const auto index = effects.AddOneShot(2);
		CHECK(index != 0);
		CHECK(index != aura);
	}

	const auto shield = effects.Add(3);
	CHECK(shield != 0);
	CHECK(shield != aura);
	CHECK(effects.Remove(1) == aura);
	CHECK(effects.Remove(3) == shield);
}

TEST_CASE("an index taken by a lasting effect is not given up") {
	EffectList effects;
	for (int count = 0; count < 0xFF; ++count) {
		CHECK(effects.Add(1) != 0);
	}
	CHECK(effects.AddOneShot(2) == 0);
	CHECK(effects.Add(3) == 0);
}
