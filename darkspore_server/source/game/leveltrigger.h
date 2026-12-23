#ifndef _GAME_LEVELTRIGGER_HEADER
#define _GAME_LEVELTRIGGER_HEADER

// Include
#include "markercomponents.h"
#include "triggerarea.h"

#include <cstdint>
#include <map>
#include <vector>

// Game
namespace Game {
	// LevelTrigger
	// One trigger placed in a level. Decides when it goes off, as the client does (Darkspore.exe
	// 0xa16130, 0xa161d0): by whom, after how long inside, and whether only once.
	// Only heroes count. The client also asks about other objects, but every engine function that a
	// level's triggers name turns those away.
	class LevelTrigger {
		public:
			// The hero a player has in the world. By player, so that swapping heroes inside is not coming in.
			struct Visitor {
				uint32_t player = 0;
				uint32_t hero = 0;
				glm::vec3 position {};
				float radius = 0.f;
			};

			// Heroes.
			struct Events {
				std::vector<uint32_t> entered;
				std::vector<uint32_t> exited;
			};

			// Stands at the marker, turned as it is (degrees about the up axis).
			LevelTrigger(const TriggerVolumeData& data, const glm::vec3& position, float degrees);

			// Everyone in the world now, and the time in milliseconds.
			Events Update(const std::vector<Visitor>& visitors, uint64_t now);

		private:
			struct Stay {
				uint32_t hero = 0;
				uint64_t since = 0;
				bool hasCounted = false;
			};

			// Who is inside, as far as its activation goes. Everyone together has one place, at 0.
			std::map<uint32_t, uint32_t> FindInside(const std::vector<Visitor>& visitors) const;

		private:
			TriggerArea mArea;
			std::map<uint32_t, Stay> mStays;
			uint64_t mDwell = 0;
			TriggerActivation mActivation;
			bool mIsOnceOnly = false;
			bool mIsSpent = false;
	};
}

#endif
