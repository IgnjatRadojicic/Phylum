// Include
#include <doctest/doctest.h>

#include "game/directortuning.h"
#include "game/enemydirector.h"

#include <algorithm>
#include <map>
#include <set>

using Game::EnemyDirector;
using Game::EnemyGroup;
using Game::EnemyKind;
using Game::EnemyRoster;
using Section = EnemyRoster::Section;

namespace {
	// Minions are 1 to 99 and cost 6, specials are 100 and up and cost 27, as on 1-1.
	float Challenge(uint32_t noun) {
		return noun < 100 ? 6.f : 27.f;
	}

	EnemyRoster::Pools LevelPools() {
		EnemyRoster::Pools pools;
		pools.level.minions = { { 1 } };
		pools.planet = { { { 11 }, { 12 }, { 13 } }, { { 111 }, { 112 }, { 113 } } };
		pools.primary = { { { 21 }, { 22 } }, { { 121 }, { 122 } } };
		pools.secondary = { { { 31 } }, { { 131 } } };
		return pools;
	}

	EnemyRoster Roster(std::mt19937& random) {
		return EnemyRoster::Draw(LevelPools(), 1, random);
	}

	float Cost(const std::vector<uint32_t>& nouns) {
		float challenge = 0.f;
		for (const auto noun : nouns) {
			challenge += Challenge(noun);
		}
		return (static_cast<float>(nouns.size() - 1) * Game::DirectorTuning::GroupSizeScale + 1.f) * challenge;
	}
}

TEST_CASE("a run uses three kinds of minion and three of special") {
	std::mt19937 random(1);
	for (int run = 0; run < 50; ++run) {
		const auto roster = Roster(random);
		std::set<uint32_t> minions;
		for (const auto& kind : roster.GetMinions(Section::Any)) {
			minions.insert(kind.noun);
		}
		CHECK(minions.size() == 3);
		CHECK(minions.contains(1)); // The level's own is always there
		CHECK_FALSE(minions.contains(31)); // Not before difficulty 49
		CHECK(roster.GetSpecials(Section::Any).size() == 3);
	}
}

TEST_CASE("harder levels bring in the second creature type") {
	std::mt19937 random(1);
	const auto has = [](const std::vector<EnemyKind>& kinds, uint32_t noun) {
		return std::ranges::any_of(kinds, [noun](const EnemyKind& kind) { return kind.noun == noun; });
	};
	CHECK(has(EnemyRoster::Draw(LevelPools(), 25, random).GetSpecials(Section::Any), 131));
	CHECK_FALSE(has(EnemyRoster::Draw(LevelPools(), 25, random).GetMinions(Section::Any), 31));
	CHECK(has(EnemyRoster::Draw(LevelPools(), 49, random).GetMinions(Section::Any), 31));
}

TEST_CASE("every section has two minions and one or two specials of the roster") {
	std::mt19937 random(2);
	for (int run = 0; run < 50; ++run) {
		const auto roster = Roster(random);
		size_t specials = 0;
		for (const auto section : { Section::A, Section::B, Section::C }) {
			CHECK(roster.GetMinions(section).size() == 2);
			CHECK(roster.GetSpecials(section).size() >= 1);
			CHECK(roster.GetSpecials(section).size() <= 2);
			specials += roster.GetSpecials(section).size();
		}
		CHECK(specials >= 4); // Two sections at most share a choice
		CHECK(specials <= 5);
	}
}

TEST_CASE("a roster without kinds stays empty") {
	std::mt19937 random(3);
	const auto roster = EnemyRoster::Draw({}, 1, random);
	CHECK(roster.GetMinions(Section::A).empty());
	EnemyDirector director(roster, Challenge, 1);
	for (int point = 0; point < 20; ++point) {
		CHECK(director.Wanderers(Section::A).empty());
		CHECK(director.Spike(Section::A, true).empty());
	}
}

TEST_CASE("a group stops at its budget and forgets what is too dear") {
	std::mt19937 random(4);
	EnemyGroup group(20.f, Challenge, random);
	std::vector<EnemyKind> kinds { { 1 }, { 111 } };
	while (!group.IsFull() && !kinds.empty()) {
		group.TryAdd(kinds);
	}
	CHECK(group.GetNouns() == std::vector<uint32_t> { 1, 1 }); // 6, then 1.2 x 12; a third would be 1.4 x 18
}

TEST_CASE("about a quarter of the wanderer points give one, mostly alone") {
	std::mt19937 random(5);
	EnemyDirector director(Roster(random), Challenge, 5);
	std::map<size_t, int> sizes;
	constexpr int points = 20000;
	for (int point = 0; point < points; ++point) {
		++sizes[director.Wanderers(Section::B).size()];
	}
	const auto share = [&sizes](size_t size) { return static_cast<double>(sizes[size]) / points; };
	CHECK(1.0 - share(0) == doctest::Approx(0.23).epsilon(0.05));
	CHECK(share(1) / (1.0 - share(0)) == doctest::Approx(0.8).epsilon(0.05));
	CHECK(sizes[4] > 0);
	CHECK(sizes.rbegin()->first == 4);
}

TEST_CASE("spikes keep to their budget") {
	std::mt19937 random(6);
	EnemyDirector director(Roster(random), Challenge, 6);
	for (int point = 0; point < 500; ++point) {
		const auto nouns = director.Spike(Section::C, true);
		REQUIRE_FALSE(nouns.empty()); // Never skipped while the squad does well
		CHECK(nouns.size() <= Game::DirectorTuning::GroupMostMembers);
		CHECK(Cost(nouns) <= Game::DirectorTuning::SpikeGroupChallengeBase);
	}
}

TEST_CASE("a struggling squad gets smaller fights and breaks between them") {
	std::mt19937 random(7);
	EnemyDirector director(Roster(random), Challenge, 7);
	int skipped = 0;
	for (int point = 0; point < 300; ++point) {
		const auto nouns = director.Spike(Section::A, false);
		if (nouns.empty()) {
			++skipped;
			continue;
		}
		CHECK(Cost(nouns) <= Game::DirectorTuning::SpikeGroupChallengeBase / 2.f);
	}
	CHECK(skipped > 0);
	CHECK(skipped < 300);
}

TEST_CASE("a horde wave is within its budget and has few specials on an easy level") {
	std::mt19937 random(3);
	EnemyDirector director(Roster(random), Challenge, 3);
	for (int run = 0; run < 200; ++run) {
		const auto wave = director.HordeWave(Section::B, 100.f, 1);
		REQUIRE_FALSE(wave.empty());
		CHECK(Cost(wave) <= 100.f);
		CHECK(std::ranges::count_if(wave, [](uint32_t noun) { return noun >= 100; }) <= 2);
	}
}

TEST_CASE("a horde leaves out kinds that may not be in one") {
	std::mt19937 random(4);
	const auto roster = EnemyRoster::Split({ { 1, true }, { 2, false } }, { { 101, false } }, random);
	EnemyDirector director(roster, Challenge, 4);
	for (int run = 0; run < 50; ++run) {
		const auto wave = director.HordeWave(Section::A, 50.f, 1);
		CHECK(std::ranges::all_of(wave, [](uint32_t noun) { return noun == 1; }));
	}
}

TEST_CASE("a horde takes any of the level's kinds where its section has none") {
	std::mt19937 random(6);
	// The third kind is the only one for hordes, and two of the three sections do not have to have it.
	const auto roster = EnemyRoster::Split({ { 1, false }, { 2, false }, { 3, true } }, { { 101, false } }, random);
	EnemyDirector director(roster, Challenge, 6);
	for (const auto section : { Section::A, Section::B, Section::C }) {
		const auto wave = director.HordeWave(section, 150.f, 1);
		CHECK(wave.size() > 3);
		CHECK(std::ranges::all_of(wave, [](uint32_t noun) { return noun == 3; }));
	}
}

TEST_CASE("a horde takes those not meant for one before it stays empty") {
	std::mt19937 random(7);
	const auto roster = EnemyRoster::Split({ { 1, false }, { 2, false } }, { { 101, false } }, random);
	EnemyDirector director(roster, Challenge, 7);
	CHECK(director.HordeWave(Section::A, 150.f, 1).size() > 3);
}
