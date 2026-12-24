
// Include
#include "gamemanager.h"
#include "config.h"
#include "raknet/server.h"

#include <utility>

// Game
namespace Game {
	// GameManager
	std::map<uint32_t, InstancePtr> GameManager::sGames;
	std::map<std::string, Matchmaking> GameManager::sMatchmaking;

	InstancePtr GameManager::CreateGame() {
		// Never reused, so a new game cannot take the id of one the client was told is destroyed.
		static uint32_t nextId = 1;
		const uint32_t id = nextId++;

		auto game = Instance::Create(id);
		sGames[game->GetId()] = game;
		return game;
	}

	void GameManager::RemoveAllGames() {
		for (const auto& [_, game] : std::exchange(sGames, {})) {
			// Others may still hold on to it, so it is stopped and not just let go.
			game->Stop();
		}
	}

	void GameManager::RemoveGame(uint32_t id) {
		auto it = sGames.find(id);
		if (it != sGames.end()) {
			// Stopped here, not when the last pointer goes: its server holds the game port until it
			// stops, and the next game cannot start without it. Never call this from the game's own thread.
			it->second->Stop();
			sGames.erase(it);
		}
	}

	InstancePtr GameManager::GetGame(uint32_t id) {
		auto it = sGames.find(id);
		return (it != sGames.end()) ? it->second : nullptr;
	}

	void GameManager::StartGame(uint32_t id) {
		auto game = GetGame(id);
		if (game) {
			game->Start();
		} else {
			// Game doesn't exist.
		}
	}

	InstancePtr GameManager::GetNewestGame() {
		return sGames.empty() ? nullptr : sGames.rbegin()->second;
	}

	InstancePtr GameManager::GetWaitingGame() {
		if (Config::GetU32(CONFIG_TEST_PARTY_SIZE) < 2) {
			return nullptr;
		}
		for (const auto& [_, game] : sGames) {
			if (game->GetRoster().IsOpen() && !game->GetRoster().IsEmpty()) {
				return game;
			}
		}
		return nullptr;
	}

	Matchmaking& GameManager::StartMatchmaking() {
		return sMatchmaking["test"];
	}
}
