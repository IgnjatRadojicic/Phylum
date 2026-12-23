// Include
#include <doctest/doctest.h>

#include "game/hitreaction.h"
#include "utils/functions.h"

using Game::HitReaction;
using utils::hash_id;

namespace {
	const glm::vec3 north(0, 1, 0);
	const glm::vec3 east(1, 0, 0);
}

TEST_CASE("the side a hit came from picks the reaction") {
	CHECK(HitReaction(north, -north, 0.01f) == hash_id("hit_front_light"));
	CHECK(HitReaction(north, north, 0.01f) == hash_id("hit_back_light"));
	CHECK(HitReaction(north, east, 0.01f) == hash_id("hit_left_light"));
	CHECK(HitReaction(north, -east, 0.01f) == hash_id("hit_right_light"));
}

TEST_CASE("front ends at 45 degrees and behind starts at 135") {
	CHECK(HitReaction(north, { 0.9f, -1, 0 }, 0.01f) == hash_id("hit_front_light"));
	CHECK(HitReaction(north, { 1.1f, -1, 0 }, 0.01f) == hash_id("hit_left_light"));
	CHECK(HitReaction(north, { 1.1f, 1, 0 }, 0.01f) == hash_id("hit_left_light"));
	CHECK(HitReaction(north, { 0.9f, 1, 0 }, 0.01f) == hash_id("hit_back_light"));
}

TEST_CASE("the share of health taken picks how hard") {
	CHECK(HitReaction(north, -north, 0.029f) == hash_id("hit_front_light"));
	CHECK(HitReaction(north, -north, 0.03f) == hash_id("hit_front_med"));
	CHECK(HitReaction(north, -north, 0.06f) == hash_id("hit_front_heavy"));
}

TEST_CASE("a hit from nowhere counts as from the front") {
	CHECK(HitReaction(north, {}, 0.01f) == hash_id("hit_front_light"));
}
