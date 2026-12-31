
// Include
#include "databalance.h"

#include "utils/functions.h"

#include <algorithm>
#include <iterator>
#include <span>
#include <string_view>

// Game
namespace {
	struct Change {
		std::string_view name; // "_2" and "_3" are the ones of Invasion and Apocalypse
		const char* tag;
		float value;
	};

	constexpr Change changes[] {
		{ "VerdanthSpecialThree.ClassAttributes", "baseHealth", 110.f },
		{ "VerdanthSpecialThree_2.ClassAttributes", "baseHealth", 110.f },
		{ "VerdanthSpecialThree_3.ClassAttributes", "baseHealth", 110.f },
		{ "CitadelBasicGunner_3.ClassAttributes", "baseHealth", 18.f },
		{ "CitadelBasicGunner_3.ClassAttributes", "baseEnergyDefense", 680.f },
		{ "CitadelBasicSuicide_3.ClassAttributes", "baseCombatSpeed", 7.5f },
		{ "CitadelSpecialTwo_3.ClassAttributes", "baseCombatSpeed", 8.5f }
	};

	// Haunts and the Nomads' pets are larger enemies (NpcType::Agent), no minions
	constexpr float agent = 5;
	constexpr Change npcChanges[] {
		{ "NocturnaSpecialHaunt.NonPlayerClass", "mNPCType", agent }, { "NocturnaSpecialHaunt.NonPlayerClass", "npcRank", agent },
		{ "NocturnaSpecialHaunt_2.NonPlayerClass", "mNPCType", agent }, { "NocturnaSpecialHaunt_2.NonPlayerClass", "npcRank", agent },
		{ "NocturnaSpecialHaunt_3.NonPlayerClass", "mNPCType", agent }, { "NocturnaSpecialHaunt_3.NonPlayerClass", "npcRank", agent },
		{ "NomadPets.NonPlayerClass", "mNPCType", agent }, { "NomadPets.NonPlayerClass", "npcRank", agent },
		{ "NomadPets_2.NonPlayerClass", "mNPCType", agent }, { "NomadPets_2.NonPlayerClass", "npcRank", agent },
		{ "NomadPets_3.NonPlayerClass", "mNPCType", agent }, { "NomadPets_3.NonPlayerClass", "npcRank", agent }
	};

	// Three unique weapons make effects last longer, where they made channelling shorter
	struct LongerEffects {
		uint32_t suffix;
		float share;
	};
	constexpr LongerEffects longerEffects[] { { 10094, 8.f }, { 10095, 8.f }, { 10096, 12.f } };

	void Apply(std::span<const Change> list, uint32_t id, pugi::xml_node node) {
		for (const auto& change : list) {
			if (utils::hash_id(change.name) == id) {
				node.child(change.tag).text().set(change.value);
			}
		}
	}
}

namespace Game {
	void DataBalance::ApplyToClassAttributes(uint32_t id, pugi::xml_node attributes) {
		Apply(changes, id, attributes);
	}

	void DataBalance::ApplyToNonPlayerClass(uint32_t id, pugi::xml_node npcClass) {
		Apply(npcChanges, id, npcClass);
	}

	void DataBalance::ApplyToSuffix(uint32_t suffix, pugi::xml_node item) {
		if (const auto* const change = std::ranges::find(longerEffects, suffix, &LongerEffects::suffix); change != std::end(longerEffects)) {
			item.child("channelTime").text().set(0.f);
			item.child("buffDuration").text().set(change->share);
		}
	}
}
