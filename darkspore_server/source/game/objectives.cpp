
// Include
#include "objectives.h"

#include <algorithm>
#include <utility>

// Game
namespace Game {
	namespace {
		// In films of 24 levels nobody gets more than four medals, or five where the time objective came.
		constexpr size_t objectivesAtStart = 4;

		ObjectiveMedal ShownDuringLevel(ObjectiveMedal medal) {
			return medal == ObjectiveMedal::Failed ? ObjectiveMedal::InProgress : medal;
		}
	}

	Objectives::Objectives(Publish publish, Announce announce) : mPublish(std::move(publish)), mAnnounce(std::move(announce)) {}

	void Objectives::Start(std::vector<ObjectiveScript> scripts, size_t players, std::optional<ObjectiveScript> time) {
		mPlayers = std::min(players, ObjectiveRecord::maxPlayers);
		mTimeObjective = std::move(time);
		mHasProgress = false;
		mEntries.clear();
		for (auto& script : scripts) {
			mEntries.push_back({ std::move(script) });
		}
		for (const auto& entry : mEntries) {
			entry.script.start();
		}
	}

	void Objectives::Send(const ObjectiveEvent& event) {
		for (const auto& entry : mEntries) {
			if (entry.script.handledEvents & static_cast<uint32_t>(event.type)) {
				entry.script.handle(event);
			}
		}
	}

	void Objectives::SetNumber(uint32_t id, uint8_t player, uint32_t index, uint32_t value, bool publish, bool isShown) {
		const auto entry = std::ranges::find(mEntries, id, [](const Entry& candidate) { return candidate.script.id; });
		if (entry == mEntries.end() || index >= ObjectiveRecord::Numbers().size()) {
			return;
		}
		if (player == allPlayers) {
			std::ranges::for_each(entry->numbers, [&](auto& numbers) { numbers[index] = value; });
		} else if (player < ObjectiveRecord::maxPlayers) {
			entry->numbers[player][index] = value;
		} else {
			return;
		}

		if (publish) {
			mHasProgress = true;
			const uint8_t shownPlayer = player == allPlayers ? 0 : player;
			const auto medal = MedalOf(*entry, shownPlayer);
			mPublish({
				.id = id,
				.player = player,
				.medal = ShownDuringLevel(medal),
				.numbers = entry->numbers[shownPlayer],
				.voiceover = medal == ObjectiveMedal::Gold ? entry->script.voiceover : 0,
				.isShown = isShown
			});
		}
	}

	void Objectives::Update() {
		if (!mTimeObjective || !std::exchange(mHasProgress, false) || !IsTimeDue()) {
			return;
		}
		mEntries.push_back({ std::move(*mTimeObjective) });
		mTimeObjective.reset();
		mEntries.back().script.start();
		mAnnounce(Describe(mEntries.back(), false));
	}

	bool Objectives::IsTimeDue() const {
		const auto isRequired = [](const Entry& entry) { return entry.script.isTimeRequired; };
		const auto isGold = [this](const Entry& entry) {
			for (uint8_t player = 0; player < mPlayers; ++player) {
				if (MedalOf(entry, player) != ObjectiveMedal::Gold) {
					return false;
				}
			}
			return true;
		};
		return std::ranges::any_of(mEntries, isRequired)
			&& std::ranges::all_of(mEntries, [&](const Entry& entry) { return !isRequired(entry) || isGold(entry); });
	}

	ObjectiveRecord Objectives::Describe(const Entry& entry, bool isLevelOver) const {
		ObjectiveRecord record { .id = entry.script.id };
		for (uint8_t player = 0; player < mPlayers; ++player) {
			const auto medal = MedalOf(entry, player);
			record.medals[player] = isLevelOver ? medal : ShownDuringLevel(medal);
		}
		record.numbers = entry.numbers; // The time objective sets its own while it is asked for the medal
		return record;
	}

	std::vector<ObjectiveRecord> Objectives::GetRecords(bool isLevelOver) const {
		std::vector<ObjectiveRecord> records;
		for (const auto& entry : mEntries) {
			records.push_back(Describe(entry, isLevelOver));
		}
		return records;
	}

	std::array<MedalCount, ObjectiveRecord::maxPlayers> Objectives::CountMedals() const {
		std::array<MedalCount, ObjectiveRecord::maxPlayers> counts {};
		for (const auto& record : GetRecords(true)) {
			for (size_t player = 0; player < counts.size(); ++player) {
				counts[player].bronze += record.medals[player] == ObjectiveMedal::Bronze;
				counts[player].silver += record.medals[player] == ObjectiveMedal::Silver;
				counts[player].gold += record.medals[player] == ObjectiveMedal::Gold;
			}
		}
		return counts;
	}

	std::vector<std::string> Objectives::Choose(std::vector<std::string> pool, const std::function<size_t(size_t count)>& roll) {
		while (pool.size() > objectivesAtStart) {
			pool.erase(pool.begin() + static_cast<std::ptrdiff_t>(roll(pool.size())));
		}
		return pool;
	}

	ObjectiveMedal Objectives::MedalOf(const Entry& entry, uint8_t player) const {
		return entry.script.status(entry.script.isGroup ? allPlayers : player);
	}
}
