#ifndef _GAME_ELITES_HEADER
#define _GAME_ELITES_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

// pugixml
namespace pugi {
	class xml_node;
}

// Game
namespace Game {
	// EliteTuning
	// How often a difficulty has elites and how many affixes they get (EliteNPCGlobals).
	class EliteTuning {
		public:
			struct Chance {
				float toSpawn = 0.f;
				uint32_t minAffixes = 0;
				uint32_t maxAffixes = 0;
			};
			struct Level {
				Chance minion;
				Chance special;
			};

			EliteTuning() = default;
			explicit EliteTuning(std::vector<Level> levels);

			static EliteTuning FromXml(const pugi::xml_node& root);
			// The game's own, read once.
			static const EliteTuning& Game();

			// None at all below the difficulty elites start at.
			// firstLevel is where the host lets them start, 0 for where the game does. Before that one there is no chance in the table, so the first counts.
			Chance ForMinion(uint32_t difficulty, uint32_t firstLevel = 0) const;
			Chance ForSpecial(uint32_t difficulty, uint32_t firstLevel = 0) const;

		private:
			Level At(uint32_t difficulty) const;

		private:
			std::vector<Level> mLevels;
	};

	// EliteDraw
	// Decides whether an enemy comes as an elite, as the client's director does (0x9fe7d0).
	class EliteDraw {
		public:
			enum class Outcome { Common, Elite, EliteMinionInstead };

			// What the host has made of it (GameRules).
			struct Changes {
				float factor = 1.f;
				uint32_t firstLevel = 0;
				uint32_t moreTraits = 0;
			};

			EliteDraw(const EliteTuning& tuning, uint32_t difficulty, std::mt19937& random, float extraChance = 0.f) : EliteDraw(tuning, difficulty, random, extraChance, Changes()) {}
			EliteDraw(const EliteTuning& tuning, uint32_t difficulty, std::mt19937& random, float extraChance, Changes changes);

			Outcome Draw(bool isSpecial);
			// That many of the affixes, each once.
			std::vector<uint32_t> DrawAffixes(bool isSpecial, std::span<const uint32_t> affixes);

		private:
			float Roll();

		private:
			EliteTuning::Chance mMinion;
			EliteTuning::Chance mSpecial;
			bool mIsSpecialReplaceable = false;
			float mExtraChance = 0.f;
			Changes mChanges;
			std::mt19937& mRandom;
	};
}

#endif
