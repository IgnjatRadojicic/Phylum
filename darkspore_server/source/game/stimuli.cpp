
// Include
#include "stimuli.h"

#include <algorithm>

// Game
namespace Game {
	void Stimuli::Raise(uint32_t flag, uint64_t now) {
		Clear(flag);
		mEntries.push_back({ flag, now + milliseconds });
	}

	void Stimuli::Clear(uint32_t flags) {
		std::erase_if(mEntries, [flags](const Entry& entry) { return (entry.flag & flags) != 0; });
	}

	bool Stimuli::IsActive(uint32_t flags, uint64_t now) const {
		return std::ranges::any_of(mEntries, [flags, now](const Entry& entry) {
			return (entry.flag & flags) != 0 && now < entry.endsAt;
		});
	}
}
