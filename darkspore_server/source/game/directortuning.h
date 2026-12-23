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
}

#endif
