
// Include
#include "game/projectilemotion.h"

#include <doctest/doctest.h>

using Game::ProjectileMotion;

TEST_CASE("a shot with no acceleration keeps its velocity") {
	const glm::vec3 velocity(3, 4, 0);
	CHECK(ProjectileMotion::Accelerate(velocity, 0, 0.1f) == velocity);
}

TEST_CASE("Shooting Star speeds up from almost nothing") {
	glm::vec3 velocity(0.1f, 0, 0);
	float travelled = 0;
	for (int tick = 0; tick < 100; ++tick) {
		velocity = ProjectileMotion::Accelerate(velocity, 40, 0.01f);
		travelled += velocity.x * 0.01f;
	}
	CHECK(velocity.x == doctest::Approx(40.1f).epsilon(0.001));
	CHECK(travelled == doctest::Approx(20.3f).epsilon(0.01));
}

TEST_CASE("a homing shot turns no faster than its turn rate and keeps its speed") {
	const auto turned = ProjectileMotion::TurnToward({ 10, 0, 0 }, { 0, 1, 0 }, 0.5f);
	CHECK(turned.x == doctest::Approx(10 * std::cos(0.5f)));
	CHECK(turned.y == doctest::Approx(10 * std::sin(0.5f)));
	CHECK(glm::length(turned) == doctest::Approx(10));
}

TEST_CASE("a homing shot turns the short way and stops on its target") {
	const auto right = ProjectileMotion::TurnToward({ 10, 0, 0 }, { 0, -1, 0 }, 0.5f);
	CHECK(right.y == doctest::Approx(-10 * std::sin(0.5f)));

	const auto reached = ProjectileMotion::TurnToward({ 10, 0, 0 }, { 0, 1, 0 }, 3);
	CHECK(reached.x == doctest::Approx(0));
	CHECK(reached.y == doctest::Approx(10));
}

TEST_CASE("a shot already flying at its target is left alone") {
	const glm::vec3 velocity(10, 0.5f, 0);
	CHECK(ProjectileMotion::TurnToward(velocity, { 1, 0, 0 }, 1) == velocity);
}

TEST_CASE("a delayed homing shot flies straight, stands, then leaves right at its target") {
	const glm::vec3 ahead(1, 0, 0);
	Game::HomingDelay delay(ahead);
	const glm::vec3 aside(0, 1, 0);
	auto velocity = ahead * 6.f;
	float flown = 0;
	const auto fly = [&](float seconds) {
		for (float time = 0; time < seconds - 0.001f; time += 0.0625f) {
			velocity = delay.Advance(glm::normalize(velocity), aside, 6, 1, 0.0625f, 0.2f);
			flown += glm::length(velocity) * 0.0625f;
		}
	};

	fly(1);
	CHECK(velocity.x == doctest::Approx(6));
	CHECK(flown == doctest::Approx(6));

	fly(1);
	CHECK(delay.IsStanding());
	CHECK(flown == doctest::Approx(6).epsilon(0.01));

	fly(1);
	CHECK_FALSE(delay.IsStanding());
	CHECK(velocity.y == doctest::Approx(6));
}

TEST_CASE("a delayed homing shot first turns into the direction its script gave it") {
	Game::HomingDelay delay({ 1, 0, 0 });
	const auto turned = delay.Advance(glm::normalize(glm::vec3(1, 1, 0)), { 0, 1, 0 }, 6, 1, 0.1f, 0.2f);
	CHECK(std::atan2(turned.y, turned.x) == doctest::Approx(0.7854f - 0.2f).epsilon(0.001));
	CHECK(glm::length(turned) == doctest::Approx(6));
}

TEST_CASE("a weave keeps how far and which way apart") {
	CHECK(ProjectileMotion::PackWeave(0.3f, 0) == 77);
	CHECK(ProjectileMotion::PackWeave(0.3f, 0xA5) == (0xA5 << 8 | 77));
	CHECK(ProjectileMotion::PackWeave(5.f, 1) == (1 << 8 | 255));
	CHECK(ProjectileMotion::PackWeave(-1.f, 0) == 0);
}

TEST_CASE("a rolling shot follows the ground at its own speed") {
	const auto level = ProjectileMotion::RollAlong({ 0, 8, 0 }, 0.4f, 0);
	REQUIRE(level);
	CHECK(level->y == doctest::Approx(8));
	CHECK(level->z == doctest::Approx(0));

	const auto uphill = ProjectileMotion::RollAlong({ 0, 8, 0 }, 0.3f, 0.4f);
	REQUIRE(uphill);
	CHECK(uphill->y == doctest::Approx(4.8f));
	CHECK(uphill->z == doctest::Approx(6.4f));
}

TEST_CASE("a shot does not roll up a wall") {
	CHECK_FALSE(ProjectileMotion::RollAlong({ 0, 8, 0 }, 0.1f, 1));
}
