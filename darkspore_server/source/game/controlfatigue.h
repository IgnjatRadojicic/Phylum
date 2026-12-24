
#ifndef _GAME_CONTROLFATIGUE_HEADER
#define _GAME_CONTROLFATIGUE_HEADER

// Include
#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>

// Game
namespace Game {
	// ControlKind
	// The controls that wear off on a target together (0x9de030). A slow is in neither.
	enum class ControlKind : uint8_t {
		Hampers = 0, // Root, silence, taunt
		Disables // Stun, fear, banish, sleep, shock
	};

	// From a modifier's nDebuffDescriptors.
	std::optional<ControlKind> ControlKindOf(uint32_t debuffDescriptors);

	// ControlFatigue
	// Why a player's hero cannot hold a target forever: of the controls of one kind that land within 15 s of the
	// last, the second holds for half its time, the third for a quarter, and then the target is immune
	// (0x9de090, 0x9de170, 0x9e04e0).
	class ControlFatigue {
		public:
			bool IsImmune(uint32_t target, ControlKind kind, uint64_t now) const;

			// How much of its time the next one holds.
			float NextShare(uint32_t target, ControlKind kind, uint64_t now) const;

			void Landed(uint32_t target, ControlKind kind, uint64_t now);
			void Forget(uint32_t target);

		private:
			struct Memory {
				uint64_t endsAt = 0;
				uint32_t landed = 0;
			};

			uint32_t CountLanded(uint32_t target, ControlKind kind, uint64_t now) const;

		private:
			std::unordered_map<uint32_t, std::array<Memory, 2>> mTargets;
	};
}

#endif
