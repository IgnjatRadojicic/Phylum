
#ifndef _GAME_MISSIONSTATS_HEADER
#define _GAME_MISSIONSTATS_HEADER

// Include
#include "raknet/types.h"

#include <array>
#include <cstdint>

// Game
namespace Game {
	class Object;

	// MissionStats
	// What each player did in a level, for the results screen. What a pet does counts for its player.
	class MissionStats {
		public:
			using Players = std::array<RakNet::PlanetData, 4>;

			MissionStats();

			void Damaged(const Object* attacker, const Object& victim, float amount);
			void Healed(const Object* healer, const Object& target, float amount);
			void Killed(const Object* killer, const Object& victim);

			const Players& GetPlayers() const;

			// The player it fights for, or 0xFF.
			static uint8_t PlayerOf(const Object* object);

		private:
			// Nowhere for an object that is nobody's.
			RakNet::PlanetData* Of(const Object* object);

		private:
			Players mPlayers {};
	};
}

#endif
