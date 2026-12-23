// Include
#include "levelevents.h"

#include "utils/functions.h"

// Game
namespace Game {
	void LevelEvents::Listen(std::string_view event, std::function<void()> listener) {
		mListeners[utils::hash_id(event)].push_back(std::move(listener));
	}

	void LevelEvents::Announce(std::string_view event) const {
		if (const auto it = mListeners.find(utils::hash_id(event)); it != mListeners.end()) {
			for (const auto& listener : it->second) {
				listener();
			}
		}
	}
}
