
#ifndef _GAME_JUMPWATCH_HEADER
#define _GAME_JUMPWATCH_HEADER

// Include
#include <cstdint>
#include <optional>

// Game
namespace Game {
	// JumpWatch
	// Hears how far each order of a player says their hero is from where the server has it. The game moves its hero itself, so
	// small steps are usual. A large one is a changed game, or a very bad line. Nothing is done about it, but the host should know.
	class JumpWatch {
		public:
			struct Report {
				uint32_t jumps = 0;
				float farthest = 0;
			};

			// Of 759 walks in recorded games the farthest was 6.
			static constexpr float farthestStep = 15.f;
			// More often than this nobody is told: somebody who jumps all the time must not fill the log.
			static constexpr uint64_t tellEvery = 10000; // ms

			std::optional<Report> Hear(float distance, uint64_t now);

		private:
			Report mReport;
			std::optional<uint64_t> mToldAt;
	};
}

#endif
