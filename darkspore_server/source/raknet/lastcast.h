
#ifndef _RAKNET_LAST_CAST_HEADER
#define _RAKNET_LAST_CAST_HEADER

// Include
#include <cstdint>
#include <optional>

// RakNet
namespace RakNet {
	// LastCast
	// Letting go of the attack button sends a cancel without a number, but the client keeps it under the number of the
	// last cast it ordered (0x4dfb20) and sends no other attack while it is kept. It drops a basic attack by itself.
	// An ability that is cooling down by then stays until its number is answered (0x4dec70). Every letting go keeps
	// it anew, also after a swap, so each cancel needs the answer.
	class LastCast {
		public:
			void Ordered(uint8_t sequence, bool isBasicAttack) {
				mAbility = isBasicAttack ? std::nullopt : std::optional(sequence);
			}

			// The number to answer when the client cancels, if it waits for one.
			std::optional<uint8_t> GetCancelled() const { return mAbility; }

		private:
			std::optional<uint8_t> mAbility;
	};
}

#endif
