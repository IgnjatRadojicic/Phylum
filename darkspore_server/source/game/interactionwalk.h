
#ifndef _GAME_INTERACTIONWALK_HEADER
#define _GAME_INTERACTIONWALK_HEADER

// Include
#include <cstdint>
#include <map>
#include <optional>

// Game
namespace Game {
	// InteractionWalk
	// The obelisks, switches and items that heroes are walking to, to use them there. The client walks by
	// itself only for its abilities, so the server gives this walk and notices the arrival.
	class InteractionWalk {
		public:
			static constexpr uint64_t timeoutMs = 10000;

			void Start(uint32_t heroId, uint32_t objectId, uint64_t nowMs);
			// The player ordered something else.
			void Forget(uint32_t heroId);

			// The object to use now: once, when the hero is there. Forgets a walk that takes too long.
			std::optional<uint32_t> Arrive(uint32_t heroId, bool isInRange, uint64_t nowMs);
			std::optional<uint32_t> GetTargetId(uint32_t heroId) const;

		private:
			struct Walk {
				uint32_t objectId = 0;
				uint64_t untilMs = 0;
			};

			std::map<uint32_t, Walk> mWalks;
	};
}

#endif
