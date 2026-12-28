
#ifndef _GAME_MISSIONEND_HEADER
#define _GAME_MISSIONEND_HEADER

// Include
#include "countdown.h"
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

			// The player asks to leave. Only once the boss is dead. The others play on until they leave too, are dead,
			// or have kept those on the ship waiting for too long.
			void Leave(const PlayerPtr& player);
			void Update();

			// Whether the next planet is on offer to this player. Not to one who has taken the rewards.
			bool CanFlyOn(const Player& player) const;

			// Whether several players finished the mission together. Who has taken the rewards since still counts.
			bool WasShared() const;

			// The player takes the rewards home. They get them once, however often the client asks.
			void Collect(const PlayerPtr& player);

			// Someone is back on the ship, so the mission can no longer be lost.
			bool IsWon() const;
			// The last hero fell after the boss had. How EA's servers saw that is not known; here the level stays won.
			void ReturnFallen();
			// Everybody is, and the level stands still.
			bool HasEnded() const;

		private:
			void BeamOut(Player& player);
			bool IsBack(const Player& player) const;
			// Nobody waits for a bot. It leaves with the last of the people.
			bool ArePeopleBack() const;
			// Ends the level once nobody is left in it.
			void AwaitTheOthers();
			// The seconds left, for those who have returned and see nothing happen.
			void TellTheWaiting(uint32_t seconds) const;
			void ShowResults();
			void EndTutorial();
			uint32_t MostPlanets() const;
			// True when a player had not finished this level before.
			bool KeepProgress(uint32_t completed, uint32_t stars) const;

		private:
			Instance& mGame;
			std::set<uint8_t> mReturned;
			Countdown mCountdown; // From the first one back
			uint64_t mBeamedOutAt = 0;
			std::optional<uint64_t> mResultsAt;
			std::set<uint8_t> mPaidPlayers;
			bool mIsOver = false;
			bool mWasShared = false;
	};
}

#endif
