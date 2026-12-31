#ifndef _GAME_DIRECTORTUNING_HEADER
#define _GAME_DIRECTORTUNING_HEADER

// Include
#include <cstddef>
#include <cstdint>

// Game
// The spawn director's settings: the values in EA's tuning file (0x3B01D7F6 in ServerData.package). Its
// property ids are hashes of their names, which is where these names come from (docs/director.md).
namespace Game::DirectorTuning {
	// A hero this near makes a spawn point decide. What the name says; the code was only on EA's servers.
	constexpr float DirectorSpawnRadius = 50.f;
	// The squad does well above this share of its health.
	constexpr float DirectorDoingWellPercent = 0.6f;

	// Each member makes the group this much more expensive.
	constexpr float GroupSizeScale = 0.2f;
	constexpr size_t GroupMostMembers = 15; // In code (0x9fd660)

	constexpr float WandererFirstSpawnChance = 0.18f;
	constexpr float WandererBaseSpawnChance = 0.25f;
	constexpr float WandererMultiSpawn = 0.2f;
	constexpr float WandererMultiSpawnThree = 0.3f;
	constexpr float WandererMultiSpawnFour = 0.1f;
	constexpr float SingleSpecialChance = 0.01f;

	constexpr float SpikeGroupChallengeBase = 80.f;
	// The most specials in a spike: any number, two, or one, and otherwise none.
	constexpr float GroupSpecialMaxChance = 0.05f;
	constexpr float GroupSpecialTwoChance = 0.15f;
	constexpr float GroupSpecialOneChance = 0.5f;
	// After this many, the next ones may come from another section too.
	constexpr size_t GroupSpecialSectionLimit = 2;
	constexpr size_t GroupMinionSectionLimit = 4; // Our name; the last two were not recovered
	constexpr size_t GroupMinionNextSectionLimit = 8;

	// Below these no minion and no special is an elite, whatever its table says. Our names: the file has
	// the numbers at 0xAF478C01 and 0x0D57DF60, where the client's code has 13 and 25 until it is read.
	constexpr uint32_t EliteMinionFirstDifficulty = 5;
	constexpr uint32_t EliteSpecialFirstDifficulty = 13;
	constexpr float EliteReplaceSpecialChance = 0.02f;

	// What a wave of the horde with the captain may cost, and how much more each one after the first.
	constexpr float HordeBossChallenge = 150.f;
	constexpr float HordeBossChallengeRamp = 21.f;
	// Of a horde on the way. Not in the file by any name we know: its hordeWaveChallenge (50) and hordeChallengeRamp
	// (20) make waves half as strong as the films show, 60 points in 44 waves (docs/director.md).
	constexpr float HordeOnTheWayChallenge = 150.f;
	// As for a spike, but what counts as any number grows with the difficulty.
	constexpr float HordeSpecialMaxChance = 0.2f;
	constexpr float HordeSpecialTwoChance = 0.05f;
	constexpr float HordeSpecialOneChance = 0.35f;
	constexpr uint32_t HordeSpecialMaxTwo = 9; // Two below this difficulty
	constexpr uint32_t HordeSpecialMaxThree = 21;
	constexpr uint32_t HordeSpecialMaxFour = 33;
	constexpr size_t HordeSpecialSectionLimit = 3;
	constexpr size_t HordeMinionSectionLimit = 7; // Our names, as above
	constexpr size_t HordeMinionNextSectionLimit = 13;

	// Orbs. How much the squad's need counts in choosing between health and mana, against a fixed share.
	constexpr float OrbNeedWeight = 5.f;
	constexpr float OrbBaseWeight = 2.f;
	constexpr uint64_t ResurrectOrbDelayMs = 30000;
	constexpr uint32_t ResurrectOrbKills = 20;
	constexpr uint32_t ResurrectOrbLimit = 3;
	// What one gives, of the most a hero can have.
	constexpr float HealthOrbPercentage = 0.1f;
	constexpr float ManaOrbPercentage = 0.1f;
	constexpr float ResurrectOrbPercentage = 0.5f;

	// How much more a thing is worth in orbs at a difficulty. The game's table has 72 times the same.
	constexpr float OrbDifficultyScale(uint32_t difficulty) {
		return difficulty >= 1 && difficulty <= 72 ? 5.f : 1.f;
	}

	// How many waves the horde with the captain has at a difficulty: 4 on 1-1, up to 7.
	uint32_t HordeWaveCount(uint32_t difficulty);

	// One on the way there is shorter, by one wave or two. Seen in films of 13 levels, always 3 or 4 where the
	// captain's has 5.
	constexpr uint32_t HordeWavesFewerLeast = 1;
	constexpr uint32_t HordeWavesFewerMost = 2;

	// Hordes on the way come once this level is finished, on all levels. The game's film between 1-2 and 1-3 introduces the
	// Mutation Agents that come with them. EA's own rule ran on its servers.
	constexpr uint32_t HordesOnTheWayAfter = 2;
}

#endif
