// Include
#include "pingqueue.h"

#include <algorithm>

// RakNet
namespace RakNet {
	// PingQueue
	void PingQueue::Ask(Question question) {
		if (question == Question::LevelLoaded) {
			// What the level before left open is not answered any more.
			mAsked.clear();
		}
		mAsked.push_back(question);
	}

	PingQueue::Question PingQueue::TakeAnswer() {
		if (mAsked.empty()) {
			return Question::None;
		}
		const auto question = mAsked.front();
		mAsked.pop_front();
		return question;
	}

	bool PingQueue::IsWaitingFor(Question question) const {
		return std::ranges::find(mAsked, question) != mAsked.end();
	}
}
