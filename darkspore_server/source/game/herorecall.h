
#ifndef _GAME_HERORECALL_HEADER
#define _GAME_HERORECALL_HEADER

// Include
#include <cstdint>
#include <memory>
#include <vector>

// Game
namespace Game {
	class Instance;
	class Player;

	// HeroRecall
	// A hero who is switched away leaves first, then the next one comes. The game's RecallModifier
	// (Modifiers/modifier_recall.lua) stops and holds the hero, beams it out in half a second and then calls
	// DeployNextCreature (0xa04610) for the one who waits. No script requests the modifier, so the engine did.
	// Films of the original show the empty spot between the two.
	class HeroRecall {
		public:
			explicit HeroRecall(Instance& game);

			// Whether the player's hero leaves now. A fallen one does not, nor one whose recall is refused.
			bool Start(const std::shared_ptr<Player>& player, uint32_t next);

			// The script says that the player's hero is gone. The next one comes with the next Update, as the
			// swap ends everything on the hero, the script that says so too.
			void HasLeft(const Player& player);

			// Brings in the next hero of everyone whose hero is gone.
			void Update();

		private:
			struct Leaving {
				std::weak_ptr<Player> player;
				uint32_t next;
				uint32_t modifier;
				bool isGone = false;
			};

			Instance& mGame;
			std::vector<Leaving> mLeaving;
	};
}

#endif
