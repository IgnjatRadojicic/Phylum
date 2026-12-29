
// Include
#include <doctest/doctest.h>

#include "game/cashoutrules.h"
#include "game/directortuning.h"
#include "game/dropodds.h"
#include "game/elites.h"
#include "game/enemydirector.h"
#include "game/gamerules.h"
#include "game/hordewaves.h"
#include "game/orbrules.h"
#include "game/partystrength.h"

#include <cmath>
#include <map>
#include <random>
#include <string>

using namespace Game;

namespace {
	GameRules Read(std::map<std::string, std::string> chosen) {
		return GameRules::Read([&](std::string_view name) { return chosen[std::string(name)]; });
	}
}

TEST_CASE("Without a word from the host the rules are EA's") {
	const auto rules = Read({});
	CHECK(rules.revivals == DirectorTuning::ResurrectOrbLimit);
	CHECK(rules.revivalKills == DirectorTuning::ResurrectOrbKills);
	CHECK(static_cast<uint64_t>(rules.revivalDelay * 1000.f) == DirectorTuning::ResurrectOrbDelayMs);
	CHECK(static_cast<uint64_t>(rules.hordePause * 1000.f) == HordeWaves::usualPause);
	CHECK(rules.WavesOf(5, true) == 5);
	CHECK(rules.enemyHealth == 1.f);
	CHECK(rules.pvp);
	CHECK_FALSE(rules.skipTutorial);
}

TEST_CASE("What the host has chosen is read, and brought back into its limits") {
	const auto rules = Read({
		{ "Experience", "2.5" }, { "EnemyHealth", "0" }, { "EnemyDamage", "1e9" }, { "HordeWaves", "-3" }, { "Revivals", "7" }, { "Pvp", "false" }, { "StartDna", "5000" }, { "PvpCountdown", "1" },
		{ "Welcome", "Hello\nyou" }
	});
	CHECK(rules.experience == 2.5f);
	CHECK(rules.enemyHealth == 0.1f);
	CHECK(rules.enemyDamage == 100.f);
	CHECK(rules.hordeWaves == -3);
	CHECK(rules.revivals == 7);
	CHECK_FALSE(rules.pvp);
	CHECK(rules.startDna == 5000);
	CHECK(rules.pvpCountdown == 6.f); // The client's film of it takes 5.17
	CHECK(rules.welcome.find('\n') == std::string::npos);
	CHECK(Read({ { "Welcome", std::string(200, 'x') } }).welcome.size() == 200);
	CHECK(Read({ { "Welcome", std::string(201, 'x') } }).welcome.empty());
}

TEST_CASE("What is no number changes nothing") {
	for (const std::string wrong : { "", " 2", "2,5", "2.5x", "nan", "inf", "-", "yes" }) {
		CAPTURE(wrong);
		const auto rules = Read({ { "Experience", wrong }, { "Revivals", wrong }, { "Pvp", wrong } });
		CHECK(rules.experience == 1.f);
		CHECK(rules.revivals == 3);
		CHECK(rules.pvp);
	}
	CHECK(Read({ { "Revivals", "-1" } }).revivals == 3);
	CHECK(Read({ { "Revivals", "99999999999" } }).revivals == 3);
}

TEST_CASE("A horde never goes without a wave, and a final fight not without its captain") {
	const auto rules = Read({ { "HordeWaves", "-3" } });
	CHECK(rules.WavesOf(3, false) == 1);
	CHECK(rules.WavesOf(4, true) == 2);
	HordeWaves waves(rules.WavesOf(4, true), 150.f, 0.f);
	CHECK(waves.Next(false, 0) == HordeWaves::Step::Spawn);
	CHECK(waves.IsCaptains());
}

TEST_CASE("How much enemies gain with more players") {
	CHECK(PartyStrength::Health(4, 1.f) == 4.f);
	CHECK(PartyStrength::Health(4, 1.f, 0.f) == 1.f);
	CHECK(PartyStrength::Health(4, 1.f, 2.f) == 7.f);
	CHECK(PartyStrength::Damage(2, 0.5f) == doctest::Approx(1.2f));
	CHECK(PartyStrength::Damage(1, 3.f) == 1.f);
}

TEST_CASE("Better items, up to certainty") {
	const DropOdds middle([] { return 0.5f; });
	CHECK(middle.ItemRarity(18) == SporeNet::PartRarity::Uncommon);
	CHECK(middle.ItemRarity(18, 0.f) == SporeNet::PartRarity::Basic);
	CHECK(middle.ItemRarity(18, 5.f) == SporeNet::PartRarity::Rare);
	CHECK(DropOdds([] { return 0.f; }).ItemRarity(18, 10.f) == SporeNet::PartRarity::Rare); // 12 % ten times is always, even with the lowest roll
	CHECK(CashOutOdds { .rare = 30, .epic = 5 }.Times(2.f).rare == 60);
	CHECK(CashOutOdds { .rare = 30, .epic = 5 }.Times(10.f).rare == 100);
	CHECK(CashOutOdds { .rare = 30, .epic = 5 }.Times(0.f).epic == 0);
}

TEST_CASE("Elites from the level the host says, more often and with more traits") {
	std::vector<EliteTuning::Level> levels(20);
	levels[DirectorTuning::EliteMinionFirstDifficulty] = { .minion = { 0.1f, 1, 1 }, .special = {} };
	levels[DirectorTuning::EliteSpecialFirstDifficulty] = { .minion = { 0.1f, 1, 1 }, .special = { 0.2f, 2, 2 } };
	const EliteTuning tuning(levels);
	CHECK(tuning.ForMinion(1).toSpawn == 0.f);
	CHECK(tuning.ForMinion(1, 1).toSpawn == 0.1f);
	CHECK(tuning.ForSpecial(1, 1).toSpawn == 0.2f);
	CHECK(tuning.ForMinion(5, 9).toSpawn == 0.f); // Later than in the game

	std::mt19937 random(1);
	EliteDraw always(tuning, 1, random, 0.f, { .factor = 50.f, .firstLevel = 1, .moreTraits = 2 });
	CHECK(always.Draw(false) == EliteDraw::Outcome::Elite);
	const std::vector<uint32_t> traits { 1, 2, 3, 4, 5 };
	CHECK(always.DrawAffixes(false, traits).size() == 3);
	CHECK(always.DrawAffixes(false, std::span(traits).first(2)).size() == 2); // There are no more
	EliteDraw never(tuning, 13, random, 1.f, { .factor = 0.f }); // Not even with what the stars add
	for (int i = 0; i < 200; ++i) {
		CHECK(never.Draw(i % 2 == 0) == EliteDraw::Outcome::Common);
	}
}

TEST_CASE("Orbs that bring a hero back, as many and as soon as the host says") {
	ResurrectOrbs none({ .most = 0, .delayMs = 0, .kills = 0 });
	none.HeroDied(0);
	none.EnemyDied();
	CHECK_FALSE(none.Take(1000));

	ResurrectOrbs soon({ .most = 1, .delayMs = 0, .kills = 0 });
	soon.HeroDied(0);
	soon.EnemyDied();
	CHECK(soon.Take(1000));
	soon.HeroDied(2000);
	soon.EnemyDied();
	CHECK_FALSE(soon.Take(3000));
}
