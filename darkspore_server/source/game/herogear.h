
#ifndef _GAME_HEROGEAR_HEADER
#define _GAME_HEROGEAR_HEADER

// Include
#include "itemstats.h"

#include <span>
#include <utility>

// Game
namespace Game {
	// HeroGear
	// What everything a hero wears gives together (Darkspore.exe 0x9e2800, docs/items.md).
	class HeroGear {
		public:
			static constexpr size_t mostItems = 6;

			HeroGear() = default;
			// Items past the sixth count for nothing.
			explicit HeroGear(std::span<const MeasuredItem> items);

			const AttributeValues& GetValues() const { return mValues; }
			float GetValue(AttributeType type) const { return mValues[static_cast<size_t>(type)]; }

			// The hero's own damage with the weapon worn.
			std::pair<float, float> GetWeaponDamage(float least, float most) const;

			// How far the ship's stat upgrades raise a class's limits, by how many are bought.
			static float LimitScale(uint32_t upgrades);

		private:
			AttributeValues mValues {};
			float mWeaponScale = 1;
	};
}

#endif
