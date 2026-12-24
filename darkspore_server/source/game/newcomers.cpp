// Include
#include "newcomers.h"

#include "instance.h"
#include "object.h"

#include "raknet/server.h"

#include <utility>

// Game
namespace Game {
	// Newcomers
	Newcomers::Newcomers(Instance& game) : mGame(game) {}

	void Newcomers::Add(const ObjectPtr& creature) {
		creature->HoldGrowth(true);
		mNew.push_back(creature);
	}

	void Newcomers::Update() {
		auto& server = mGame.GetServer();
		if (!mAsked.empty()) {
			if (server.IsWaitingForReaders()) {
				return;
			}
			for (const auto& asked : std::exchange(mAsked, {})) {
				if (const auto creature = asked.lock()) {
					creature->HoldGrowth(false);
				}
			}
		}
		if (!mNew.empty()) {
			mAsked = std::exchange(mNew, {});
			server.AskForReaders();
		}
	}
}
