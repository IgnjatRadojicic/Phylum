// Include
#include <doctest/doctest.h>

#include "game/hitdescription.h"

using namespace Game;

namespace {
	HitDescription Hit(bool critical, DamageSource source, DamageType type, Descriptors descriptors = {}) {
		return HitDescription::Of(critical, source, type, descriptors, {});
	}
}

TEST_CASE("a hit is described with the numbers the game's scripts use") {
	CHECK(Hit(true, DamageSource::Physical, DamageType::Technology).flags == (1 | 2 | 8));
	CHECK(Hit(false, DamageSource::Energy, DamageType::Supernatural, Descriptors::IsAoE).flags == (4 | 128 | 256));
	CHECK(Hit(false, DamageSource::Energy, DamageType::Generic, Descriptors::IsDoT).flags == (4 | 512));
}

TEST_CASE("only a critical hit gives a death of its own") {
	CHECK(DeathAnimationFor(Hit(false, DamageSource::Energy, DamageType::Life)) == CharacterAnimationType::MeleeDeath);
	CHECK(DeathAnimationFor(Hit(true, DamageSource::Physical, DamageType::Life)) == CharacterAnimationType::MeleeCriticalDeath);
	CHECK(DeathAnimationFor(Hit(true, DamageSource::Energy, DamageType::Life)) == CharacterAnimationType::BioCriticalDeath);
	CHECK(DeathAnimationFor(Hit(true, DamageSource::Energy, DamageType::Elements)) == CharacterAnimationType::PlasmaCriticalDeath);
	CHECK(DeathAnimationFor(Hit(true, DamageSource::Energy, DamageType::Generic)) == CharacterAnimationType::SpacetimeCriticalDeath);
}

TEST_CASE("knockback has its own variant") {
	auto hit = Hit(true, DamageSource::Energy, DamageType::Technology);
	hit.flags |= static_cast<uint32_t>(HitFlag::Knockback);
	CHECK(DeathAnimationFor(hit) == CharacterAnimationType::CyberCriticalKnockbackDeath);
}
