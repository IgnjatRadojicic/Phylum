
// Include
#include "combatevent.h"

// Game
namespace Game {
	CombatEventFlags operator|(CombatEventFlags left, CombatEventFlags right) {
		return static_cast<CombatEventFlags>(static_cast<uint32_t>(left) | static_cast<uint32_t>(right));
	}

	CombatEvent CombatEvent::Healed(uint32_t target, uint32_t source, float amount, bool isCritical, float healthBefore, float healthAfter) {
		CombatEvent event;
		event.mTargetId = target;
		event.mSourceId = source;
		event.mDeltaHealth = -amount;
		event.mIntegerHpChange = static_cast<int32_t>(healthBefore) - static_cast<int32_t>(healthAfter);
		event.mFlags = isCritical ? CombatEventFlags::Heal | CombatEventFlags::Critical : CombatEventFlags::Heal;
		return event;
	}

	CombatEvent CombatEvent::Revived(uint32_t target, uint32_t source) {
		CombatEvent event;
		event.mTargetId = target;
		event.mSourceId = source;
		event.mFlags = CombatEventFlags::Resurrected;
		return event;
	}

	CombatEvent CombatEvent::Immune(uint32_t target) {
		CombatEvent event;
		event.mTargetId = target;
		event.mFlags = CombatEventFlags::Immune;
		return event;
	}
}
