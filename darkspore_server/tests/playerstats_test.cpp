// Include
#include <doctest/doctest.h>

#include "sporenet/playerstats.h"

#include <ostream>
#include <string>

using SporeNet::PlayerStats;

namespace {
	PlayerStats OneLevel() {
		PlayerStats stats;
		stats.pve.seconds = 90;
		stats.pve.deaths = 2;
		stats.pve.Hit(10);
		stats.pve.Hit(40.4);
		stats.pve.Hit(5);
		stats.pve.Heal(7);
		stats.minionKills = 5;
		stats.specialKills = 2;
		stats.bossKills = 1;
		return stats;
	}
}

TEST_CASE("levels add up, and the biggest hit stays the biggest") {
	auto stats = OneLevel();
	PlayerStats second;
	second.pve.seconds = 30;
	second.pve.Hit(20);
	stats.Add(second);

	CHECK(stats.pve.seconds == 120);
	CHECK(stats.pve.damageDealt == doctest::Approx(75.4));
	CHECK(stats.pve.damageMax == doctest::Approx(40.4));
	CHECK(stats.pve.healingMax == doctest::Approx(7));
	CHECK(stats.minionKills == 5);
}

TEST_CASE("a player's statistics come back from the save") {
	pugi::xml_document save;
	auto user = save.append_child("user");
	auto written = OneLevel();
	written.wins = 3;
	written.pvp.deaths = 4;
	written.Write(user);

	PlayerStats read;
	read.Read(user);
	CHECK(read.pve.seconds == 90);
	CHECK(read.pve.deaths == 2);
	CHECK(read.pve.damageMax == doctest::Approx(40.4));
	CHECK(read.specialKills == 2);
	CHECK(read.wins == 3);
	CHECK(read.pvp.deaths == 4);
}

TEST_CASE("a save from before there were statistics starts at nothing") {
	pugi::xml_document save;
	PlayerStats read;
	read.Read(save.append_child("user"));
	CHECK(read.pve.seconds == 0);
	CHECK(read.minionKills == 0);
}

TEST_CASE("the profile page gets every line of its list, with a value") {
	pugi::xml_document answer;
	auto stats = answer.append_child("stats");
	OneLevel().WriteProfile(stats, 1234);

	// The names that playerprofile.html has a text for
	for (const std::string mode : { "pve_", "pvp_" }) {
		for (const auto name : { "playTime", "deaths", "killDeathRatio", "damageDealt", "damageTaken", "damageMax", "healing", "healingReceived", "healingMax" }) {
			CAPTURE(mode + name);
			CHECK(stats.child((mode + name).c_str()).text().get() != std::string());
		}
	}
	for (const auto name : { "pve_xp", "pve_minionKills", "pve_specialKills", "pve_bossKills", "pvp_wins", "pvp_losses", "pvp_winLossRatio", "pvp_playerKills", "wins" }) {
		CAPTURE(name);
		CHECK(stats.child(name).text().get() != std::string());
	}
	CHECK(stats.child("pve_totalKills").text().as_int() == 8);
	CHECK(stats.child("pve_killDeathRatio").text().get() == std::string("4.00"));
	CHECK(stats.child("pve_damageMax").text().get() == std::string("40"));
	CHECK(stats.child("pve_xp").text().as_int() == 1234);
}

TEST_CASE("play time and ratios are written to be read") {
	CHECK(PlayerStats::PlayTime(0) == "0h 00m 00s");
	CHECK(PlayerStats::PlayTime(3 * 3600 + 4 * 60 + 5) == "3h 04m 05s");
	CHECK(PlayerStats::Ratio(5, 0) == "5.00");
	CHECK(PlayerStats::Ratio(1, 3) == "0.33");
}
