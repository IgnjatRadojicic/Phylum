#ifndef _GAME_EFFECTLIST_HEADER
#define _GAME_EFFECTLIST_HEADER

// Include
#include <array>
#include <cstdint>
#include <optional>

// Game
namespace Game {
	// EffectList
	// The lasting effects on one object. The client has 16 places for them (0xa0b410) and ignores the removal
	// of any other (0x506d90). An effect that plays once takes no place.
	class EffectList {
		public:
			static constexpr uint8_t PlaceCount = 16;

			// The place it got, or nothing when all are taken: the effect is then not shown at all.
			std::optional<uint8_t> Add(uint32_t effect);

			// Takes the copy at the lowest place (0xa01330) and gives that place.
			std::optional<uint8_t> Remove(uint32_t effect);
			bool RemoveAt(uint8_t place);

		private:
			std::array<uint32_t, PlaceCount> mEffects {}; // 0 is a free place
	};
}

#endif
