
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

	float VictimDamage::Apply(float damage, const VictimTraits& traits) {
		if (damage <= 0) {
			return damage;
		}
		return std::max(0.f, (damage + traits.flat) * (1.f + traits.increase) * (1.f - std::min(traits.typeResistance, 1.f)));
	}
}
