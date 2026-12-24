
// Include
#include "messagebuffer.h"

// Blaze
namespace Blaze {
	void MessageBuffer::Add(std::span<const uint8_t> received) {
		mReceived.insert(mReceived.end(), received.begin(), received.end());
	}

	std::optional<DataBuffer> MessageBuffer::Next() {
		if (mReceived.size() < HeaderSize) {
			return std::nullopt;
		}
		const size_t size = HeaderSize + (static_cast<size_t>(mReceived[0]) << 8 | mReceived[1]);
		if (mReceived.size() < size) {
			return std::nullopt;
		}

		DataBuffer message;
		message.reserve(size);
		(void)message.write<uint8_t>(mReceived.data(), size);
		message.set_position(0);
		mReceived.erase(mReceived.begin(), mReceived.begin() + static_cast<std::ptrdiff_t>(size));
		return message;
	}
}
