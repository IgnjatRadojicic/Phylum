
// Include
#include "gamemanager.h"
#include "config.h"
#include "levelports.h"
#include "main.h"
#include "raknet/server.h"

#include <format>
#include <iostream>
#include <utility>

// Game
namespace Game {
	// GameManager
	std::map<uint32_t, InstancePtr> GameManager::sGames;
	std::map<std::string, Matchmaking> GameManager::sMatchmaking;

	InstancePtr GameManager::CreateGame() {
		return CreateGame([](uint16_t port) {
			if (RakNet::CanOpenPort(Application::GetApp().GetHostAddress(), port)) {
				return true;
			}
			std::cout << std::format("The level port {} cannot be opened. Another program may have it.", port) << std::endl;
			return false;
		});
	}

	InstancePtr GameManager::CreateOfflineGame() {
		return CreateGame(nullptr);
	}

	InstancePtr GameManager::CreateGame(const std::function<bool(uint16_t)>& canOpen) {
		static LevelPorts ports(LevelPorts::Parse(Config::Get(CONFIG_SERVER_LEVEL_PORTS)));
		auto port = ports.Take(canOpen);
		if (!port) {
			std::cout << "No port is left for another level." << std::endl;
			return nullptr;
		}

		// Never reused, so a new game cannot take the id of one the client was told is destroyed.
		static uint32_t nextId = 1;
		const uint32_t id = nextId++;

		auto game = Instance::Create(id, std::move(*port));
		sGames[game->GetId()] = game;
		return game;
	}

	void GameManager::RemoveAllGames() {
		for (const auto& [_, game] : std::exchange(sGames, {})) {
			// Others may still hold on to it, so it is stopped and not just let go.
			game->Stop();
		}
		GetPeerCloser().WaitForAll();
	}

	RakNet::PeerCloser& GameManager::GetPeerCloser() {
		static RakNet::PeerCloser closer;
		return closer;
	}

	void GameManager::RemoveGame(uint32_t id) {
		auto it = sGames.find(id);
		if (it != sGames.end()) {
			// Stopped here, not when the last pointer goes: its server holds the game port until it
			// stops, and there are only so many. Never call this from the game's own thread.
			it->second->Stop();
			sGames.erase(it);
		}
	}

	InstancePtr GameManager::GetGame(uint32_t id) {
		auto it = sGames.find(id);
		return (it != sGames.end()) ? it->second : nullptr;
	}

	bool GameManager::StartGame(uint32_t id) {
		const auto game = GetGame(id);
		return game && (game->Start() || game->HasStarted());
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
