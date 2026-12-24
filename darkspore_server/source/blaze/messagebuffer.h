
#ifndef _BLAZE_MESSAGEBUFFER_HEADER
#define _BLAZE_MESSAGEBUFFER_HEADER

// Include
#include "databuffer.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Blaze
namespace Blaze {
	// Puts messages together again: the network may deliver one in pieces, or several at once.
	class MessageBuffer {
		public:
			// Length of the body, component, command, error (2 bytes each), then type and id (4 bytes).
			static constexpr size_t HeaderSize = 12;

			void Add(std::span<const uint8_t> received);

			// The next whole message with its header, or nothing while a part of it is still missing.
			std::optional<DataBuffer> Next();

		private:
			std::vector<uint8_t> mReceived;
	};
}

#endif
