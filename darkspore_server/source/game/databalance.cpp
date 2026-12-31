
// Include
#include "databalance.h"

#include "utils/functions.h"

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
}

namespace Game {
	void DataBalance::ApplyToClassAttributes(uint32_t id, pugi::xml_node attributes) {
		for (const auto& change : changes) {
			if (utils::hash_id(change.name) == id) {
				attributes.child(change.tag).text().set(change.value);
			}
		}
	}
}
