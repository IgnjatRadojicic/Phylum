
// Include
#include "levelports.h"

#include <algorithm>
#include <charconv>
#include <ranges>
#include <utility>

// Game
namespace Game {
	// LevelPorts
	struct LevelPorts::Lease::Taken {
		std::mutex mutex; // A level may end on another thread than the one that starts the next
		std::set<uint16_t> ports;
	};

	LevelPorts::Lease::Lease(std::shared_ptr<Taken> taken, uint16_t port, size_t index) : mTaken(std::move(taken)), mPort(port), mIndex(index) {}

	LevelPorts::Lease::~Lease() {
		if (mTaken) {
			const std::lock_guard lock(mTaken->mutex);
			mTaken->ports.erase(mPort);
		}
	}

	LevelPorts::LevelPorts(std::vector<uint16_t> ports) : mPorts(std::move(ports)), mTaken(std::make_shared<Lease::Taken>()) {}

	std::vector<uint16_t> LevelPorts::Parse(std::string_view text) {
		std::vector<uint16_t> ports;
		for (const auto part : std::views::split(text, ',')) {
			const std::string_view number(part.begin(), part.end());
			uint16_t port = 0;
			const auto [end, fault] = std::from_chars(number.data(), number.data() + number.size(), port);
			if (fault == std::errc() && end == number.data() + number.size() && port != 0 && !std::ranges::contains(ports, port)) {
				ports.push_back(port);
			}
		}
		return ports;
	}

	std::optional<LevelPorts::Lease> LevelPorts::Take(const std::function<bool(uint16_t)>& canOpen) {
		const std::lock_guard lock(mTaken->mutex);
		for (size_t index = 0; index < mPorts.size(); ++index) {
			if (!mTaken->ports.contains(mPorts[index]) && (!canOpen || canOpen(mPorts[index]))) {
				mTaken->ports.insert(mPorts[index]);
				return Lease(mTaken, mPorts[index], index);
			}
		}
		return std::nullopt;
	}
}
