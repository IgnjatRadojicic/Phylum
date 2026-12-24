
#ifndef _GAME_MISSIONEND_HEADER
#define _GAME_MISSIONEND_HEADER

// Include
#include "player.h"

#include <cstdint>
#include <optional>
#include <set>

// Game
namespace Game {
	class Instance;

	// MissionEnd
	// From the client's "Return to ship" to the results: the hero beams out, the ship shows what was earned,
	// and the player collects it (docs/missionend.md).
	class MissionEnd {
		public:
			explicit MissionEnd(Instance& game);

			// The player asks to leave. Only once the boss is dead.
			void Leave(const PlayerPtr& player);
			void Update();

			// Whether the next planet is on offer to this player. Not to one who has taken the rewards.
			bool CanFlyOn(const Player& player) const;

			// The player takes the rewards home. They get them once, however often the client asks.
			void Collect(const PlayerPtr& player);

			// Someone leaves, or the results are on the screen.
			bool HasBegun() const;

		private:
			void ShowResults();
			void EndTutorial();
			uint32_t MostPlanets() const;
			// True when a player had not finished this level before.
			bool KeepProgress(uint32_t completed) const;

		private:
			Instance& mGame;
			std::optional<uint64_t> mResultsAt;
			std::set<uint8_t> mPaidPlayers;
			bool mIsOver = false;
	};
}

#endif
