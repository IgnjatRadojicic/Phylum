
#ifndef _GAME_DEV_COMMANDS_HEADER
#define _GAME_DEV_COMMANDS_HEADER

// Include
#include "devcommandline.h"
#include "predefined.h"

#include <map>
#include <memory>
#include <string>
#include <string_view>

// Game
namespace Game {
	class Instance;

	// What the development commands have switched on in a game.
	struct DevCheats {
		bool heroesKeepHealth = false;
		bool castsAreFree = false;
		bool enemiesAreFrozen = false;
		// The change to its maximum health, by hero.
		std::map<uint32_t, uint32_t> toughness;
	};

	// Development commands (docs/devcommands.md), from the chat or over HTTP. Off unless DEV_COMMANDS is
	// on in the server config.
	class DevCommands {
		public:
			static bool AreEnabled();

			// From any thread but the game's own: runs the command there and waits for its answer.
			static std::string Run(const std::shared_ptr<Instance>& game, std::string_view text);

		private:
			explicit DevCommands(Instance& game);

			std::string Execute(const DevCommandLine& line);

			std::string God(const DevCommandLine& line);
			std::string Tough(const DevCommandLine& line);
			std::string LetBotPlay(const DevCommandLine& line);
			std::string ShortenRound(const DevCommandLine& line);
			std::string Free(const DevCommandLine& line);
			std::string Freeze(const DevCommandLine& line);
			std::string Heal(const DevCommandLine& line);
			std::string Teleport(const DevCommandLine& line);
			std::string Kill(const DevCommandLine& line);
			std::string Hurt(const DevCommandLine& line);
			std::string Spawn(const DevCommandLine& line);
			std::string Modify(const DevCommandLine& line);
			std::string ShowEffect(const DevCommandLine& line);
			std::string Drop(const DevCommandLine& line);
			std::string Unlock(const DevCommandLine& line);
			std::string Use(const DevCommandLine& line);
			std::string Where(const DevCommandLine& line);
			std::string Find(const DevCommandLine& line);
			std::string Help(const DevCommandLine& line);

			// Of the player the command names, or else of the first one.
			ObjectPtr GetHero() const;
			// The living creatures of other teams, nearest to the hero first.
			std::vector<ObjectPtr> GetEnemies(float radius) const;
			// The objects whose noun has this in its name, oldest first.
			std::vector<ObjectPtr> FindByName(std::string_view name) const;

		private:
			struct Command;
			static const std::vector<Command>& GetAll();

			Instance& mGame;
			std::string mPlayer;
	};
}

#endif
