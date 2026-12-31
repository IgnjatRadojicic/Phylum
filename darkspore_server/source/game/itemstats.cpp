
// Include
#include "itemstats.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

// Game
namespace {
	using Game::AttributeType;
	using Game::AttributeValues;
	using Game::ItemSlot;

	// All of LootPreferences.
	struct LevelBand {
		float base;
		uint32_t lastLevel;
	};

	constexpr std::array<LevelBand, 5> levelBands {{ { 1.05f, 10 }, { 1.04f, 70 }, { 1.035f, 130 }, { 1.03f, 190 }, { 1.02f, 1000 } }};
	constexpr float basePoints = 50;
	constexpr float extraStatBonus = 0.2f;
	constexpr float weaponDamage = 0.58824f;
	constexpr float limbSpeedPerLevel = 0.25f;
	constexpr float limbDefense = 16;
	constexpr int levelsPerWorld = 10;
	constexpr int levelsPerRarity = 5;
	constexpr int planetsPerWorld = 4;
	constexpr int firstPlanetWithHands = 17;
	constexpr int firstPlanetWithFeet = 9;

	// These are bought with an item's points; every other value is added as it is.
	constexpr std::array<std::pair<AttributeType, float>, 13> pointCosts {{
		{ AttributeType::Strength, 10.f }, { AttributeType::Dexterity, 10.f }, { AttributeType::Mind, 10.f },
		{ AttributeType::MaxHealth, 1.f }, { AttributeType::MaxMana, 3.f }, { AttributeType::CriticalRating, 1.f },
		{ AttributeType::PhysicalDefense, 0.f }, { AttributeType::EnergyDefense, 0.f },
		{ AttributeType::PhysicalDamageDecreaseFlat, 20.f }, { AttributeType::EnergyDamageDecreaseFlat, 0.f },
		{ AttributeType::MinWeaponDamage, 8.f }, { AttributeType::MaxWeaponDamage, 8.f }, { AttributeType::DirectAttackDamage, 20.f }
	}};

	// How an item's points are shared out, by rarity.
	struct Shares {
		float suffix, prefix, secondPrefix, standard;
	};

	constexpr std::array<Shares, 4> rarityShares {{ { 1, 0, 0, 1 }, { 1, 0, 0, 1 }, { 0.6f, 0.4f, 0, 1 }, { 0.4f, 0.3f, 0.3f, 1 } }};

	constexpr size_t Index(AttributeType type) { return static_cast<size_t>(type); }

	// Unique items count as the rarity below them.
	size_t RarityStep(SporeNet::PartRarity rarity) {
		const auto step = static_cast<size_t>(rarity);
		return step > 3 ? step - 3 : step;
	}

	bool IsBought(size_t attribute) {
		return std::ranges::any_of(pointCosts, [&](const auto& cost) { return Index(cost.first) == attribute; });
	}

	// How many attributes the improvements raise together. More of them make each worth more.
	size_t CountRaised(const Game::MeasuredItem& item) {
		size_t count = 0;
		for (size_t i = 0; i < std::tuple_size_v<AttributeValues>; ++i) {
			float sum = 0;
			for (const auto* values : { item.suffix, item.secondPrefix, item.prefix }) {
				sum += values ? (*values)[i] : 0.f;
			}
			count += sum > 0;
		}
		return count;
	}

	// The planet, counted over the worlds, that a weapon's level belongs to (0x9cb150).
	int PlanetOf(const Game::MeasuredItem& item) {
		const int rarity = static_cast<int>(item.rarity);
		const int bonus = levelsPerRarity * (rarity >= 4 ? rarity - 4 : rarity - 1);
		return 1 + planetsPerWorld * ((static_cast<int>(item.level) - bonus) / levelsPerWorld - 1);
	}

	// What an item gives for its slot alone.
	AttributeValues StandardValues(const Game::MeasuredItem& item) {
		AttributeValues values {};
		const float limbSpeed = static_cast<float>(std::max(item.level, 1u)) * limbSpeedPerLevel;
		switch (item.slot) {
			case ItemSlot::Hand:
				values[Index(AttributeType::ProjectileSpeedIncrease)] = limbSpeed;
				values[Index(AttributeType::EnergyDefense)] = limbDefense;
				break;
			case ItemSlot::Foot:
				values[Index(AttributeType::MovementSpeedBuff)] = limbSpeed;
				values[Index(AttributeType::PhysicalDefense)] = limbDefense;
				break;
			case ItemSlot::Offense: values[Index(AttributeType::CriticalRating)] = 22; break;
			case ItemSlot::Defense: values[Index(AttributeType::MaxHealth)] = 75; break;
			case ItemSlot::Utility: values[Index(AttributeType::MaxMana)] = 25; break;
			case ItemSlot::Weapon:
				if (item.replacesHands && PlanetOf(item) >= firstPlanetWithHands) {
					values[Index(AttributeType::ProjectileSpeedIncrease)] = limbSpeed;
				} else if (item.replacesFeet && PlanetOf(item) >= firstPlanetWithFeet) {
					values[Index(AttributeType::MovementSpeedBuff)] = limbSpeed;
				}
				break;
		}
		return values;
	}
}

namespace Game {
	float ItemStats::LevelScale(uint32_t level) {
		float scale = 1;
		uint32_t reached = 0;
		for (const auto& [base, lastLevel] : levelBands) {
			const auto next = std::clamp(level, reached, lastLevel);
			scale *= std::pow(base, static_cast<float>(next - reached));
			reached = next;
		}
		return scale;
	}

	// The client's list (0x9c99a0). By name, as its numbers (OriginalAttributes) are not ours from ImmuneToShocked on.
	bool ItemStats::IsShare(AttributeType attribute) {
		using enum AttributeType;
		constexpr std::array<std::pair<AttributeType, AttributeType>, 10> ranges {{
			{ CriticalDamageIncrease, CooldownScale }, { ProjectileSpeedIncrease, AoEResistance }, { LifeSteal, LifeSteal },
			{ AoEDamage, MovementSpeedBuff }, { BuffDuration, DebuffDurationIncrease }, { AoeRadius, Surefooted }, { DoTDamageDoneIncrease, HealIncrease },
			{ MinWeaponDamagePercent, MaxWeaponDamagePercent }, { DirectAttackDamagePercent, DirectAttackDamagePercent }, { XPBoost, XPBoost }
		}};
		return std::ranges::any_of(ranges, [attribute](const auto& range) { return attribute >= range.first && attribute <= range.second; });
	}

	AttributeValues ItemStats::Of(const MeasuredItem& item) {
		AttributeValues total {};
		const auto raised = CountRaised(item);
		const bool isImproved = item.suffix || item.prefix || item.secondPrefix;
		if (isImproved && raised == 0) {
			return total;
		}

		const float points = LevelScale(item.level) * (static_cast<float>(raised) * extraStatBonus + 1) * basePoints;
		const auto& shares = rarityShares[RarityStep(item.rarity)];
		const auto standard = StandardValues(item);
		const std::array<std::pair<const AttributeValues*, float>, 4> blocks {{
			{ item.suffix, shares.suffix }, { item.prefix, shares.prefix }, { item.secondPrefix, shares.secondPrefix }, { &standard, shares.standard }
		}};

		for (const auto& [values, share] : blocks) {
			if (!values) {
				continue;
			}
			for (size_t i = 0; i < total.size(); ++i) {
				if (!IsBought(i)) {
					total[i] += (*values)[i];
				}
			}
			for (const auto& [attribute, cost] : pointCosts) {
				if (const float value = (*values)[Index(attribute)]; value > 0) {
					total[Index(attribute)] += share * (value * 0.01f) * points / (cost > 0 ? cost : 1.f);
				}
			}
		}

		for (size_t i = 0; i < total.size(); ++i) {
			if (IsBought(i)) {
				total[i] = std::trunc(total[i]);
			} else if (IsShare(static_cast<AttributeType>(i))) {
				total[i] *= 0.01f;
			}
		}
		return total;
	}

	float ItemStats::WeaponScale(uint32_t level) {
		return weaponDamage * LevelScale(std::max(level, 1u));
	}

	float ItemStats::GearScore(const std::array<uint32_t, 6>& levels) {
		// The mean of the items' scales, turned back into a level.
		float mean = 1;
		for (const auto level : levels) {
			mean += (LevelScale(level) - 1) / static_cast<float>(levels.size());
		}

		float scale = 1;
		uint32_t reached = 0;
		for (const auto& [base, lastLevel] : levelBands) {
			const float next = scale * std::pow(base, static_cast<float>(lastLevel - reached));
			if (mean <= next) {
				return std::ceil(static_cast<float>(reached) + std::log(mean / scale) / std::log(base) - 0.001f);
			}
			scale = next;
			reached = lastLevel;
		}
		return static_cast<float>(reached);
	}
}
