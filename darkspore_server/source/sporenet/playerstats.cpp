
// Include
#include "playerstats.h"

#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <format>

// SporeNet
namespace SporeNet {
	namespace {
		using utils::xml_add_text_node;

		void WriteTotals(pugi::xml_node& node, const std::string& mode, const CombatTotals& totals) {
			xml_add_text_node(node, mode + "_seconds", totals.seconds);
			xml_add_text_node(node, mode + "_deaths", totals.deaths);
			xml_add_text_node(node, mode + "_damageDealt", totals.damageDealt);
			xml_add_text_node(node, mode + "_damageTaken", totals.damageTaken);
			xml_add_text_node(node, mode + "_damageMax", totals.damageMax);
			xml_add_text_node(node, mode + "_healing", totals.healing);
			xml_add_text_node(node, mode + "_healingReceived", totals.healingReceived);
			xml_add_text_node(node, mode + "_healingMax", totals.healingMax);
		}

		CombatTotals ReadTotals(const pugi::xml_node& node, const std::string& mode) {
			const auto child = [&](const char* name) { return node.child((mode + name).c_str()).text(); };
			return {
				.seconds = child("_seconds").as_ullong(),
				.deaths = child("_deaths").as_ullong(),
				.damageDealt = child("_damageDealt").as_double(),
				.damageTaken = child("_damageTaken").as_double(),
				.damageMax = child("_damageMax").as_double(),
				.healing = child("_healing").as_double(),
				.healingReceived = child("_healingReceived").as_double(),
				.healingMax = child("_healingMax").as_double()
			};
		}

		void ShowAmounts(pugi::xml_node& node, const std::string& mode, const CombatTotals& totals) {
			const auto show = [&](const char* name, double amount) { xml_add_text_node(node, mode + name, std::format("{:.0f}", amount)); };
			show("_damageDealt", totals.damageDealt);
			show("_damageTaken", totals.damageTaken);
			show("_damageMax", totals.damageMax);
			show("_healing", totals.healing);
			show("_healingReceived", totals.healingReceived);
			show("_healingMax", totals.healingMax);
		}
	}

	// CombatTotals
	void CombatTotals::Hit(double amount) {
		damageDealt += amount;
		damageMax = std::max(damageMax, amount);
	}

	void CombatTotals::Heal(double amount) {
		healing += amount;
		healingMax = std::max(healingMax, amount);
	}

	void CombatTotals::Add(const CombatTotals& more) {
		seconds += more.seconds;
		deaths += more.deaths;
		damageDealt += more.damageDealt;
		damageTaken += more.damageTaken;
		damageMax = std::max(damageMax, more.damageMax);
		healing += more.healing;
		healingReceived += more.healingReceived;
		healingMax = std::max(healingMax, more.healingMax);
	}

	// PlayerStats
	void PlayerStats::Add(const PlayerStats& more) {
		pve.Add(more.pve);
		minionKills += more.minionKills;
		specialKills += more.specialKills;
		bossKills += more.bossKills;

		pvp.Add(more.pvp);
		wins += more.wins;
		losses += more.losses;
		playerKills += more.playerKills;
	}

	void PlayerStats::Read(const pugi::xml_node& user) {
		const auto node = user.child("stats");
		pve = ReadTotals(node, "pve");
		minionKills = node.child("pve_minionKills").text().as_ullong();
		specialKills = node.child("pve_specialKills").text().as_ullong();
		bossKills = node.child("pve_bossKills").text().as_ullong();

		pvp = ReadTotals(node, "pvp");
		wins = node.child("pvp_wins").text().as_ullong();
		losses = node.child("pvp_losses").text().as_ullong();
		playerKills = node.child("pvp_playerKills").text().as_ullong();
	}

	void PlayerStats::Write(pugi::xml_node& user) const {
		auto node = user.append_child("stats");
		WriteTotals(node, "pve", pve);
		xml_add_text_node(node, "pve_minionKills", minionKills);
		xml_add_text_node(node, "pve_specialKills", specialKills);
		xml_add_text_node(node, "pve_bossKills", bossKills);

		WriteTotals(node, "pvp", pvp);
		xml_add_text_node(node, "pvp_wins", wins);
		xml_add_text_node(node, "pvp_losses", losses);
		xml_add_text_node(node, "pvp_playerKills", playerKills);
	}

	void PlayerStats::WriteProfile(pugi::xml_node& stats, uint32_t xp) const {
		const auto kills = minionKills + specialKills + bossKills;
		xml_add_text_node(stats, "pve_playTime", PlayTime(pve.seconds));
		xml_add_text_node(stats, "pve_xp", xp);
		xml_add_text_node(stats, "pve_minionKills", minionKills);
		xml_add_text_node(stats, "pve_specialKills", specialKills);
		xml_add_text_node(stats, "pve_bossKills", bossKills);
		xml_add_text_node(stats, "pve_totalKills", kills);
		xml_add_text_node(stats, "pve_deaths", pve.deaths);
		xml_add_text_node(stats, "pve_killDeathRatio", Ratio(kills, pve.deaths));
		ShowAmounts(stats, "pve", pve);

		xml_add_text_node(stats, "pvp_playTime", PlayTime(pvp.seconds));
		xml_add_text_node(stats, "pvp_wins", wins);
		xml_add_text_node(stats, "pvp_losses", losses);
		xml_add_text_node(stats, "pvp_winLossRatio", Ratio(wins, losses));
		xml_add_text_node(stats, "pvp_playerKills", playerKills);
		xml_add_text_node(stats, "pvp_deaths", pvp.deaths);
		xml_add_text_node(stats, "pvp_killDeathRatio", Ratio(playerKills, pvp.deaths));
		ShowAmounts(stats, "pvp", pvp);

		// The overview's own line
		xml_add_text_node(stats, "wins", wins);
	}

	std::string PlayerStats::PlayTime(uint64_t seconds) {
		return std::format("{}h {:02}m {:02}s", seconds / 3600, seconds / 60 % 60, seconds % 60);
	}

	std::string PlayerStats::Ratio(uint64_t first, uint64_t second) {
		return std::format("{:.2f}", static_cast<double>(first) / static_cast<double>(std::max<uint64_t>(second, 1)));
	}
}
