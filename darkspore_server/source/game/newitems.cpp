
// Include
#include "newitems.h"

#include "config.h"

#include "sporenet/user.h"
#include "utils/functions.h"

// Game
namespace Game {
	bool NewItems::AreFor(const SporeNet::User& user) {
		return Config::GetBool(CONFIG_ABILITY_ITEMS) || user.ShowsNewItems();
	}

	uint32_t NewItems::NounFor(const SporeNet::User* user, uint32_t noun) {
		constexpr auto rocks = utils::hash_id("FireTempestSupport_Rocks.Noun");
		constexpr auto fire = utils::hash_id("FireTempestSupport.Noun");
		return noun == rocks && !(user && user->ShowsNewItems()) ? fire : noun;
	}
}
