
#ifndef _GAME_MODIFIERMANAGER_HEADER
#define _GAME_MODIFIERMANAGER_HEADER

// Include
#include "controlfatigue.h"

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

// Game
namespace Game {
	// ActivationType
	// The values of the game's nActivationType table.
	enum class ActivationType : uint8_t {
		Default = 0,
		Unique,
		CasterUnique,
		CasterUniqueIrreplaceable,
		Stacks,
		StacksAndCasterUnique,
		UniqueIrreplaceable,
		UniqueResets
	};

	// DeactivationType
	// The values of the game's nDeactivationType table.
	enum class DeactivationType : uint8_t {
		Default = 0,
		OnAgentDestroyed,
		OnAgentDeath
	};

	// ModifierSpec
	struct ModifierSpec {
		uint32_t guid = 0;
		uint32_t durationMs = 0; // Zero lasts until something removes it
		uint32_t maxStackCount = 0; // Zero has no limit
		ActivationType activation = ActivationType::Default;
		DeactivationType deactivation = DeactivationType::Default;
		bool bound = false; // Blocks actions in the client, not only movement
		int32_t priority = 0;
		bool requiresAgent = false; // Holds the agent from the start
		bool endsOnInterrupt = false; // Makes way for one that takes control
		bool finishesOnDeath = false; // Goes on with an agent that died meanwhile
		std::optional<ControlKind> control; // Wears off when a player's hero repeats it
	};

	// ModifierInstance
	struct ModifierInstance {
		ModifierSpec spec;
		uint64_t startMs = 0;
		uint32_t id = 0;
		uint32_t agent = 0;
		uint32_t initiator = 0;
		uint32_t stackCount = 1;
		bool markedForDelete = false;
		bool holdsAgent = false; // May control it: from the start, or since its script bound the agent
	};

	// ModifierDecision
	struct ModifierDecision {
		enum class Action : uint8_t {
			Created,
			Replaced,
			Stacked,
			Refreshed,
			Refused
		};

		Action action = Action::Refused;
		uint32_t id = 0;
		uint32_t replacedId = 0;
	};

	// ModifierDurationRules
	struct ModifierDurationRules {
		float buffIncrease = 0;
		float debuffIncrease = 0;
		float debuffReduction = 0;
		float dotReduction = 0;
		float crowdControlReduction = 0;

		bool isBuff = false;
		bool isDebuff = false;
		bool isDoT = false;
		bool isCrowdControl = false;
	};

	// Nothing means the target resists all of it. Zero seconds stay zero, which lasts until removed.
	std::optional<uint32_t> ResolveModifierDuration(float seconds, const ModifierDurationRules& rules);

	// ModifierManager
	// Decides what happens to modifiers: which one a request creates, stacks or replaces, and when
	// each one ends. It knows nothing about scripts or packets.
	class ModifierManager {
		public:
			// Which modifier controls the agent, so that only its script may move it: of those that want
			// to, the one with the highest priority, and then the latest (0x9dee90). Zero for none.
			uint32_t GetController(uint32_t agent) const;
			// Whether one holds the agent that goes on after its death: a knockback, a pull or a lift. Only then does it lie dead.
			bool HoldsTheDead(uint32_t agent) const;
			// Whether the agent's controller keeps such a modifier off (0x9e16c0).
			bool IsOutranked(const ModifierSpec& spec, uint32_t agent) const;
			// The modifiers such a one ends when it takes control (0x9e16c0).
			std::vector<uint32_t> GetInterrupted(const ModifierSpec& spec, uint32_t agent) const;

			ModifierDecision Request(const ModifierSpec& spec, uint32_t agent, uint32_t initiator, uint64_t now);

			void Remove(uint32_t id);
			void MarkForDelete(uint32_t id);

			// Ids that are out of time or marked. They stay until they are removed.
			std::vector<uint32_t> GetFinished(uint64_t now) const;

			void ResetDuration(uint32_t id, uint64_t now);
			// nAbility.BindAgent and ReleaseAgent (0xa65320, 0xa65360): what brings back the dead takes the agent
			// only once it is dead, and one that lets go stays on while the agent acts for itself again.
			void Bind(uint32_t id);
			void LetGo(uint32_t id);
			void SetStackCount(uint32_t id, uint32_t count);

			const ModifierInstance* Get(uint32_t id) const;
			const ModifierInstance* FindFirst(uint32_t agent, uint32_t guid) const;
			std::vector<uint32_t> GetAll(uint32_t agent) const;

			// Whether the agent holds any modifier (of that GUID), counting ones marked to end.
			bool HasAny(uint32_t agent) const;
			bool HasAny(uint32_t agent, uint32_t guid) const;

			uint32_t GetRemainingMs(uint32_t id, uint64_t now) const;

		private:
			const ModifierInstance* FindExisting(const ModifierSpec& spec, uint32_t agent, uint32_t initiator) const;
			uint32_t Create(const ModifierSpec& spec, uint32_t agent, uint32_t initiator, uint64_t now);

		private:
			// Far above any object's id. The game's RandomTeleport hands its own id to the function that
			// deletes objects, which must find nothing, as in the client.
			static constexpr uint32_t FirstId = 0x40000001;

			std::map<uint32_t, ModifierInstance> mInstances;
			uint32_t mNextId = FirstId;
	};
}

#endif
