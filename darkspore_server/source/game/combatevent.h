
#ifndef _GAME_COMBATEVENT_HEADER
#define _GAME_COMBATEVENT_HEADER

// Include
#include <glm/glm.hpp>

#include <cstdint>

// Predefined
namespace RakNet {
	class BitStream;
}

// Game
namespace Game {
	enum class CombatEventFlags : uint32_t {
		None = 0x000000,
		Damage = 0x000001,
		Heal = 0x000002,
		KillingBlow = 0x000004,
		Critical = 0x000008,
		Deflect = 0x000010,
		Dodge = 0x000020,
		Immune = 0x000040,
		Resist = 0x000080,
		Resurrected = 0x000100,
		NoReaction = 0x000200, // No sound for a hit on your own hero (0x4e2ca0)
		Slowed = 0x000800,
		Stunned = 0x001000,
		Taunted = 0x004000,
		Supressed = 0x008000,
		Rooted = 0x010000,
		Terrified = 0x020000,
		Banished = 0x040000,
	};

	CombatEventFlags operator|(CombatEventFlags left, CombatEventFlags right);

	class CombatEvent {
		public:
			// A heal, as the original sends it (0x9e5800): the client shows a change above zero as damage and one
			// below as healing. The number it draws is the whole one, which counts only what the bar gained.
			static CombatEvent Healed(uint32_t target, uint32_t source, float amount, bool isCritical, float healthBefore, float healthAfter);
			static CombatEvent Revived(uint32_t target, uint32_t source);
			static CombatEvent Immune(uint32_t target);

			void WriteReflection(RakNet::BitStream& stream) const;

		public:
			glm::vec3 mDirection {};

			CombatEventFlags mFlags = CombatEventFlags::None;

			uint32_t mTargetId = 0;
			uint32_t mSourceId = 0;
			uint32_t mAbilityId = 0;

			int32_t mIntegerHpChange = 0;

			float mDeltaHealth = 0;
			float mAbsorbedAmount = 0;
	};
}

#endif
