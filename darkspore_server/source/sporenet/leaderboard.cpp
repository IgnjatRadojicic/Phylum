
// Include
#include "leaderboard.h"

#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

// SporeNet
namespace SporeNet {
	namespace {
		struct Column {
			std::string_view name;
			std::string_view sortBy; // Empty: the page does not sort by it
			double (*value)(const LeaderboardEntry&);
			std::string (*text)(const LeaderboardEntry&);
		};

		uint64_t Kills(const LeaderboardEntry& player) {
			return player.stats.minionKills + player.stats.specialKills + player.stats.bossKills;
		}

		double Ratio(const LeaderboardEntry& player) {
			return static_cast<double>(Kills(player)) / static_cast<double>(std::max<uint64_t>(player.stats.pve.deaths, 1));
		}

		std::string Whole(double value) {
			return std::to_string(std::llround(value));
		}

		// The page takes the level from the upper half and the stars from the lower. No level done with stars it would
		// call 0-4, so that is 1-1 as well.
		uint32_t Progress(const LeaderboardEntry& player) {
			return std::max(player.progression, 1u) << 16 | (player.starLevel & 0xFFFF);
		}

		using Entry = const LeaderboardEntry&;

		constexpr std::array<Column, 7> campaign {{
			{ "progression", "progression", [](Entry p) { return static_cast<double>(Progress(p)); }, [](Entry p) { return std::to_string(Progress(p)); } },
			{ "xp", "xp", [](Entry p) { return static_cast<double>(p.xp); }, [](Entry p) { return std::to_string(p.xp); } },
			{ "totalKills", "kills", [](Entry p) { return static_cast<double>(Kills(p)); }, [](Entry p) { return std::to_string(Kills(p)); } },
			{ "deaths", "", [](Entry p) { return static_cast<double>(p.stats.pve.deaths); }, [](Entry p) { return std::to_string(p.stats.pve.deaths); } },
			{ "killDeathRatio", "ratio", Ratio, [](Entry p) { return PlayerStats::Ratio(Kills(p), p.stats.pve.deaths); } },
			{ "damageMax", "damage", [](Entry p) { return p.stats.pve.damageMax; }, [](Entry p) { return Whole(p.stats.pve.damageMax); } },
			{ "healingMax", "healing", [](Entry p) { return p.stats.pve.healingMax; }, [](Entry p) { return Whole(p.stats.pve.healingMax); } },
		}};

		constexpr std::array<Column, 4> arena {{
			{ "wins", "pvp_wins", [](Entry p) { return static_cast<double>(p.stats.wins); }, [](Entry p) { return std::to_string(p.stats.wins); } },
			{ "playerKills", "pvp_kills", [](Entry p) { return static_cast<double>(p.stats.playerKills); }, [](Entry p) { return std::to_string(p.stats.playerKills); } },
			{ "damageMax", "pvp_damage", [](Entry p) { return p.stats.pvp.damageMax; }, [](Entry p) { return Whole(p.stats.pvp.damageMax); } },
			{ "healingMax", "pvp_healing", [](Entry p) { return p.stats.pvp.healingMax; }, [](Entry p) { return Whole(p.stats.pvp.healingMax); } },
		}};

		template<size_t Size>
		void WriteColumns(pugi::xml_node& response, std::vector<LeaderboardEntry> players, const std::array<Column, Size>& columns,
			std::string_view sortBy, uint32_t start, uint32_t count, int64_t centeredOn
		) {
			const auto wanted = std::ranges::find_if(columns, [&](const Column& column) { return !column.sortBy.empty() && column.sortBy == sortBy; });
			const auto& order = wanted != columns.end() ? *wanted : columns.front();
			std::ranges::stable_sort(players, [&](const auto& first, const auto& second) { return order.value(first) > order.value(second); });

			if (const auto self = std::ranges::find(players, centeredOn, &LeaderboardEntry::id); centeredOn != 0 && self != players.end()) {
				const auto place = static_cast<uint32_t>(self - players.begin());
				start = place > count / 2 ? place - count / 2 : 0;
			}
			const auto first = std::min<size_t>(start, players.size());
			const auto last = std::min<size_t>(first + count, players.size());

			auto names = response.append_child("stats");
			for (const auto& column : columns) {
				utils::xml_add_text_node(names, "stat", std::string(column.name));
			}
			utils::xml_add_text_node(response, "count", static_cast<uint32_t>(last - first));

			auto list = response.append_child("players");
			for (size_t i = first; i < last; ++i) {
				auto node = list.append_child("player");
				utils::xml_add_text_node(node, "id", players[i].id);
				utils::xml_add_text_node(node, "name", players[i].name);
				auto values = node.append_child("stats");
				for (const auto& column : columns) {
					utils::xml_add_text_node(values, std::string(column.name), column.text(players[i]));
				}
			}
		}
	}

	Leaderboard::Leaderboard(std::vector<LeaderboardEntry> players) : mPlayers(std::move(players)) {}

	void Leaderboard::Write(pugi::xml_node& response, std::string_view sortBy, uint32_t start, uint32_t count, int64_t centeredOn) const {
		if (sortBy.starts_with("pvp")) {
			WriteColumns(response, mPlayers, arena, sortBy, start, count, centeredOn);
		} else {
			WriteColumns(response, mPlayers, campaign, sortBy, start, count, centeredOn);
		}
	}
}
