
// Include
#include "herogear.h"

#include <algorithm>
#include <cmath>

// Game
namespace Game {
	HeroGear::HeroGear(std::span<const MeasuredItem> items) {
		float weaponScale = 0;
		for (const auto& item : items.first(std::min(items.size(), mostItems))) {
			const auto values = ItemStats::Of(item);
			std::ranges::transform(mValues, values, mValues.begin(), std::plus<float>());
			if (item.slot == ItemSlot::Weapon) {
				weaponScale = std::max(weaponScale, ItemStats::WeaponScale(item.level));
			}
			if (item.power) {
				mPowers.push_back(*item.power);
			}
		}
		mWeaponScale = weaponScale > 0 ? weaponScale : 1.f;

		// Property 0x93B7E2B5 limits this one alone: a hero can at most run twice as fast.
		auto& speed = mValues[static_cast<size_t>(AttributeType::MovementSpeedBuff)];
		speed = std::min(speed, 1.f);
	}

	std::pair<float, float> HeroGear::GetWeaponDamage(float least, float most) const {
		const auto worn = [&](float damage, AttributeType flat, AttributeType percent) {
			return std::trunc((std::trunc(damage * mWeaponScale) + GetValue(flat)) * std::max(0.f, 1 + GetValue(percent)));
		};
		least = std::max(0.f, worn(least, AttributeType::MinWeaponDamage, AttributeType::MinWeaponDamagePercent));
		most = worn(most, AttributeType::MaxWeaponDamage, AttributeType::MaxWeaponDamagePercent);
		return { least, std::max(least, most) };
	}

	uint32_t HeroGear::GetAbilityRank(uint32_t ability) const {
		uint32_t rank = 1;
		for (const auto& power : mPowers) {
			if (power.rank > 0 && power.ability == ability) {
				rank = std::max(rank, power.rank);
			}
		}
		return rank;
	}

	std::vector<uint32_t> HeroGear::GetModifiers() const {
		std::vector<uint32_t> modifiers;
		for (const auto& power : mPowers) {
			if (power.modifier != 0) {
				modifiers.push_back(power.modifier);
			}
		}
		return modifiers;
	}

	float HeroGear::LimitScale(uint32_t upgrades) {
		// Property 0xF11B9979 of ServerData's 0x3B01D7F6.
		constexpr std::array<float, 19> scales { 1, 1.2f, 1.5f, 1.9f, 2.5f, 3.5f, 5, 7, 9.5f, 13, 18, 25, 35, 50, 70, 95, 130, 175, 250 };
		return upgrades < scales.size() ? scales[upgrades] : scales.front();
	}
}
