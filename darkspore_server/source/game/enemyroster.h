#ifndef _GAME_ENEMYROSTER_HEADER
#define _GAME_ENEMYROSTER_HEADER

// Include
#include <array>
#include <cstdint>
#include <random>
#include <vector>

// Game
namespace Game {
	// One kind of enemy a level can use.
	struct EnemyKind {
		uint32_t noun = 0;
		bool isHordeLegal = true;
	};

	// EnemyRoster
	// The few kinds of enemy one run of a level uses, and which of them each of its three sections does.
	// Drawn as the client's director draws them (Darkspore.exe 0x9fc150, 0x9fc430).
	class EnemyRoster {
		public:
			enum class Section { A, B, C, Any };

			// Kinds that fit the level's difficulty.
			struct Pool {
				std::vector<EnemyKind> minions;
				std::vector<EnemyKind> specials;
			};

			struct Pools {
				Pool level;
				Pool planet;
				Pool primary;   // The planet's own creature type
				Pool secondary; // Another type, for the harder difficulties
			};

			EnemyRoster() = default;

			static EnemyRoster Draw(const Pools& pools, uint32_t difficulty, std::mt19937& random);
			// With the kinds already chosen.
			static EnemyRoster Split(std::vector<EnemyKind> minions, std::vector<EnemyKind> specials, std::mt19937& random);

			const std::vector<EnemyKind>& GetMinions(Section section) const;
			const std::vector<EnemyKind>& GetSpecials(Section section) const;

			// C comes round to A again, and Any stays.
			static Section Next(Section section);

		private:
			struct Kinds {
				std::vector<EnemyKind> minions;
				std::vector<EnemyKind> specials;
			};

			const Kinds& At(Section section) const;

		private:
			std::array<Kinds, 4> mSections;
	};
}

#endif
