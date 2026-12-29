
#ifndef _GAME_CONFIG_HEADER
#define _GAME_CONFIG_HEADER

// Include
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

// Game
namespace Game {
	// Config
	enum ConfigKey {
		CONFIG_SKIP_LAUNCHER = 0,
		CONFIG_VERSION_LOCKED,
		CONFIG_SINGLEPLAYER_ONLY,
		CONFIG_SERVER_HOST,
		CONFIG_SERVER_WEB_NAME, // Where the game looks for the web part, always on port 80. Empty for SERVER_HOST
		CONFIG_SERVER_REDIRECTOR_PORT,
		CONFIG_SERVER_BLAZE_PORT,
		CONFIG_SERVER_PSS_PORT,
		CONFIG_SERVER_TICK_PORT,
		CONFIG_SERVER_TELEMETRY_PORT,
		CONFIG_SERVER_QOS_PORT,
		CONFIG_SERVER_LEVEL_PORTS,
		CONFIG_SERVER_HTTP_PORT,
		CONFIG_SERVER_HTTP_TELEMETRY_PORT,
		CONFIG_SERVER_HTTP_QOS_PORT,
		CONFIG_STORAGE_PATH,
		CONFIG_WWW_STATIC_PATH,
		CONFIG_DARKSPORE_INDEX_PAGE_PATH,
		CONFIG_TEMPLATE_CREATURE_PATH,
		CONFIG_TEMPLATE_CREATURE_PARTS_PATH,
		CONFIG_TEST_MOB_HEALTH,
		// 1 lets casts cost no mana, until orbs refill it as in the game
		CONFIG_TEST_FREE_MANA,
		// 1 starts the player with a full Overdrive bar, for testing
		CONFIG_TEST_FULL_OVERDRIVE,
		// How many of the level's enemies to put around the hero's spawn point, for testing. 0 puts none.
		CONFIG_TEST_ENEMIES_AT_SPAWN,
		// The seed that chooses the level's layout, to test the same one every time. 0 rolls a new one.
		CONFIG_TEST_LAYOUT_SEED,
		CONFIG_TEST_START_AT,
		// How many players a mission waits for, for testing without a party. Whoever starts one while another waits joins it.
		CONFIG_TEST_PARTY_SIZE,
		// true gives new accounts every hero, part and upgrade, for testing.
		CONFIG_TEST_EVERYTHING_UNLOCKED,
		// true lets mobs run their AI gambits too. Off, only hero summons (pets, turrets) do, and mobs
		// keep the first-aggro cast they had before.
		CONFIG_AI_MOBS,
		// true takes development commands (docs/devcommands.md)
		CONFIG_DEV_COMMANDS,
		CONFIG_LOG_PACKETS,
		// true: the server works out itself what a hero edit costs. For servers where players do not know each other.
		CONFIG_CHECK_HERO_COST,
		// Each edit stores two pictures. 0: no limit
		CONFIG_HERO_EDITS_PER_HOUR,
		CONFIG_CHECK_LEVELS, // Whether a player may only start levels up to the one after their last. Else the game says which, and a changed one can say any
		CONFIG_WATCH_JUMPS,  // Whether the log tells of heroes that are suddenly elsewhere (JumpWatch)
		CONFIG_LIVE_LOG,     // Whether everything that happens in a level is written down, for looking into faults. Several megabytes an hour
		// The chat (ChatRules). 0 and empty: no limit, as at home
		CONFIG_CHAT_AT_ONCE,
		CONFIG_CHAT_MS_PER_MESSAGE,
		CONFIG_CHAT_LONGEST,
		CONFIG_CHAT_SAME_AGAIN_MS,
		CONFIG_CHAT_MUTE_AFTER,
		CONFIG_CHAT_MUTE_MS,
		CONFIG_CHAT_LOBBY,
		CONFIG_CHAT_BLOCKED_WORDS,
		CONFIG_CHAT_INVITES_AT_ONCE,
		CONFIG_CHAT_MS_PER_INVITE,
		CONFIG_END
	};

	class Config {
		public:
			static std::string RecapVersion();

			static void Load(const std::string& path);

			static const std::string& Get(ConfigKey key);
			static bool GetBool(ConfigKey key);
			static int16_t GetI16(ConfigKey key);
			static int32_t GetI32(ConfigKey key);
			static int64_t GetI64(ConfigKey key);
			static uint16_t GetU16(ConfigKey key);
			static uint32_t GetU32(ConfigKey key);
			static uint64_t GetU64(ConfigKey key);
			static void Set(ConfigKey key, const std::string& value);
			// What the host has chosen for one of the game's rules (GameRules). Empty if nothing.
			static std::string GetRule(std::string_view name);

		private:
			static void GenerateDefault(const std::string& path);
		
		private:
			static std::array<std::string, CONFIG_END> mConfig;
			static std::map<std::string, std::string, std::less<>> mRules;
	};
}

#endif
