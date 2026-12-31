
// Include
#include "newitems.h"

#include "config.h"
#include "player.h"

#include "sporenet/user.h"

#include <algorithm>

// Game
namespace Game {
	bool NewItems::AreFor(const SporeNet::User& user) {
		return Config::GetBool(CONFIG_ABILITY_ITEMS) || user.ShowsNewItems();
	}

	bool NewItems::AreFor(const std::map<int64_t, PlayerPtr>& players) {
		return std::ranges::all_of(players, [](const auto& entry) { return entry.second->IsBot() || AreFor(*entry.second->GetUser()); });
	}
}
