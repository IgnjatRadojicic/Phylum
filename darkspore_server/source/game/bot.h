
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

			// Somebody has begun an attack that lands then.
			void Warn(const Object& attacker, const ObjectPtr& target, const glm::vec3& place, uint64_t lands);

		private:
			// The nearest person with a living hero, in the campaign. In a match on an arena everybody fights for themselves.
			ObjectPtr FindLeader(const ObjectPtr& hero) const;
			// Teleporters take only the one who uses them, so a bot that cannot walk to its leader is brought there.
			bool CatchUp(const ObjectPtr& hero, uint64_t now);

			BotBrain::View Look(const ObjectPtr& hero, uint64_t now) const;
			std::vector<BotBrain::Button> GetButtons(const ObjectPtr& hero) const;

			void Walk(const ObjectPtr& hero, const glm::vec3& place);
			void Press(const ObjectPtr& hero, uint8_t index, uint32_t targetId, uint64_t now);
			void Swap(uint32_t index, uint64_t now);
			void StartOverdrive(const ObjectPtr& hero, uint64_t now);
			// A person's game ends the walk by itself when it casts.
			void Stand(const ObjectPtr& hero);
			bool IsHeld(const Object& hero, uint64_t now) const;

		private:
			Instance& mGame;
			PlayerPtr mPlayer;
			BotBrain mBrain;
			uint64_t mFreeAt = 0; // When the script of its last cast lets go of the hero
			uint32_t mHeldBy = 0; // The ability that holds the hero until its script is over
			std::optional<BotBrain::Threat> mThreat;
			std::optional<glm::vec3> mGoal;
			std::optional<uint64_t> mLostSince; // Its leader is out of reach
	};
}

#endif
