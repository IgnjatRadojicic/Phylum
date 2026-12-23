// Include
#include "hitdescription.h"

#include "utils/functions.h"

// Game
namespace Game {
	bool HitDescription::Has(HitFlag flag) const {
		return (flags & static_cast<uint32_t>(flag)) != 0;
	}

	HitDescription HitDescription::Of(bool critical, DamageSource source, DamageType type, Descriptors descriptors, const glm::vec3& direction) {
		HitDescription hit { .direction = direction };
		const auto add = [&hit](HitFlag flag, bool isSet) {
			if (isSet) {
				hit.flags |= static_cast<uint32_t>(flag);
			}
		};
		add(HitFlag::Critical, critical);
		add(HitFlag::SourcePhysical, source == DamageSource::Physical);
		add(HitFlag::SourceEnergy, source == DamageSource::Energy);
		add(HitFlag::TypeTechnology, type == DamageType::Technology);
		add(HitFlag::TypeSpacetime, type == DamageType::Spacetime);
		add(HitFlag::TypeLife, type == DamageType::Life);
		add(HitFlag::TypeElements, type == DamageType::Elements);
		add(HitFlag::TypeSupernatural, type == DamageType::Supernatural);
		add(HitFlag::AoE, utils::enum_helper<Descriptors>::test(descriptors, Descriptors::IsAoE));
		add(HitFlag::DoT, utils::enum_helper<Descriptors>::test(descriptors, Descriptors::IsDoT));
		return hit;
	}

	CharacterAnimationType DeathAnimationFor(const HitDescription& hit) {
		using Type = CharacterAnimationType;
		if (!hit.Has(HitFlag::Critical)) {
			return Type::MeleeDeath;
		}

		const auto choose = [&hit](Type still, Type thrown) { return hit.Has(HitFlag::Knockback) ? thrown : still; };
		if (hit.Has(HitFlag::SourcePhysical)) {
			return choose(Type::MeleeCriticalDeath, Type::MeleeCriticalKnockbackDeath);
		}
		if (hit.Has(HitFlag::TypeTechnology)) {
			return choose(Type::CyberCriticalDeath, Type::CyberCriticalKnockbackDeath);
		}
		if (hit.Has(HitFlag::TypeElements)) {
			return choose(Type::PlasmaCriticalDeath, Type::PlasmaCriticalKnockbackDeath);
		}
		if (hit.Has(HitFlag::TypeLife)) {
			return choose(Type::BioCriticalDeath, Type::BioCriticalKnockbackDeath);
		}
		if (hit.Has(HitFlag::TypeSupernatural)) {
			return choose(Type::NecroCriticalDeath, Type::NecroCriticalKnockbackDeath);
		}
		return choose(Type::SpacetimeCriticalDeath, Type::SpacetimeCriticalKnockbackDeath);
	}
}
