
// Include
#include "bossmask.h"
#include "utils/functions.h"

// Game
namespace Game::BossMask {
	uint32_t EffectOf(uint32_t noun) {
		switch (noun) {
			case utils::hash_id("CitadelBoss.Noun"):
			case utils::hash_id("CitadelBoss_2.Noun"):
			case utils::hash_id("CitadelBoss_3.Noun"):
				return utils::hash_id("bossmask_citadel");
			case utils::hash_id("CryosBoss.Noun"):
			case utils::hash_id("CryosBoss_2.Noun"):
			case utils::hash_id("CryosBoss_3.Noun"):
				return utils::hash_id("bossmask_cryos");
			default:
				return 0;
		}
	}
}
