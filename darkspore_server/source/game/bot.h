
#ifndef _GAME_BOT_HEADER
#define _GAME_BOT_HEADER

// Include
#include "botbrain.h"
#include "player.h"

// Game
namespace Game {
	class Instance;

	// Bot
	// Plays one player's heroes. It shows its brain (BotBrain) what there is to see, and gives the brain's orders to the match
	// where a person's arrive: through the same checks for locks, waits, power and swaps.
	class Bot {
		public:
			Bot(Instance& game, PlayerPtr player, BotBrain::Skill skill);

			void Update(uint64_t now);

		private:
			BotBrain::View Look(const ObjectPtr& hero, uint64_t now) const;
			std::vector<BotBrain::Button> GetButtons(const ObjectPtr& hero) const;

			void Walk(const ObjectPtr& hero, const glm::vec3& place);
			void Press(const ObjectPtr& hero, uint8_t index, uint32_t targetId, uint64_t now);
			void Swap(uint32_t index, uint64_t now);
			// A person's game ends the walk by itself when it casts.
			void Stand(const ObjectPtr& hero);

		private:
			Instance& mGame;
			PlayerPtr mPlayer;
			BotBrain mBrain;
			uint64_t mFreeAt = 0; // When the script of its last cast lets go of the hero
			std::optional<glm::vec3> mGoal;
	};
}

#endif
