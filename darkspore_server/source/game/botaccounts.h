
#ifndef _GAME_BOTACCOUNTS_HEADER
#define _GAME_BOTACCOUNTS_HEADER

// Include
#include "botbrain.h"

#include "sporenet/user.h"

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string_view>

// Game
namespace Game {
	// BotAccounts
	// The bots that players invite by name: easybot, normalbot or hardbot. Each has an account as a player has, so that the
	// game's own screens show it. It is only in memory, and nobody can sign in with it. Safe from any thread.
	class BotAccounts {
		public:
			using IsFree = std::function<bool(const SporeNet::User&)>;

			static BotAccounts& Instance();

			// How well a bot of this name plays. Nothing for a name that is no bot's.
			static std::optional<BotBrain::Skill> ReadName(std::string_view name);

			// One that is free, a new one if there is none.
			SporeNet::UserPtr Take(BotBrain::Skill skill, const IsFree& isFree);
			// Nothing for one who is no bot.
			std::optional<BotBrain::Skill> GetSkill(int64_t userId) const;

			// All of the player's heroes, with items the player has. They are copies: nothing that happens to them comes back to
			// the player. Three of them are in the bot's squads.
			static void Dress(SporeNet::User& bot, const SporeNet::User& owner);
			// Three others, for a level with these enemies. A bot's squad for matches stays as it is.
			static void ChooseHeroes(SporeNet::User& bot, std::span<const uint32_t> enemyNouns);

		private:
			struct Entry {
				BotBrain::Skill skill;
				SporeNet::UserPtr user;
			};

			mutable std::mutex mMutex;
			std::map<int64_t, Entry> mBots;
	};
}

#endif
