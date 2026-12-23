
// Include
#include "objectives.h"

#include <algorithm>

// Game
namespace Game {
	namespace {
		// What the client's screen fits, by Darkspin.
		constexpr size_t mostObjectives = 5;

		// The one that puts something of its own in the level, so it is always there (Darkspin's choice).
		constexpr std::string_view crystals = "LootCrystals";

		ObjectiveMedal ShownDuringLevel(ObjectiveMedal medal) {
			return medal == ObjectiveMedal::Failed ? ObjectiveMedal::InProgress : medal;
		}
	}

	Objectives::Objectives(Publish publish) : mPublish(std::move(publish)) {}

	void Objectives::Start(std::vector<ObjectiveScript> scripts, size_t players) {
		mPlayers = std::min(players, ObjectiveRecord::maxPlayers);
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

	std::vector<ObjectiveRecord> Objectives::GetRecords(bool isLevelOver) const {
		std::vector<ObjectiveRecord> records;
		for (const auto& entry : mEntries) {
			ObjectiveRecord record { .id = entry.script.id, .numbers = entry.numbers };
			for (uint8_t player = 0; player < mPlayers; ++player) {
				const auto medal = MedalOf(entry, player);
				record.medals[player] = isLevelOver ? medal : ShownDuringLevel(medal);
			}
			records.push_back(record);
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
		while (pool.size() > mostObjectives) {
			const auto left = pool.begin() + static_cast<std::ptrdiff_t>(roll(pool.size()));
			if (*left != crystals) {
				pool.erase(left);
			}
		}
		return pool;
	}

	ObjectiveMedal Objectives::MedalOf(const Entry& entry, uint8_t player) const {
		return entry.script.status(entry.script.isGroup ? allPlayers : player);
	}
}
