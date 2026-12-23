// Include
#include <doctest/doctest.h>

#include "game/dropring.h"
#include "game/orbrules.h"

#include <glm/geometric.hpp>

#include <random>
#include <vector>

using Game::CountOrbs;
using Game::DropRing;
using Game::HealthOrbChance;
using Game::ResurrectOrbs;

TEST_CASE("each full hundred is an orb, and the rest a chance of one") {
	const auto unlucky = [] { return 99.9f; };
	CHECK(CountOrbs(500, unlucky) == 5);
	CHECK(CountOrbs(0, unlucky) == 0);
	CHECK(CountOrbs(-3, unlucky) == 0);
	CHECK(CountOrbs(130, unlucky) == 1);
	CHECK(CountOrbs(130, [] { return 29.f; }) == 2);
	CHECK(CountOrbs(30, [] { return 30.f; }) == 0);
}

TEST_CASE("orbs are for what the squad lacks") {
	CHECK(HealthOrbChance({}) == doctest::Approx(0.5f));
	CHECK(HealthOrbChance({ { 1.f, 1.f }, { 1.f, 1.f } }) == doctest::Approx(0.5f));
	CHECK(HealthOrbChance({ { 0.f, 1.f } }) == doctest::Approx(7.f / 9.f));
	CHECK(HealthOrbChance({ { 1.f, 0.f }, { 1.f, 1.f } }) == doctest::Approx(2.f / 6.5f));
}

TEST_CASE("a hero comes back after some time and some kills") {
	ResurrectOrbs orbs;
	const auto kill = [&](int count) {
		for (int i = 0; i < count; ++i) {
			orbs.EnemyDied();
		}
	};
	kill(50);
	CHECK_FALSE(orbs.Take(100000)); // Nobody died

	orbs.HeroDied(100000);
	kill(20);
	CHECK_FALSE(orbs.Take(200000));
	kill(1);
	CHECK_FALSE(orbs.Take(130000));
	CHECK(orbs.Take(130001));
	CHECK_FALSE(orbs.Take(200000)); // Once for a death

	for (uint64_t death = 1; death <= 3; ++death) {
		orbs.HeroDied(death * 1000000);
		kill(21);
		CHECK(orbs.Take(death * 1000000 + 60000) == (death < 3)); // Three in a level
	}
}

TEST_CASE("drops land around, apart, and further out once a ring is full") {
	std::minstd_rand engine(7);
	DropRing ring({ 10.f, 20.f, 3.f }, 1.f, [&] { return std::uniform_real_distribution(0.f, 1.f)(engine); });
	std::vector<glm::vec3> spots;
	for (int i = 0; i < 25; ++i) {
		spots.push_back(ring.Next([](const glm::vec3& point) { return std::optional(point); }));
		const float distance = glm::distance(spots.back(), glm::vec3(10.f, 20.f, 3.f));
		CHECK(distance >= 3.49f);
		CHECK(distance <= (i < 10 ? 4.13f : 6.63f));
	}
	for (int i = 1; i < 10; ++i) {
		CHECK(glm::distance(spots[0], spots[i]) > 1.f);
	}
}

TEST_CASE("without ground anywhere they stay in the middle") {
	DropRing ring({ 1.f, 2.f, 3.f }, 0.f, [] { return 0.5f; });
	CHECK(ring.Next([](const glm::vec3&) { return std::optional<glm::vec3>(); }) == glm::vec3(1.f, 2.f, 3.f));
}
