
#ifndef _GAME_COUNTDOWN_HEADER
#define _GAME_COUNTDOWN_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <optional>

// Game
namespace Game {
	// Countdown
	// How long a party waits for its slow ones, and when to warn them. Our own rule. Times are in milliseconds.
	class Countdown {
		public:
			static constexpr uint64_t length = 120'000;

			// Does nothing while it runs.
			void Start(uint64_t now);
			void Stop();

			bool IsOver(uint64_t now) const;

			// The seconds that are left, each time a warning is due.
			std::optional<uint32_t> TakeWarning(uint64_t now);

		private:
			std::optional<uint64_t> mEnd;
			size_t mWarnings = 0;
	};
}

#endif
