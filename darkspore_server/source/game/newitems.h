
#ifndef _GAME_NEWITEMS_HEADER
#define _GAME_NEWITEMS_HEADER

// Include
#include <cstdint>
#include <map>
#include <memory>

// SporeNet
namespace SporeNet {
	class User;
}

// Game
namespace Game {
	class Player;
	using PlayerPtr = std::shared_ptr<Player>;

	// NewItems
	// Who finds our new items (AbilityItems). A game without the launcher's file would show "***" for their names.
	struct NewItems {
		// Whether this player finds them: their launcher says that their game shows them, or the server gives them to all
		// (ABILITY_ITEMS). They always count for who wears one.
		static bool AreFor(const SporeNet::User& user);
		// What drops goes to everybody, so all of them have to see its name. Bots do not count.
		static bool AreFor(const std::map<int64_t, PlayerPtr>& players);
		// What a game gets to see for an object. One that does not know our nouns ends at them, so it gets what they are made from. Goes
		// by what its launcher says alone, not by ABILITY_ITEMS.
		static uint32_t NounFor(const SporeNet::User* user, uint32_t noun);
	};
}

#endif
