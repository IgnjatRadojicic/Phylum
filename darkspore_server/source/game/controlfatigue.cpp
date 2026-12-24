
// Include
#include "controlfatigue.h"

// Game
namespace Game {
	namespace {
		// The client's own numbers, at 0x1164b30, 0x1164b34 and 0x1164b38.
		constexpr uint64_t memoryMs = 15000;
		constexpr std::array shares { 1.f, 0.5f, 0.25f };

		constexpr uint32_t hampers = 0x1 | 0x100 | 0x200; // IsRoot, IsSilence, IsTaunt
		constexpr uint32_t disables = 0x40 | 0x80 | 0x400 | 0x800 | 0x1000; // IsStun, IsFear, IsBanish, IsSleep, IsShock
	}

	std::optional<ControlKind> ControlKindOf(uint32_t debuffDescriptors) {
		if (debuffDescriptors & disables) {
			return ControlKind::Disables;
		}
		if (debuffDescriptors & hampers) {
			return ControlKind::Hampers;
		}
		return std::nullopt;
	}

	bool ControlFatigue::IsImmune(uint32_t target, ControlKind kind, uint64_t now) const {
		return CountLanded(target, kind, now) >= shares.size();
	}

	float ControlFatigue::NextShare(uint32_t target, ControlKind kind, uint64_t now) const {
		const size_t landed = CountLanded(target, kind, now);
		return landed < shares.size() ? shares[landed] : 0.f;
	}

	void ControlFatigue::Landed(uint32_t target, ControlKind kind, uint64_t now) {
		const auto landed = CountLanded(target, kind, now);
		// One more on top of a full count (a stack) does not make it last longer.
		if (landed < shares.size()) {
			mTargets[target][static_cast<size_t>(kind)] = { now + memoryMs, landed + 1 };
		}
	}

	void ControlFatigue::Forget(uint32_t target) {
		mTargets.erase(target);
	}

	uint32_t ControlFatigue::CountLanded(uint32_t target, ControlKind kind, uint64_t now) const {
		const auto it = mTargets.find(target);
		if (it == mTargets.end()) {
			return 0;
		}
		const auto& memory = it->second[static_cast<size_t>(kind)];
		return now < memory.endsAt ? memory.landed : 0;
	}
}
