
// Include
#include "squad.h"
#include "utils/functions.h"

#include <string_view>

// SporeNet
namespace SporeNet {
	bool Squad::Read(const pugi::xml_node& node) {
		if (std::string_view(node.name()) != "squad") {
			return false;
		}

		mId = utils::xml_get_text_node<uint32_t>(node, "id");

		uint8_t index = 0;
		for (const auto& creature : node.child("creatures").children()) {
			SetCreatureId(index++, creature.attribute("id").as_uint());
		}
		return true;
	}

	void Squad::Write(pugi::xml_node& node) const {
		auto squad = node.append_child("squad");
		utils::xml_add_text_node(squad, "id", mId);

		auto creatures = squad.append_child("creatures");
		for (const auto id : mCreatureIds) {
			creatures.append_child("creature").append_attribute("id").set_value(id);
		}
	}

	void Squad::SetCreatureId(uint8_t index, uint32_t id) {
		if (index < mCreatureIds.size()) {
			mCreatureIds[index] = id;
		}
	}
}
