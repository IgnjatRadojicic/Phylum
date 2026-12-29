
// Include
#include "arenamatch.h"

#include "gamerules.h"
#include "level.h"
#include "utils/functions.h"

#include <array>
#include <cmath>
#include <utility>

// Game
namespace Game {
	namespace {
		// EA's list (PVPLevels). A sixth map, verdanth_3_PVP, is not in it.
		constexpr std::array levelNames { "infinity_1_PVP", "zelems_2_PVP", "nocturna_2_PVP", "scaldron_1_PVP", "cryos_2_PVP" };
	}

	ArenaMatch::ArenaMatch(ArenaTeams teams, const std::function<size_t(size_t)>& choose) :
		mTeams(std::move(teams)),
		mRound(static_cast<uint64_t>(std::lround(GameRules::Get().pvpCountdown * 1000.f)), static_cast<uint64_t>(std::lround(GameRules::Get().pvpRest * 1000.f))),
		mLevelName(levelNames.at(choose(levelNames.size()))) {}

	void ArenaMatch::ReadStarts(const Level& level) {
		mStarts = {};
		Markerset markerset;
		if (!level.GetMarkerset(mLevelName + "_design.Markerset", markerset)) {
			return;
		}
		for (const auto part : { ArenaStarts::Part::Waiting, ArenaStarts::Part::Fight }) {
			for (const auto team : { ArenaStarts::Team::First, ArenaStarts::Team::Second }) {
				for (const auto& marker : markerset.GetMarkersByType(utils::hash_id(ArenaStarts::GetNoun(part, team)))) {
					mStarts.Add(part, team, { marker->GetPosition(), marker->GetRotation().z });
				}
			}
		}
	}

	std::optional<ArenaStarts::Place> ArenaMatch::GetStart(ArenaStarts::Part part, int64_t userId) const {
		const auto team = mTeams.GetTeam(userId);
		return team ? mStarts.Get(part, *team, mTeams.GetPlaceInTeam(userId), mScore.GetRound()) : std::nullopt;
	}
}
