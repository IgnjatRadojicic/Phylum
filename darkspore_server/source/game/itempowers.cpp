
// Include
#include "itempowers.h"
#include "utils/functions.h"

#include <algorithm>
#include <iterator>

// Game
namespace {
	using Game::ItemPower;

	constexpr ItemPower Raises(uint16_t suffix, const char* ability, uint32_t rank) {
		return { .suffix = suffix, .ability = utils::hash_id(ability), .rank = rank };
	}

	constexpr ItemPower Keeps(uint16_t suffix, const char* modifier) {
		return { .suffix = suffix, .modifier = utils::hash_id(modifier) };
	}

	// abilityImproved and modifierGranted of the game's LootSuffix files. The installer's parser leaves
	// both out, and no other suffix or prefix of the game's has one.
	constexpr ItemPower powers[] {
		Keeps(10205, "Loot_ManaShield"),
		Keeps(10206, "Loot_ShockField"),
		Keeps(10207, "Loot_AbilityDamageReduction"),
		Keeps(10210, "Loot_AbilityASBoost"),
		Raises(10211, "FireRavagerSupport", 5), Raises(10212, "FireRavagerSupport", 7),
		Raises(10213, "LFPoisonRavager_PoisonNova", 5), Raises(10214, "LFPoisonRavager_PoisonNova", 7),
		Raises(10215, "TCShieldedSentinelSupport", 5), Raises(10216, "TCShieldedSentinelSupport", 7),
		Raises(10217, "Terrify", 5), Raises(10218, "Terrify", 7),
		Raises(10219, "RepulsionWave", 5), Raises(10220, "RepulsionWave", 7),
		Raises(10236, "MissileTempestSupport", 5), Raises(10237, "MissileTempestSupport", 7),
		Raises(10238, "SupportHealerSupport", 5), Raises(10239, "SupportHealerSupport", 7),
		Raises(10240, "LightningRogueSupport", 5), Raises(10241, "LightningRogueSupport", 7),
		Raises(10242, "Ghostform", 5), Raises(10243, "Ghostform", 7),
		Raises(10244, "BinarySentinelSupport", 5), Raises(10245, "BinarySentinelSupport", 7),
		// New ones (AbilityItems). What the ranks do is in ScriptVariants. EA has Tork's two for "SleepingCloud", which their text
		// does not describe.
		Raises(10246, "VoodooTempestSupport", 5), Raises(10247, "VoodooTempestSupport", 7),
		Raises(10248, "TurretTrap", 5), Raises(10249, "TurretTrap", 7),
		Raises(10250, "TimeRavagerSupport", 5), Raises(10251, "TimeRavagerSupport", 7),
		Raises(10252, "ArborealMight", 5), Raises(10253, "ArborealMight", 7),
		Raises(10254, "PlasmaSentinelSupport", 5), Raises(10255, "PlasmaSentinelSupport", 7),
		Raises(10256, "LightningTempest_Support", 5), Raises(10257, "LightningTempest_Support", 7),
		Raises(10258, "SummonBeast", 5), Raises(10259, "SummonBeast", 7),
		Raises(10260, "EnergySentinelActive", 5), Raises(10261, "EnergySentinelActive", 7),
		Raises(10262, "ShadowRavagerSupport", 5), Raises(10263, "ShadowRavagerSupport", 7),
		Raises(10264, "FireTempestSupport", 5), Raises(10265, "FireTempestSupport", 7),
		Raises(10266, "SoulRavagerSupport", 5), Raises(10267, "SoulRavagerSupport", 7),
		Raises(10268, "LightspeedTempestSupport", 5), Raises(10269, "LightspeedTempestSupport", 7),
		Raises(10270, "QuantumState", 5), Raises(10271, "QuantumState", 7),
		Raises(10272, "Sporogenesis", 5), Raises(10273, "Sporogenesis", 7),
		Raises(10274, "FieldMedicSupport", 5), Raises(10275, "FieldMedicSupport", 7)
	};
}

namespace Game {
	const ItemPower* FindItemPower(uint16_t suffix) {
		const auto* power = std::ranges::find(powers, suffix, &ItemPower::suffix);
		return power != std::end(powers) ? power : nullptr;
	}

	std::vector<uint32_t> ItemRanks(uint32_t ability) {
		std::vector<uint32_t> ranks;
		for (const auto& power : powers) {
			if (power.ability == ability && power.rank > 0) {
				ranks.push_back(power.rank);
			}
		}
		return ranks;
	}
}
