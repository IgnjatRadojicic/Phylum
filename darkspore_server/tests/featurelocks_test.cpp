// Include
#include <doctest/doctest.h>

#include "game/featurelocks.h"
#include "game/overdrive.h"

using Game::FeatureLocks;
using Game::Overdrive;

TEST_CASE("On 1-1 a hero gets its last ability, then its own squad ability") {
	auto locks = FeatureLocks::After(0);
	CHECK(locks.IsAbilityOpen(2, 0));
	CHECK_FALSE(locks.IsAbilityOpen(3, 0));
	CHECK_FALSE(locks.IsAbilityOpen(6, 0));

	locks.UnlockNextAbility();
	CHECK(locks.IsAbilityOpen(3, 0));
	CHECK_FALSE(locks.IsAbilityOpen(6, 0));

	locks.UnlockNextAbility();
	CHECK(locks.IsAbilityOpen(7, 1));
	CHECK_FALSE(locks.IsAbilityOpen(6, 1));
	CHECK(locks.GetOpenAbilities() == FeatureLocks::After(1).GetOpenAbilities());
}

TEST_CASE("On 1-2 the squad's abilities are shared") {
	auto locks = FeatureLocks::After(1);
	locks.UnlockNextAbility();
	CHECK(locks.GetOpenAbilities() == FeatureLocks::allAbilities);
	CHECK(locks.IsAbilityOpen(8, 0));
	CHECK(FeatureLocks::After(2).IsAbilityOpen(8, 0));
}

TEST_CASE("Crystals open on 1-3 and Overdrive on 2-1") {
	CHECK(FeatureLocks::After(2).AreCrystalsLocked());
	CHECK_FALSE(FeatureLocks::After(3).AreCrystalsLocked());
	CHECK(FeatureLocks::IsOverdriveLockedAfter(4));
	CHECK_FALSE(FeatureLocks::IsOverdriveLockedAfter(5));
}

TEST_CASE("A locked Overdrive cannot start, and opens full") {
	Overdrive overdrive;
	overdrive.Lock();
	overdrive.Fill();
	CHECK_FALSE(overdrive.CanStart());
	overdrive.Unlock();
	CHECK(overdrive.CanStart());
}

TEST_CASE("The tutorial begins with one hero and its basic attack") {
	auto locks = FeatureLocks::InTutorial();
	CHECK(locks.IsAbilityOpen(0, 0));
	CHECK_FALSE(locks.IsAbilityOpen(1, 0));
	CHECK(locks.GetOpenHeroes() == 1);
	CHECK(locks.AreCrystalsLocked());

	locks.UnlockNextAbility();
	locks.UnlockNextAbility();
	CHECK(locks.GetOpenAbilities() == FeatureLocks::After(0).GetOpenAbilities());

	locks.UnlockSecondHero();
	CHECK(locks.GetOpenHeroes() == 2);
}

TEST_CASE("After the tutorial the whole squad is open") {
	auto locks = FeatureLocks::After(0);
	const auto heroes = locks.GetOpenHeroes();
	CHECK(heroes >= 3);
	locks.UnlockSecondHero();
	CHECK(locks.GetOpenHeroes() == heroes);
}
