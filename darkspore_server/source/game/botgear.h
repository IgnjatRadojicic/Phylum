
#ifndef _GAME_BOTGEAR_HEADER
#define _GAME_BOTGEAR_HEADER

// Include
#include "itemroller.h"

#include "sporenet/part.h"

#include <functional>
#include <string>
#include <vector>

// Game
namespace Game {
	// BotGear
	// What a bot's hero wears: for each place one of the player's own items that the hero could wear, picked at random. They
	// are copies, so the player keeps wearing theirs. A place for which the player has nothing gets an item made for the level.
	class BotGear {
		public:
			struct Wearer {
				std::string science; // As the item tables name it: "bio"
				bool hasHands = true;
				bool hasFeet = true;
			};

			// A number below the given one.
			using Random = std::function<size_t(size_t)>;

			BotGear(const ItemTables& tables, Random random);

			// `difficulty` is the level the player has come to in the campaign.
			std::vector<SporeNet::Part> Lend(const SporeNet::Parts& owned, const Wearer& hero, uint32_t difficulty) const;

		private:
			static bool CanWear(const Wearer& hero, const ItemPiece& piece);

		private:
			const ItemTables& mTables;
			Random mRandom;
	};
}

#endif
