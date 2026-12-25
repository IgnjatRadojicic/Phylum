
#ifndef _RAKNET_LAST_CAST_HEADER
#define _RAKNET_LAST_CAST_HEADER

// Include
#include <cstdint>
#include <optional>
#include <utility>

// RakNet
namespace RakNet {
	// LastCast
	// Letting go of a held attack sends a cancel without a number, but the client keeps it under the number of the
	// last cast it ordered (0x4dfb20) and sends no other attack while it is kept. It drops a basic attack by itself.
	// An ability that is cooling down by then stays until its number is answered (0x4dec70).
	class LastCast {
		public:
			void Ordered(uint8_t sequence, bool isBasicAttack) {
				mAbility = isBasicAttack ? std::nullopt : std::optional(sequence);
			}

			void Forget() { mAbility.reset(); }

			// The number to answer now that the client cancelled, if it waits for one.
			std::optional<uint8_t> TakeCancelled() { return std::exchange(mAbility, std::nullopt); }

		private:
			std::optional<uint8_t> mAbility;
	};
}

#endif
