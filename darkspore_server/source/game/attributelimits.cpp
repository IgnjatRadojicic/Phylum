
// Include
#include "attributelimits.h"

#include <algorithm>

// Game
namespace Game {
	// AttributeLimits
	float AttributeLimits::Final(AttributeType type, float value, bool isOrdinaryEnemy) {
		switch (type) {
			// Nothing takes more than all of the damage away, and these increases never lower it.
			case AttributeType::DamageReduction:
			case AttributeType::PhysicalDamageReduction:
				return std::min(value, 1.f);
			case AttributeType::PhysicalDamageIncrease:
			case AttributeType::BehindDirectDamageIncrease:
			case AttributeType::BehindOrSideDirectDamageIncrease:
				return std::max(value, 0.f);

			case AttributeType::AttackSpeedScale: return std::min(value, 1.5f);
			case AttributeType::CooldownScale: return std::min(value, 0.5f);
			case AttributeType::ChannelTimeDecrease: return std::min(value, 0.75f);
			case AttributeType::BodyScale: return isOrdinaryEnemy ? value : std::min(value, 0.5f);
			default: return value;
		}
	}

	float AttributeLimits::Worn(AttributeType type, float value) {
		return type == AttributeType::MovementSpeedBuff ? std::min(value, 1.f) : value;
	}
}
