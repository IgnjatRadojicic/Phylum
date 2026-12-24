#ifndef _GAME_NEWCOMERS_HEADER
#define _GAME_NEWCOMERS_HEADER

// Include
#include "predefined.h"

#include <memory>
#include <vector>

// Game
namespace Game {
	class Instance;

	// Newcomers
	// Creatures the clients were just told of. A client gives one its layer of the walking map at the end of the step
	// in which it read of it, by its size at that moment (0x9bcb80, 0x9e6160). An elite that had grown by then got
	// the layer of giants and stood on their nearest ground, a level away from where it fought. So what a creature
	// has grown is held back until every client has read of it.
	class Newcomers {
		public:
			explicit Newcomers(Instance& game);

			void Add(const ObjectPtr& creature);
			void Update();

		private:
			Instance& mGame;
			std::vector<std::weak_ptr<Object>> mNew;
			// Those the clients were asked about.
			std::vector<std::weak_ptr<Object>> mAsked;
	};
}

#endif
