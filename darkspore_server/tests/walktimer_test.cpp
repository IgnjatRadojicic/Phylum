
#include <doctest/doctest.h>

#include "game/walktimer.h"

using Game::StopShort;
using Game::WalkTimer;

TEST_CASE("a walk counts down at the move speed") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 10, 0, 0 } }, 5.f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(10.f));
	walk.Advance(1.f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(5.f));
	CHECK(walk.IsWalking());
	walk.Advance(2.f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(0.f));
	CHECK_FALSE(walk.IsWalking());
}

TEST_CASE("mid-walk the object is part way along the line") {
	WalkTimer walk;
	walk.Start({ 2, 4, 1 }, { { 2, 14, 3 } }, 2.f);
	walk.Advance(1.f);
	const auto position = walk.GetPosition();
	CHECK(position.x == doctest::Approx(2.f));
	CHECK(position.y == doctest::Approx(6.f));
	CHECK(position.z == doctest::Approx(1.4f));
}

TEST_CASE("a finished, cleared or untimed walk is at its goal") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 0, 8, 0 } }, 4.f);
	walk.Advance(5.f);
	CHECK(walk.GetPosition().y == doctest::Approx(8.f));

	walk.Start({ 0, 0, 0 }, { { 0, 8, 0 } }, 4.f);
	walk.Clear();
	CHECK_FALSE(walk.IsWalking());
	CHECK(walk.GetPosition().y == doctest::Approx(8.f));

	walk.Start({ 0, 0, 0 }, { { 0, 8, 0 } }, 0.f);
	CHECK_FALSE(walk.IsWalking());
	CHECK(walk.GetPosition().y == doctest::Approx(8.f));
}

TEST_CASE("height does not lengthen a walk") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 3, 4, 50 } }, 5.f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(5.f));
}

TEST_CASE("a walk that stops short ends its stop distance before the goal, round corners too") {
	using Corners = std::vector<glm::vec3>;
	CHECK(StopShort({ 0, 0, 0 }, { { 10, 0, 0 } }, { 10, 0, 0 }, 3.f) == Corners { { 7, 0, 0 } });
	CHECK(StopShort({ 0, 0, 0 }, { { 10, 0, 0 }, { 10, 2, 0 } }, { 10, 2, 0 }, 3.f) == Corners { { 9, 0, 0 } });

	// Already within the distance it stays put; no distance walks all the way.
	CHECK(StopShort({ 1, 1, 0 }, { { 2, 1, 0 } }, { 2, 1, 0 }, 3.f).empty());
	CHECK(StopShort({ 0, 0, 0 }, { { 4, 3, 0 } }, { 4, 3, 0 }, 0.f) == Corners { { 4, 3, 0 } });
}

TEST_CASE("a way that ends at the edge of its goal is not cut short by the whole stop distance") {
	using Corners = std::vector<glm::vec3>;
	// An obelisk at 12 keeps the way 2 off its middle: 1 more makes the 3.
	CHECK(StopShort({ 0, 0, 0 }, { { 10, 0, 0 } }, { 12, 0, 0 }, 3.f) == Corners { { 9, 0, 0 } });
	// A way that ends farther off than the distance is walked to its end.
	CHECK(StopShort({ 0, 0, 0 }, { { 10, 0, 0 } }, { 15, 0, 0 }, 3.f) == Corners { { 10, 0, 0 } });
}

TEST_CASE("a walk goes round its corners") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 10, 0, 0 }, { 10, 10, 0 } }, 10.f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(20.f));
	walk.Advance(1.5f);
	CHECK(walk.GetPosition().x == doctest::Approx(10.f));
	CHECK(walk.GetPosition().y == doctest::Approx(5.f));
}

TEST_CASE("each corner is given once, a moment before the one in front of it is reached") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 10, 0, 0 }, { 10, 10, 0 } }, 10.f);
	CHECK(walk.TakeNextCorner() == glm::vec3(10, 0, 0));
	CHECK_FALSE(walk.TakeNextCorner());
	walk.Advance(0.95f);
	CHECK(walk.TakeNextCorner() == glm::vec3(10, 10, 0));
	walk.Advance(1.f);
	CHECK_FALSE(walk.TakeNextCorner());
}

TEST_CASE("a slow on the way makes the rest take longer") {
	WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 10, 0, 0 } }, 10.f);
	walk.Advance(0.5f);
	walk.SetSpeed(5.f);
	walk.Advance(0.5f);
	CHECK(walk.GetDistanceLeft() == doctest::Approx(2.5f));
}

TEST_CASE("a walk with no corners or no length is there") {
	WalkTimer walk;
	walk.Start({ 1, 2, 3 }, {}, 5.f);
	CHECK_FALSE(walk.IsWalking());
	CHECK(walk.GetPosition() == glm::vec3(1, 2, 3));
	walk.Start({ 1, 2, 3 }, { { 1, 2, 3 } }, 5.f);
	CHECK_FALSE(walk.IsWalking());
}

TEST_CASE("a negative speed is an untimed walk, not one that runs backwards") {
	Game::WalkTimer walk;
	walk.Start({ 0, 0, 0 }, { { 10, 0, 0 } }, -2.f);
	walk.Advance(1.f);
	CHECK_FALSE(walk.IsWalking());
	CHECK(walk.GetPosition() == glm::vec3(10, 0, 0));
}

TEST_CASE("A walk knows which way it goes") {
	WalkTimer walk;
	CHECK(walk.GetDirection() == glm::vec3(0));
	walk.Start({ 0, 0, 5 }, { { 10, 0, 7 }, { 10, 10, 7 } }, 5);
	CHECK(walk.GetDirection() == glm::vec3(1, 0, 0));
	walk.Advance(3);
	CHECK(walk.GetDirection() == glm::vec3(0, 1, 0));
	CHECK(walk.GetVelocity() == glm::vec3(0, 5, 0));
	walk.Advance(3);
	CHECK(walk.GetDirection() == glm::vec3(0));
	CHECK(walk.GetVelocity() == glm::vec3(0));
}
