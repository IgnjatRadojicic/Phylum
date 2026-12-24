
#ifndef _RAKNET_PURSUIT_REMINDER_HEADER
#define _RAKNET_PURSUIT_REMINDER_HEADER

// Include
#include <cstdint>
#include <optional>

// RakNet
namespace RakNet {
	// PursuitReminder
	// "Walk there first" has to be said again. The client sends a basic attack up to 250 ms, and an ability up to a second,
	// before the attack in progress ends on its own clock (0x4df1f0), and until then it ignores that answer (0x4d64d0, case 8, with nothing at +4). It then
	// swings if the target has come in range, and stands frozen for 3 s waiting for the answer it missed. One that
	// is walking already ignores the repeats.
	class PursuitReminder {
		public:
			static constexpr uint64_t repeatMs = 100;
			// The second, and a little more for the way to the client.
			static constexpr uint64_t durationMs = 1200;

			struct Answer {
				uint8_t sequence = 0;
				uint32_t objectId = 0;
			};

			// The answer was sent now.
			void Start(const Answer& answer, uint64_t nowMs);

			// The client gave another order, so it has moved on.
			void Stop();

			// The answer, whenever it is time to send it again.
			std::optional<Answer> TakeDue(uint64_t nowMs);

		private:
			struct Repeat {
				Answer answer;
				uint64_t nextMs = 0;
				uint64_t untilMs = 0;
			};

			std::optional<Repeat> mRepeat;
	};
}

#endif
