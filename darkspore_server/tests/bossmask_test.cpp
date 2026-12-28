
// Include
#include <doctest/doctest.h>

#include "game/bossmask.h"
#include "utils/functions.h"

using namespace Game;

TEST_CASE("Arakna and Merak leave a mask in every campaign, the others by their own death") {
	const auto citadel = BossMask::EffectOf(utils::hash_id("citadelboss.Noun"));
	CHECK(citadel == 0xA95BBA3B); // As Effects.package lists it
	CHECK(BossMask::EffectOf(utils::hash_id("CitadelBoss_3.Noun")) == citadel);
	CHECK(BossMask::EffectOf(utils::hash_id("cryosboss.Noun")) == 0xF507A98D);
	CHECK(BossMask::EffectOf(utils::hash_id("CryosBoss_2.Noun")) == 0xF507A98D);
	for (const auto boss : { "ShadowBoss.Noun", "ZelemBoss.Noun", "verdanthboss.Noun", "scaldronboss.Noun", "ZelemBasicMelee.Noun" }) {
		CHECK(BossMask::EffectOf(utils::hash_id(boss)) == 0);
	}
}
