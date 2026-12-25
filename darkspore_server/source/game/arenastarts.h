
#ifndef _GAME_ARENASTARTS_HEADER
#define _GAME_ARENASTARTS_HEADER

// Include
#include "arenascore.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/glm.hpp>

// Game
namespace Game {
	// ArenaStarts
	// Where the heroes of a PvP map stand. Each team waits out the countdown on a platform of its own, and is then put
	// down near the other one. The map marks them: SpawnPoint_Team1 and 2 are the platforms, 3 and 4 the places to fight.
	class ArenaStarts {
		public:
			using Team = ArenaScore::Team;
			enum class Part : uint8_t { Waiting, Fight };

			struct Place {
				glm::vec3 position {};
				float degrees = 0.f; // Which way they look
			};

			static std::string GetNoun(Part part, Team team);

			void Add(Part part, Team team, const Place& place);

			// For the player who is the `member`th of their team. `turn` changes from round to round, so that they do not
			// always stand in the same place. Nothing on a map without such places.
			std::optional<Place> Get(Part part, Team team, uint32_t member, uint32_t turn = 0) const;

		private:
			std::array<std::array<std::vector<Place>, 2>, 2> mPlaces;
	};
}

#endif
