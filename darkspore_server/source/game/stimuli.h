
#ifndef _GAME_STIMULI_HEADER
#define _GAME_STIMULI_HEADER

// Include
#include <cstdint>
#include <vector>

// Game
namespace Game {
	// The script's nStimulusFlags that the server raises.
	namespace StimulusFlag {
		enum : uint32_t {
			AllyOfSameTypeDied = 0x40,
			AllyDied = 0x100
		};
	}

	// Stimuli
	// What an NPC lately went through, for its conditions to ask about (nGameObject.IsStimulusActive,
	// 0xa030f0). Each is a flag with an end; raised again, it starts over (0xa64690).
	class Stimuli {
		public:
			// The client keeps an agent's aggro stimuli this long (0x9e474a, 0x9e47da). It has no code
			// that raises a death, so the same time for those is an estimate.
			static constexpr uint64_t milliseconds = 10000;

			void Raise(uint32_t flag, uint64_t now);
			void Clear(uint32_t flags);
			bool IsActive(uint32_t flags, uint64_t now) const;

		private:
			struct Entry {
				uint32_t flag = 0;
				uint64_t endsAt = 0;
			};

			std::vector<Entry> mEntries;
	};
}

#endif
