#include <doctest/doctest.h>

#include "game/crowd.h"

using Game::Crowd;

namespace {
	// Walks in steps of 0.2 toward the goal and gives where it ends and how close it came to a body on the way.
	struct Walk { glm::vec2 end; float nearest; };

	Walk Follow(const std::vector<Crowd::Body>& bodies, glm::vec2 at, const glm::vec2& goal, int steps) {
		const Crowd crowd(bodies);
		float nearest = 1000;
		for (int i = 0; i < steps && glm::distance(at, goal) > 0.2f; ++i) {
			at = crowd.Step(at, at + glm::normalize(goal - at) * 0.2f, 1);
			for (const auto& body : bodies) {
				nearest = std::min(nearest, glm::distance(at, body.position));
			}
		}
		return { at, nearest };
	}
}

TEST_CASE("a step with nobody in the way goes where it wants") {
	CHECK(Crowd({}).Step({ 0, 0 }, { 1, 0 }, 1) == glm::vec2(1, 0));
	CHECK(Crowd({ { { 0, 5 }, 1 } }).Step({ 0, 0 }, { 1, 0 }, 1) == glm::vec2(1, 0));
}

TEST_CASE("a walker goes round one that stands straight in its way") {
	const auto walk = Follow({ { { 5, 0 }, 1 } }, { 0, 0 }, { 10, 0 }, 100);
	CHECK(glm::distance(walk.end, glm::vec2(10, 0)) < 0.21f);
	CHECK(walk.nearest > 1.99f);
}

TEST_CASE("a row of others across the way holds a walker") {
	std::vector<Crowd::Body> row;
	for (int i = -20; i <= 20; ++i) {
		row.push_back({ { 5, i * 2.2f }, 1 });
	}
	const auto walk = Follow(row, { 0, 0 }, { 10, 0 }, 60);
	CHECK(walk.end.x < 4);
	CHECK(walk.nearest > 1.99f);
}

TEST_CASE("those that stand in one spot can part") {
	const Crowd crowd({ { { 0, 0 }, 1 }, { { 0.5f, 0 }, 1 } });
	CHECK(crowd.Step({ 0, 0 }, { -0.2f, 0 }, 1) == glm::vec2(-0.2f, 0));
	CHECK(crowd.Step({ 0, 0 }, { 0.2f, 0 }, 1) != glm::vec2(0.2f, 0));
}
