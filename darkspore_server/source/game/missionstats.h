
#ifndef _GAME_MISSIONSTATS_HEADER
#define _GAME_MISSIONSTATS_HEADER

// Include
#include "earnings.h"
#include "raknet/types.h"
#include "sporenet/playerstats.h"

#include <array>
#include <cstdint>

// Game
namespace Game {
	class Object;
	enum class NpcType : uint32_t;

	// MissionStats
	// What each player did in a level, for the results screen and the player's own statistics. What a pet does counts for
	// its player.
	class MissionStats {
		public:
			using Players = std::array<RakNet::PlanetData, 4>;

			MissionStats();

			void Damaged(const Object* attacker, const Object& victim, float amount);
			void Healed(const Object* healer, const Object& target, float amount);
			void Killed(const Object* killer, const Object& victim);
			void FoundDNA(uint8_t player, uint32_t amount);

			const Players& GetPlayers() const;
			const PlayerEarnings& GetEarnings() const { return mEarnings; }

			// What the player did since the last call, up to this moment of the level.
			SporeNet::PlayerStats Take(uint8_t player, uint32_t levelSeconds);

			// The player it fights for, or 0xFF.
			static uint8_t PlayerOf(const Object* object);

		private:
			// Nowhere for an object that is nobody's.
			RakNet::PlanetData* Of(const Object* object);
			static void CountKill(SporeNet::PlayerStats& deeds, NpcType type);

		private:
			Players mPlayers {};
			PlayerEarnings mEarnings {};

			// Not taken yet
			std::array<SporeNet::PlayerStats, 4> mDeeds {};
			std::array<uint32_t, 4> mTakenAt {};
	};
}

#endif
