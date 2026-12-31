#ifndef _GAME_LEVEL_LAYOUT_HEADER
#define _GAME_LEVEL_LAYOUT_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// Game
namespace Game::LevelLayout {
	// One of a level's marker sets: sets that share a group are alternatives, and a level uses one.
	struct Option {
		uint32_t group = 0;
		float weight = 1.f;
	};

	// The sets a level uses with this seed, as indices into options: first every set without a group,
	// then one of each group. The client makes the same choice from the same seed (0x9d6340), so both
	// sides place the same obelisks, objects and spawn points.
	std::vector<size_t> Select(std::span<const Option> options, uint32_t seed);

	// Whether the client would replace this seed with one of its own (0x9bdbb0, 0xae5280), and so
	// choose sets the server does not know of.
	bool IsAutomatic(uint32_t seed);

	// A new seed that both sides can use.
	uint32_t RollSeed();
	// One whose layout will do. After a hundred that will not, any.
	uint32_t RollSeed(const std::function<bool(uint32_t seed)>& willDo);
}

#endif
