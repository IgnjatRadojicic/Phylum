// Include
#include "threatlist.h"

#include <algorithm>

// Game
namespace Game {
	namespace {
		// Nothing adds less than this, so a target always ends up on the list (0x9e4640).
		constexpr float smallestThreat = 0.01f;
	}

	void ThreatList::Add(uint32_t target, float amount, float increase, float decrease) {
		const float threat = std::max(amount * (1 + increase) * (1 - decrease), smallestThreat);
		const auto entry = std::ranges::find(mEntries, target, &Entry::target);
		if (entry != mEntries.end()) {
			entry->threat += threat;
		} else {
			mEntries.push_back({ target, threat });
		}
	}

	void ThreatList::Replace(uint32_t from, uint32_t to) {
		const auto entry = std::ranges::find(mEntries, from, &Entry::target);
		if (from == to || entry == mEntries.end()) {
			return;
		}
		const float threat = entry->threat;
		if (const auto known = std::ranges::find(mEntries, to, &Entry::target); known != mEntries.end()) {
			known->threat += threat;
			mEntries.erase(entry);
		} else {
			entry->target = to;
		}
	}

	void ThreatList::RemoveIf(const std::function<bool(uint32_t)>& isGone) {
		std::erase_if(mEntries, [&](const Entry& entry) { return isGone(entry.target); });
	}

	bool ThreatList::IsEmpty() const {
		return mEntries.empty();
	}

	bool ThreatList::Contains(uint32_t target) const {
		return Find(target) != nullptr;
	}

	float ThreatList::Get(uint32_t target) const {
		const auto* entry = Find(target);
		return entry ? entry->threat : 0.f;
	}

	std::vector<uint32_t> ThreatList::Ordered() const {
		auto entries = mEntries;
		std::ranges::stable_sort(entries, std::ranges::greater {}, &Entry::threat);

		std::vector<uint32_t> targets;
		targets.reserve(entries.size());
		for (const auto& entry : entries) {
			targets.push_back(entry.target);
		}
		return targets;
	}

	const ThreatList::Entry* ThreatList::Find(uint32_t target) const {
		const auto entry = std::ranges::find(mEntries, target, &Entry::target);
		return entry != mEntries.end() ? &*entry : nullptr;
	}
}
