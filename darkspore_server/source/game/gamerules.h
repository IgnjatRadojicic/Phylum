
#ifndef _GAME_GAMERULES_HEADER
#define _GAME_GAMERULES_HEADER

// Include
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

// Game
namespace Game {
	// GameRules
	// What the host of a server may change about the game (docs/gamerules.md). Every value here is as EA had it, or as we have found it. The launcher
	// knows the same names and limits (GameRules.cs), and what is out of them is brought back into them here once more.
	struct GameRules {
		// Rewards. These are factors
		float experience = 1.f;
		float dna = 1.f;
		float itemChance = 1.f;
		float crystalChance = 1.f;
		float itemRarity = 1.f;
		float runRewards = 1.f; // How good the items at the end of a run are
		bool dailyBonus = true;

		// Enemies. Factors as well
		float enemyHealth = 1.f;
		float enemyDamage = 1.f; // And what they heal
		float groupSize = 1.f;
		float wanderers = 1.f;
		float partyStrength = 1.f; // How much of what enemies gain with each further player

		// Elites
		float elites = 1.f;
		uint32_t eliteFirstLevel = 0; // 0 is as in the game: minions from 2-1 on, specials from 4-1 on
		uint32_t eliteTraits = 0; // So many more

		// Hordes
		int32_t hordeWaves = 0; // So many more, or fewer
		float hordeStrength = 1.f;
		float hordePause = 1.8f; // In seconds

		// Help in a level
		float orbs = 1.f;
		float orbHealing = 1.f;
		uint32_t revivals = 3; // Orbs in a level that bring a hero back
		float revivalDelay = 30.f; // Seconds after the death
		uint32_t revivalKills = 20; // And so many enemies after it

		// PvP
		bool pvp = true;
		bool pvpBots = true;
		float pvpDna = 1.f;
		float pvpCountdown = 9.17f; // In seconds. The client starts its film of it when 5.17 are left
		float pvpRest = 5.f;

		// New players
		bool skipTutorial = false;
		uint32_t startDna = 0;
		bool everythingUnlocked = false;

		// What the server says to whoever arrives. Empty for nothing
		std::string welcome;

		// value gives what the host has chosen for a name, or nothing.
		static GameRules Read(const std::function<std::string(std::string_view)>& value);
		// Those of this server, read once. They are there before any game starts.
		static const GameRules& Get();

		// Waves of a horde that would have this many. A final fight keeps two: its captain comes with the last but one.
		uint32_t WavesOf(uint32_t usual, bool isFinale) const;
	};
}

#endif
