
// Include
#include "matchroster.h"

#include <algorithm>

// Game
namespace Game {
	std::optional<uint8_t> MatchRoster::Join(int64_t userId, const std::string& address, bool isBot) {
		const std::scoped_lock lock(mMutex);
		auto place = Find(userId);
		if (!place) {
			const auto free = std::ranges::find_if(mMembers, [](const auto& member) { return !member; });
			if (!mIsOpen || free == mMembers.end()) {
				return std::nullopt;
			}
			place = static_cast<uint8_t>(free - mMembers.begin());
		}
		mMembers[*place] = Member { userId, address, mMembers[*place] && mMembers[*place]->isAway, isBot };
		if (!mHost) {
			mHost = userId;
		}
		return place;
	}

	void MatchRoster::Leave(int64_t userId) {
		const std::scoped_lock lock(mMutex);
		if (const auto place = Find(userId)) {
			mMembers[*place].reset();
		}
	}

	void MatchRoster::SetAway(int64_t userId, bool isAway) {
		const std::scoped_lock lock(mMutex);
		if (const auto place = Find(userId)) {
			mMembers[*place]->isAway = isAway;
		}
	}

	bool MatchRoster::IsAway(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		const auto place = Find(userId);
		return place && mMembers[*place]->isAway;
	}

	std::optional<uint8_t> MatchRoster::Enter(int64_t userId, const std::string& address) const {
		const std::scoped_lock lock(mMutex);
		const auto place = Find(userId);
		return place && mMembers[*place]->address == address ? place : std::nullopt;
	}

	bool MatchRoster::Has(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		return Find(userId).has_value();
	}

	bool MatchRoster::IsBot(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		const auto place = Find(userId);
		return place && mMembers[*place]->isBot;
	}

	bool MatchRoster::IsHost(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		return mHost == userId;
	}

	bool MatchRoster::HasAddress(const std::string& address) const {
		const std::scoped_lock lock(mMutex);
		return std::ranges::any_of(mMembers, [&](const auto& member) { return member && member->address == address; });
	}

	bool MatchRoster::IsEmpty() const {
		const std::scoped_lock lock(mMutex);
		return std::ranges::none_of(mMembers, [](const auto& member) { return member && !member->isAway && !member->isBot; });
	}

	std::vector<int64_t> MatchRoster::GetUsers() const {
		const std::scoped_lock lock(mMutex);
		std::vector<int64_t> users;
		for (const auto& member : mMembers) {
			if (member) {
				users.push_back(member->userId);
			}
		}
		return users;
	}

	uint8_t MatchRoster::GetPlaces() const {
		const std::scoped_lock lock(mMutex);
		uint8_t places = 0;
		for (uint8_t place = 0; place < mostPlayers; ++place) {
			if (mMembers[place] && !mMembers[place]->isAway) {
				places |= 1 << place;
			}
		}
		return places;
	}

	std::optional<uint8_t> MatchRoster::GetPlace(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		return Find(userId);
	}

	void MatchRoster::Close() {
		const std::scoped_lock lock(mMutex);
		mIsOpen = false;
	}

	bool MatchRoster::IsOpen() const {
		const std::scoped_lock lock(mMutex);
		return mIsOpen;
	}

	std::optional<uint8_t> MatchRoster::Find(int64_t userId) const {
		for (uint8_t place = 0; place < mostPlayers; ++place) {
			if (mMembers[place] && mMembers[place]->userId == userId) {
				return place;
			}
		}
		return std::nullopt;
	}
}
