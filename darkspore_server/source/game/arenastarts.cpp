
// Include
#include "arenastarts.h"

#include <cmath>
#include <format>

// Game
namespace Game {
	namespace {
		size_t IndexOf(ArenaStarts::Team team) {
			return team == ArenaStarts::Team::First ? 0 : 1;
		}
	}

	std::string ArenaStarts::GetNoun(Part part, Team team) {
		return std::format("SpawnPoint_Team{}.Noun", (part == Part::Waiting ? 1 : 3) + IndexOf(team));
	}

	void ArenaStarts::Add(Part part, Team team, const Place& place) {
		mPlaces[static_cast<size_t>(part)][IndexOf(team)].push_back(place);
	}

	std::optional<ArenaStarts::Place> ArenaStarts::Get(Part part, Team team, uint32_t member, uint32_t turn) const {
		const auto& places = mPlaces[static_cast<size_t>(part)][IndexOf(team)];
		if (places.empty()) {
			return std::nullopt;
		}
		auto place = places[(member + turn) % places.size()];
		// One map (nocturna_2) has a single place for a whole team: they stand side by side. How far is Darkspin's.
		if (const auto row = member / places.size(); row != 0) {
			constexpr float apart = 3.f;
			const float angle = glm::radians(place.degrees);
			place.position += glm::vec3(-std::sin(angle), std::cos(angle), 0.f) * (apart * static_cast<float>(row));
		}
		return place;
	}
}
