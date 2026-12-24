#include <doctest/doctest.h>

#include "game/aiphases.h"

using namespace Game;

// The Verdanth boss as EA's file has him: 0 fights, 1 devours, 2, 4 and 5 are 75, 50 and 25 percent of his
// health, 3 always holds.
static AIPhases Boss() {
	return AIPhases({
		{ .outputs = { 2, 4, 5, -1, -1 }, .isPhase = true, .isStart = true },
		{ .outputs = { 3, 3, 3, -1, -1 }, .isPhase = true },
		{ .outputs = { 1 }, .activatesOnce = true },
		{ .outputs = { 0 } },
		{ .outputs = { 1 }, .activatesOnce = true },
		{ .outputs = { 1 }, .activatesOnce = true },
	});
}

static AIPhases::HoldsFn AtHealth(int percent) {
	return [percent](size_t condition) {
		switch (condition) {
			case 2: return percent <= 75;
			case 4: return percent <= 50;
			case 5: return percent <= 25;
			default: return true;
		}
	};
}

TEST_CASE("a boss stays in his phase until a condition holds") {
	auto phases = Boss();
	CHECK(phases.Current() == 0);
	phases.Advance(AtHealth(76));
	CHECK(phases.Current() == 0);
	phases.Advance(AtHealth(75));
	CHECK(phases.Current() == 1);
}

TEST_CASE("he devours once for each mark, then fights on") {
	auto phases = Boss();
	int devoured = 0;
	for (const int percent : { 100, 74, 74, 74, 60, 49, 49, 49, 24, 24, 24, 10 }) {
		const auto before = phases.Current();
		phases.Advance(AtHealth(percent));
		devoured += before == 0 && phases.Current() == 1;
	}
	CHECK(devoured == 3);
	CHECK(phases.Current() == 0);
}

TEST_CASE("a hard hit past several marks still gives each its turn") {
	auto phases = Boss();
	for (const size_t expected : { 1, 0, 1, 0, 1, 0, 0 }) {
		phases.Advance(AtHealth(1));
		CHECK(phases.Current() == expected);
	}
}

TEST_CASE("an enemy with one phase keeps it") {
	AIPhases phases({ { .outputs = { -1, 7 }, .isPhase = true } });
	phases.Advance([](size_t) { return true; });
	CHECK(phases.Current() == 0);
}

TEST_CASE("without a phase there is none to be in") {
	AIPhases empty({});
	empty.Advance([](size_t) { return true; });
	CHECK_FALSE(empty.Current().has_value());
	CHECK_FALSE(AIPhases({ { .outputs = { 0 } } }).Current().has_value());
}

TEST_CASE("the start is the phase marked as such, wherever it stands") {
	CHECK(AIPhases({ { .isPhase = true }, { .isPhase = true, .isStart = true } }).Current() == 1);
}
