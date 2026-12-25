
// Include
#include "arenateams.h"

#include <algorithm>
#include <charconv>
#include <ranges>
#include <utility>

// Game
namespace Game {
	namespace {
		constexpr std::pair<const char*, ArenaTeams::Team> places[] {
			{ "CustomTeam11", ArenaTeams::Team::First }, { "CustomTeam12", ArenaTeams::Team::First },
			{ "CustomTeam21", ArenaTeams::Team::Second }, { "CustomTeam22", ArenaTeams::Team::Second }
		};

		std::optional<int64_t> ReadNumber(const std::string& text) {
			int64_t number = 0;
			const auto end = text.data() + text.size();
			const auto [rest, error] = std::from_chars(text.data(), end, number);
			return error == std::errc() && rest == end ? std::optional(number) : std::nullopt;
		}
	}

	std::optional<ArenaTeams> ArenaTeams::Read(const std::map<std::string, std::string>& attributes, const std::vector<int64_t>& players) {
		ArenaTeams teams;
		for (const auto& [name, team] : places) {
			const auto attribute = attributes.find(name);
			if (attribute == attributes.end() || attribute->second.empty()) {
				continue; // A free place
			}
			const auto userId = ReadNumber(attribute->second);
			if (!userId || !std::ranges::contains(players, *userId) || !teams.mTeams.emplace(*userId, team).second) {
				return std::nullopt;
			}
		}
		const auto has = [&](Team team) { return std::ranges::contains(std::views::values(teams.mTeams), team); };
		if (teams.mTeams.size() != players.size() || !has(Team::First) || !has(Team::Second)) {
			return std::nullopt;
		}
		return teams;
	}

	std::optional<ArenaTeams::Team> ArenaTeams::GetTeam(int64_t userId) const {
		const auto found = mTeams.find(userId);
		return found != mTeams.end() ? std::optional(found->second) : std::nullopt;
	}

	uint32_t ArenaTeams::GetPlaceInTeam(int64_t userId) const {
		const auto team = GetTeam(userId);
		return static_cast<uint32_t>(std::ranges::count_if(mTeams, [&](const auto& entry) { return entry.first < userId && entry.second == team; }));
	}
}
