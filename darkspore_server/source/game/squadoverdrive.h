
#ifndef _GAME_SQUADOVERDRIVE_HEADER
#define _GAME_SQUADOVERDRIVE_HEADER

// Include
#include "player.h"

// Game
namespace Game {
	class Instance;
	class Object;

	// SquadOverdrive
	// What an Overdrive does in the level, around the bar each Player has. As the client's
	// StartOverdrive (0x9c34e0): the deployed hero gets the game's OverdriveModifier and the passives
	// of the whole squad, its own started afresh so that it sees the Overdrive.
	class SquadOverdrive {
		public:
			explicit SquadOverdrive(Instance& game);

			// Called by the game's Overdrive ability at its hit. Nothing without a full bar.
			void Start(const PlayerPtr& player);

			// Drains the bar of a running one, and ends it once empty.
			void Update(const PlayerPtr& player, float seconds);

			// A kill fills the bar of every player.
			void EnemyDied(const Object& enemy);
			// The hero that died, or left the field, takes its Overdrive with it.
			void HeroGone(const PlayerPtr& player);

		private:
			void End(const PlayerPtr& player);

		private:
			Instance& mGame;
	};
}

#endif
