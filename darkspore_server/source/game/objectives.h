
#ifndef _GAME_OBJECTIVES_HEADER
#define _GAME_OBJECTIVES_HEADER

// Include
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	// nObjectiveStatus
	enum class ObjectiveMedal : uint8_t { InProgress = 0, Failed, Bronze, Silver, Gold };

	// nObjectiveEvents
	enum class ObjectiveEventType : uint32_t {
		TouchedObelisk = 1,
		Damage = 2,
		Death = 4,
		FullClear = 8,
		ModifierCreated = 16,
		ActivateAffix = 32,
		Heal = 64,
		TouchedHealthObelisk = 128
	};

	// What each slot holds depends on the kind (docs/objectives.md).
	struct ObjectiveEvent {
		ObjectiveEventType type {};
		std::array<double, 8> data {};
	};

	// One of the game's scripts (lua/objective_*.lua): it counts for itself and says which medal that is.
	struct ObjectiveScript {
		uint32_t id = 0;
		uint32_t handledEvents = 0;
		bool isGroup = false; // One medal for the squad, and not one for each player
		bool isTimeRequired = false; // Has to be gold before the time objective comes
		uint32_t voiceover = 0;

		std::function<void()> start;
		std::function<void(const ObjectiveEvent&)> handle;
		std::function<ObjectiveMedal(uint8_t player)> status;
	};

	// What the client shows of an objective.
	struct ObjectiveRecord {
		static constexpr size_t maxPlayers = 4;
		using Numbers = std::array<uint32_t, 3>; // Put into the objective's text

		uint32_t id = 0;
		std::array<ObjectiveMedal, maxPlayers> medals {};
		std::array<Numbers, maxPlayers> numbers {};
	};

	struct ObjectiveUpdate {
		uint32_t id = 0;
		uint8_t player = 0; // Or allPlayers
		ObjectiveMedal medal = ObjectiveMedal::InProgress;
		ObjectiveRecord::Numbers numbers {};
		uint32_t voiceover = 0;
		bool isShown = false; // On the screen, and not only in the log
	};

	struct MedalCount {
		uint8_t bronze = 0;
		uint8_t silver = 0;
		uint8_t gold = 0;
	};

	// Objectives
	// The side goals of a level (Darkspore.exe 0xa1ed10 to 0xa1f460). Hands each event to the scripts that
	// ask for its kind, and passes on what they count.
	class Objectives {
		public:
			static constexpr uint8_t allPlayers = 0xFF;

			// The one that joins the others once they are done.
			static constexpr const char* timeObjective = "FinishLevelQuickly";

			using Publish = std::function<void(const ObjectiveUpdate& update)>;
			using Announce = std::function<void(const ObjectiveRecord& added)>;

			explicit Objectives(Publish publish, Announce announce = [](const ObjectiveRecord&) {});

			void Start(std::vector<ObjectiveScript> scripts, size_t players, std::optional<ObjectiveScript> time = std::nullopt);
			void Send(const ObjectiveEvent& event);

			// Adds the time objective when it is due.
			void Update();

			// A script's own number, for one player or allPlayers.
			void SetNumber(uint32_t id, uint8_t player, uint32_t index, uint32_t value, bool publish, bool isShown);

			// While the level goes on, a medal not yet earned is in progress and not failed.
			std::vector<ObjectiveRecord> GetRecords(bool isLevelOver) const;
			std::array<MedalCount, ObjectiveRecord::maxPlayers> CountMedals() const;

			// The ones a level of this pool starts with, in its order.
			static std::vector<std::string> Choose(std::vector<std::string> pool, const std::function<size_t(size_t count)>& roll);

		private:
			struct Entry {
				ObjectiveScript script;
				std::array<ObjectiveRecord::Numbers, ObjectiveRecord::maxPlayers> numbers {};
			};

			ObjectiveMedal MedalOf(const Entry& entry, uint8_t player) const;
			ObjectiveRecord Describe(const Entry& entry, bool isLevelOver) const;
			bool IsTimeDue() const;

		private:
			Publish mPublish;
			Announce mAnnounce;
			std::vector<Entry> mEntries;
			std::optional<ObjectiveScript> mTimeObjective; // Until it has joined
			bool mHasProgress = false; // Since the last update
			size_t mPlayers = 0;
	};
}

#endif
