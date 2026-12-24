
#ifndef _GAME_INTERACTIONUSE_HEADER
#define _GAME_INTERACTIONUSE_HEADER

// Include
#include <cstdint>
#include <map>
#include <optional>

// Game
namespace Game {
	// InteractionUse
	// The obelisk, switch or item that each hero is busy with. Its script counts the use only when the hero's hand
	// is on it, so until then a second click would use it twice.
	class InteractionUse {
		public:
			// The script counts on its first update after the hero is free again.
			static constexpr uint64_t countedAfterMs = 250;

			void Start(uint32_t heroId, uint32_t objectId, uint64_t nowMs, uint64_t holdMs);

			// How long the hero is still busy with this object, or nothing when it is not using it.
			std::optional<uint64_t> GetTimeLeft(uint32_t heroId, uint32_t objectId, uint64_t nowMs) const;

		private:
			struct Use {
				uint32_t objectId = 0;
				uint64_t freeAtMs = 0;
			};

			std::map<uint32_t, Use> mUses;
	};
}

#endif
