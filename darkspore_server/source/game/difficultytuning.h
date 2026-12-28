
#ifndef _GAME_DIFFICULTYTUNING_HEADER
#define _GAME_DIFFICULTYTUNING_HEADER

// Include
#include <cstdint>
#include <vector>

namespace pugi {
	class xml_node;
}

// Game
namespace Game {
	// DifficultyTuning
	// Values from the game's DifficultyTuning file that change with difficulty. The difficulty
	// is the level number, counted the way the chain counts levels: 1 is 1-1, 5 is 2-1.
	class DifficultyTuning {
		public:
			// One value for each difficulty, from 1 on. Outside a table the nearest end counts.
			struct Tables {
				std::vector<float> ratingConversion;
				std::vector<float> health;
				std::vector<float> damage;
			};

			// What each star adds after the last level (StarModeHealthMult and its neighbours).
			struct Stars {
				float healthFactor = 1.f;
				float damageFactor = 1.f;
				float eliteChance = 0.f;
			};

			DifficultyTuning() = default;
			explicit DifficultyTuning(Tables tables);
			DifficultyTuning(Tables tables, Stars stars);

			// Reads the <difficultytuning> root of the game's file.
			static DifficultyTuning FromXml(const pugi::xml_node& root);

			// data/serverdata/difficultytuning, read on first use.
			static const DifficultyTuning& Game();

			// Rating points that make one percent (nTuning.DefenseRatingPerPercent), 0 without a table.
			float GetRatingConversion(uint32_t difficulty) const;

			// What the health and the damage or healing of anything but a hero are multiplied by.
			// 1 without a table. Each star is a factor on top (0x9e2430, 0x9e5a20).
			float GetHealthMultiplier(uint32_t difficulty, uint32_t stars = 0) const;
			float GetDamageMultiplier(uint32_t difficulty, uint32_t stars = 0) const;

			// Added to the chance that an enemy is an elite (0x9fe7d0).
			float GetExtraEliteChance(uint32_t stars) const;

		private:
			Tables mTables;
			Stars mStars;
	};
}

#endif
