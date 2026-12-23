
// Include
#include "ownedpart.h"

#include "utils/functions.h"

// Game
namespace Game {
	SporeNet::Part MakeOwnedPart(const RolledItem& item) {
		SporeNet::Part part(item.part);
		part.SetPrefix(item.prefix);
		part.SetPrefix(item.secondPrefix, true);
		part.SetSuffix(item.suffix);
		part.SetLevel(static_cast<uint16_t>(item.level));
		part.SetRarity(item.rarity);
		part.SetCost(item.price);
		part.SetCreationDate(utils::get_unix_time());
		return part;
	}
}
