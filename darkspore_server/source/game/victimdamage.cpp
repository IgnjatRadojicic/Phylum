
// Include
#include "victimdamage.h"

#include <algorithm>

// Game
namespace Game {
	std::optional<AttributeType> VictimDamage::ResistanceTo(DamageType type) {
		switch (type) {
			case DamageType::Technology: return AttributeType::TechnologyTypeResistance;
			case DamageType::Spacetime: return AttributeType::SpacetimeTypeResistance;
			case DamageType::Life: return AttributeType::LifeTypeResistance;
			case DamageType::Elements: return AttributeType::ElementsTypeResistance;
			case DamageType::Supernatural: return AttributeType::SupernaturalTypeResistance;
			default: return std::nullopt;
		}
	}

	bool VictimDamage::IsSameType(uint32_t creatureType, uint32_t other) {
		constexpr uint32_t none = 5;
		return creatureType == other && creatureType < none;
	}

	float VictimDamage::Apply(float damage, const VictimTraits& traits) {
		if (damage <= 0) {
			return damage;
		}
		// "Enemies of the same genesis type as the hero will deal twice as much damage" (the game's own help).
		const float typeFactor = traits.isOfEnemysType ? 2.f : 1.f;
		return std::max(0.f, (damage + traits.flat) * (1.f + traits.increase) * (1.f - std::min(traits.typeResistance, 1.f)) * typeFactor);
	}
}
