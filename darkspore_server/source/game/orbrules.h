#ifndef _GAME_ORBRULES_HEADER
#define _GAME_ORBRULES_HEADER

// Include
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

// Game
namespace Game {
	enum class OrbKind : uint8_t {
		Health,
		Mana,
		Resurrect
	};

	// What a hero has left, from 0 to 1.
	struct HeroReserves {
		float health = 1.f;
		float mana = 1.f;
	};

	// How many orbs something worth this much drops (Darkspore.exe 0x9ce140): one for each full 100, and
	// the rest is the chance of one more. roll gives a number from 0 up to 100.
	uint32_t CountOrbs(int32_t worth, const std::function<float()>& roll);

	// The chance that an orb is one for health, not mana: the more so, the more the squad lacks it (0x9fb360).
	float HealthOrbChance(const std::vector<HeroReserves>& heroes);

	// ResurrectOrbs
	// When a health orb is one that brings a hero back instead (0x9faf90): some time and some kills after a
	// hero died, once for a death, and only so many in a level.
	class ResurrectOrbs {
		public:
			struct Limits {
				uint32_t most; // In a level
				uint64_t delayMs;
				uint32_t kills;
			};
			// Without any, the game's own.
			ResurrectOrbs();
			explicit ResurrectOrbs(const Limits& limits) : mLimits(limits) {}

			void HeroDied(uint64_t now);
			void EnemyDied();

			// Whether the next health orb is one; it then counts as given.
			bool Take(uint64_t now);

		private:
			Limits mLimits;
			std::optional<uint64_t> mDeathTime;
			uint32_t mKills = 0;
			uint32_t mKillsAtDeath = 0;
			uint32_t mGiven = 0;
	};
}

#endif
