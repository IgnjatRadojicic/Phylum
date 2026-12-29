
// Include
#include "config.h"
#include "version.h"

#include <pugixml.hpp>

#include <array>
#include <iostream>
#include <string>
#include <vector>

#ifdef _MSC_VER
#include <string.h>
#define STRCMP_CASE_SENSITIVE _stricmp
#else
#include <strings.h>
#define STRCMP_CASE_SENSITIVE strcasecmp
#endif

// Game
namespace Game {
	// Config
	std::array<std::string, CONFIG_END> Config::mConfig;
	std::map<std::string, std::string, std::less<>> Config::mRules;

	std::string Config::RecapVersion() {
		return RECAP_VERSION_STRING;
	}

	void Config::Load(const std::string& path) {
		const auto get_path_value = [](std::string& value) -> std::string& {
			if (value.back() != '/') {
				value.push_back('/');
			}
			return value;
		};

		const auto parse_config_value = [&](pugi::xml_node& node) {
			std::string name = node.attribute("key").value();
			std::string value = node.attribute("value").value();
			if (constexpr std::string_view rule = "RULE_"; name.starts_with(rule)) {
				mRules[name.substr(rule.size())] = value;
				return;
			}
			if (name == "SKIP_LAUNCHER") {
				mConfig[CONFIG_SKIP_LAUNCHER] = value;
			} else if (name == "VERSION_LOCKED") {
				mConfig[CONFIG_VERSION_LOCKED] = value;
			} else if (name == "SINGLEPLAYER_ONLY") {
				mConfig[CONFIG_SINGLEPLAYER_ONLY] = value;
			} else if (name == "SERVER_HOST") {
				mConfig[CONFIG_SERVER_HOST] = value;
			} else if (name == "SERVER_WEB_NAME") {
				mConfig[CONFIG_SERVER_WEB_NAME] = value;
			} else if (name == "SERVER_REDIRECTOR_PORT") {
				mConfig[CONFIG_SERVER_REDIRECTOR_PORT] = value;
			} else if (name == "SERVER_BLAZE_PORT") {
				mConfig[CONFIG_SERVER_BLAZE_PORT] = value;
			} else if (name == "SERVER_PSS_PORT") {
				mConfig[CONFIG_SERVER_PSS_PORT] = value;
			} else if (name == "SERVER_TICK_PORT") {
				mConfig[CONFIG_SERVER_TICK_PORT] = value;
			} else if (name == "SERVER_TELEMETRY_PORT") {
				mConfig[CONFIG_SERVER_TELEMETRY_PORT] = value;
			} else if (name == "SERVER_QOS_PORT") {
				mConfig[CONFIG_SERVER_QOS_PORT] = value;
			} else if (name == "SERVER_LEVEL_PORTS") {
				mConfig[CONFIG_SERVER_LEVEL_PORTS] = value;
			} else if (name == "SERVER_HTTP_PORT") {
				mConfig[CONFIG_SERVER_HTTP_PORT] = value;
			} else if (name == "SERVER_HTTP_TELEMETRY_PORT") {
				mConfig[CONFIG_SERVER_HTTP_TELEMETRY_PORT] = value;
			} else if (name == "SERVER_HTTP_QOS_PORT") {
				mConfig[CONFIG_SERVER_HTTP_QOS_PORT] = value;
			} else if (name == "STORAGE_PATH") {
				mConfig[CONFIG_STORAGE_PATH] = get_path_value(value);
			} else if (name == "WWW_STATIC_PATH") {
				mConfig[CONFIG_WWW_STATIC_PATH] = value;
			} else if (name == "DARKSPORE_INDEX_PAGE_PATH") {
				mConfig[CONFIG_DARKSPORE_INDEX_PAGE_PATH] = value;
			} else if (name == "TEMPLATE_CREATURE_PATH") {
				mConfig[CONFIG_TEMPLATE_CREATURE_PATH] = value;
			} else if (name == "TEST_MOB_HEALTH") {
				mConfig[CONFIG_TEST_MOB_HEALTH] = value;
			} else if (name == "TEST_FREE_MANA") {
				mConfig[CONFIG_TEST_FREE_MANA] = value;
			} else if (name == "TEST_FULL_OVERDRIVE") {
				mConfig[CONFIG_TEST_FULL_OVERDRIVE] = value;
			} else if (name == "TEST_ENEMIES_AT_SPAWN") {
				mConfig[CONFIG_TEST_ENEMIES_AT_SPAWN] = value;
			} else if (name == "TEST_LAYOUT_SEED") {
				mConfig[CONFIG_TEST_LAYOUT_SEED] = value;
			} else if (name == "TEST_START_AT") {
				mConfig[CONFIG_TEST_START_AT] = value;
			} else if (name == "TEST_PARTY_SIZE") {
				mConfig[CONFIG_TEST_PARTY_SIZE] = value;
			} else if (name == "TEST_EVERYTHING_UNLOCKED") {
				mConfig[CONFIG_TEST_EVERYTHING_UNLOCKED] = value;
			} else if (name == "AI_MOBS") {
				mConfig[CONFIG_AI_MOBS] = value;
			} else if (name == "DEV_COMMANDS") {
				mConfig[CONFIG_DEV_COMMANDS] = value;
			} else if (name == "LOG_PACKETS") {
				mConfig[CONFIG_LOG_PACKETS] = value;
			} else if (name == "CHECK_HERO_COST") {
				mConfig[CONFIG_CHECK_HERO_COST] = value;
			} else if (name == "CHECK_LEVELS") {
				mConfig[CONFIG_CHECK_LEVELS] = value;
			} else if (name == "WATCH_JUMPS") {
				mConfig[CONFIG_WATCH_JUMPS] = value;
			} else if (name == "LIVE_LOG") {
				mConfig[CONFIG_LIVE_LOG] = value;
			} else if (name == "HERO_EDITS_PER_HOUR") {
				mConfig[CONFIG_HERO_EDITS_PER_HOUR] = value;
			} else if (name == "CHAT_AT_ONCE") {
				mConfig[CONFIG_CHAT_AT_ONCE] = value;
			} else if (name == "CHAT_MS_PER_MESSAGE") {
				mConfig[CONFIG_CHAT_MS_PER_MESSAGE] = value;
			} else if (name == "CHAT_LONGEST") {
				mConfig[CONFIG_CHAT_LONGEST] = value;
			} else if (name == "CHAT_SAME_AGAIN_MS") {
				mConfig[CONFIG_CHAT_SAME_AGAIN_MS] = value;
			} else if (name == "CHAT_MUTE_AFTER") {
				mConfig[CONFIG_CHAT_MUTE_AFTER] = value;
			} else if (name == "CHAT_MUTE_MS") {
				mConfig[CONFIG_CHAT_MUTE_MS] = value;
			} else if (name == "CHAT_LOBBY") {
				mConfig[CONFIG_CHAT_LOBBY] = value;
			} else if (name == "CHAT_BLOCKED_WORDS") {
				mConfig[CONFIG_CHAT_BLOCKED_WORDS] = value;
			} else if (name == "CHAT_INVITES_AT_ONCE") {
				mConfig[CONFIG_CHAT_INVITES_AT_ONCE] = value;
			} else if (name == "CHAT_MS_PER_INVITE") {
				mConfig[CONFIG_CHAT_MS_PER_INVITE] = value;
			} else if (name == "TEMPLATE_CREATURE_PARTS_PATH") {
				mConfig[CONFIG_TEMPLATE_CREATURE_PARTS_PATH] = value;
			} else {
				std::cout << "Game::Config: Unknown config value '" << name << "'" << std::endl;
			}
		};

		mConfig[CONFIG_SKIP_LAUNCHER] = "false";
		mConfig[CONFIG_VERSION_LOCKED] = "false";
		mConfig[CONFIG_SINGLEPLAYER_ONLY] = "true";
		mConfig[CONFIG_SERVER_HOST] = "127.0.0.1";
		mConfig[CONFIG_SERVER_WEB_NAME] = "";
		mConfig[CONFIG_SERVER_REDIRECTOR_PORT] = "42127";
		mConfig[CONFIG_SERVER_BLAZE_PORT] = "10041";
		mConfig[CONFIG_SERVER_PSS_PORT] = "8443";
		mConfig[CONFIG_SERVER_TICK_PORT] = "8999";
		mConfig[CONFIG_SERVER_TELEMETRY_PORT] = "9988";
		mConfig[CONFIG_SERVER_QOS_PORT] = "3660"; // Not 3659, where the game asks for its level
		mConfig[CONFIG_SERVER_LEVEL_PORTS] = "3659,3661,3662,3663"; // As many levels can run at once
		mConfig[CONFIG_SERVER_HTTP_PORT] = "8081";
		mConfig[CONFIG_SERVER_HTTP_TELEMETRY_PORT] = "8080";
		mConfig[CONFIG_SERVER_HTTP_QOS_PORT] = "17502";
		mConfig[CONFIG_STORAGE_PATH] = "storage/";
		mConfig[CONFIG_WWW_STATIC_PATH] = "data/www/static/";
		mConfig[CONFIG_DARKSPORE_INDEX_PAGE_PATH] = "index.html";
		mConfig[CONFIG_TEMPLATE_CREATURE_PATH] = "data/creature_templates.json";
		mConfig[CONFIG_TEMPLATE_CREATURE_PARTS_PATH] = "data/creature_parts_templates.json";
		mConfig[CONFIG_TEST_MOB_HEALTH] = "0";
		mConfig[CONFIG_TEST_FREE_MANA] = "0";
		mConfig[CONFIG_TEST_FULL_OVERDRIVE] = "0";
		mConfig[CONFIG_TEST_ENEMIES_AT_SPAWN] = "0";
		mConfig[CONFIG_TEST_LAYOUT_SEED] = "0";
		mConfig[CONFIG_TEST_START_AT] = "";
		mConfig[CONFIG_TEST_PARTY_SIZE] = "1";
		mConfig[CONFIG_TEST_EVERYTHING_UNLOCKED] = "false";
		mConfig[CONFIG_AI_MOBS] = "true";
		mConfig[CONFIG_DEV_COMMANDS] = "false";
		mConfig[CONFIG_LOG_PACKETS] = "false";
		mConfig[CONFIG_CHECK_HERO_COST] = "false";
		mConfig[CONFIG_HERO_EDITS_PER_HOUR] = "0";
		mConfig[CONFIG_CHECK_LEVELS] = "false";
		mConfig[CONFIG_WATCH_JUMPS] = "false";
		mConfig[CONFIG_LIVE_LOG] = "true";
		mConfig[CONFIG_CHAT_AT_ONCE] = "0";
		mConfig[CONFIG_CHAT_MS_PER_MESSAGE] = "2000";
		mConfig[CONFIG_CHAT_LONGEST] = "0";
		mConfig[CONFIG_CHAT_SAME_AGAIN_MS] = "0";
		mConfig[CONFIG_CHAT_MUTE_AFTER] = "0";
		mConfig[CONFIG_CHAT_MUTE_MS] = "300000";
		mConfig[CONFIG_CHAT_LOBBY] = "true";
		mConfig[CONFIG_CHAT_BLOCKED_WORDS] = "";
		mConfig[CONFIG_CHAT_INVITES_AT_ONCE] = "0";
		mConfig[CONFIG_CHAT_MS_PER_INVITE] = "10000";

		pugi::xml_document document;
		if (auto parse_result = document.load_file(path.c_str())) {
			for (auto& child : document.child("configs")) {
				parse_config_value(child);
			}
		} else {
			GenerateDefault(path);
		}
	}

	const std::string& Config::Get(ConfigKey key) {
		return mConfig[key];
	}

	std::string Config::GetRule(std::string_view name) {
		const auto rule = mRules.find(name);
		return rule == mRules.end() ? std::string() : rule->second;
	}

	bool Config::GetBool(ConfigKey key) {
		const auto& str = Get(key);
		if (str == "1") {
			return true;
		} else if (STRCMP_CASE_SENSITIVE(str.c_str(), "true") == 0) {
			return true;
		} else {
			return false;
		}
 	}

	int16_t Config::GetI16(ConfigKey key) {
		return static_cast<int16_t>(std::stol(Get(key), nullptr, 0));
	}

	int32_t Config::GetI32(ConfigKey key) {
		return static_cast<int32_t>(std::stol(Get(key), nullptr, 0));
	}

	int64_t Config::GetI64(ConfigKey key) {
		return static_cast<int64_t>(std::stoll(Get(key), nullptr, 0));
	}

	uint16_t Config::GetU16(ConfigKey key) {
		return static_cast<uint16_t>(std::stoul(Get(key), nullptr, 0));
	}

	uint32_t Config::GetU32(ConfigKey key) {
		return static_cast<uint32_t>(std::stoul(Get(key), nullptr, 0));
	}

	uint64_t Config::GetU64(ConfigKey key) {
		return static_cast<uint64_t>(std::stoull(Get(key), nullptr, 0));
	}

	void Config::Set(ConfigKey key, const std::string& value) {
		mConfig[key] = value;
	}

	void Config::GenerateDefault(const std::string& path) {
		const auto value_to_string = [](ConfigKey value) {
			switch (value) {
				case CONFIG_SKIP_LAUNCHER: return "SKIP_LAUNCHER";
				case CONFIG_VERSION_LOCKED: return "VERSION_LOCKED";
				case CONFIG_SINGLEPLAYER_ONLY: return "SINGLEPLAYER_ONLY";
				case CONFIG_SERVER_HOST: return "SERVER_HOST";
				case CONFIG_SERVER_WEB_NAME: return "SERVER_WEB_NAME";
				case CONFIG_SERVER_REDIRECTOR_PORT: return "SERVER_REDIRECTOR_PORT";
				case CONFIG_SERVER_BLAZE_PORT: return "SERVER_BLAZE_PORT";
				case CONFIG_SERVER_PSS_PORT: return "SERVER_PSS_PORT";
				case CONFIG_SERVER_TICK_PORT: return "SERVER_TICK_PORT";
				case CONFIG_SERVER_TELEMETRY_PORT: return "SERVER_TELEMETRY_PORT";
				case CONFIG_SERVER_QOS_PORT: return "SERVER_QOS_PORT";
				case CONFIG_SERVER_LEVEL_PORTS: return "SERVER_LEVEL_PORTS";
				case CONFIG_SERVER_HTTP_PORT: return "SERVER_HTTP_PORT";
				case CONFIG_SERVER_HTTP_TELEMETRY_PORT: return "SERVER_HTTP_TELEMETRY_PORT";
				case CONFIG_SERVER_HTTP_QOS_PORT: return "SERVER_HTTP_QOS_PORT";
				case CONFIG_STORAGE_PATH: return "STORAGE_PATH";
				case CONFIG_WWW_STATIC_PATH: return "WWW_STATIC_PATH";
				case CONFIG_DARKSPORE_INDEX_PAGE_PATH: return "DARKSPORE_INDEX_PAGE_PATH";
				case CONFIG_TEMPLATE_CREATURE_PATH: return "TEMPLATE_CREATURE_PATH";
				case CONFIG_TEMPLATE_CREATURE_PARTS_PATH: return "TEMPLATE_CREATURE_PARTS_PATH";
				case CONFIG_TEST_MOB_HEALTH: return "TEST_MOB_HEALTH";
				case CONFIG_TEST_FREE_MANA: return "TEST_FREE_MANA";
				case CONFIG_TEST_FULL_OVERDRIVE: return "TEST_FULL_OVERDRIVE";
				case CONFIG_TEST_ENEMIES_AT_SPAWN: return "TEST_ENEMIES_AT_SPAWN";
				case CONFIG_TEST_LAYOUT_SEED: return "TEST_LAYOUT_SEED";
				case CONFIG_TEST_START_AT: return "TEST_START_AT";
				case CONFIG_TEST_PARTY_SIZE: return "TEST_PARTY_SIZE";
				case CONFIG_TEST_EVERYTHING_UNLOCKED: return "TEST_EVERYTHING_UNLOCKED";
				case CONFIG_AI_MOBS: return "AI_MOBS";
				case CONFIG_DEV_COMMANDS: return "DEV_COMMANDS";
				case CONFIG_LOG_PACKETS: return "LOG_PACKETS";
				case CONFIG_CHECK_HERO_COST: return "CHECK_HERO_COST";
				case CONFIG_HERO_EDITS_PER_HOUR: return "HERO_EDITS_PER_HOUR";
				case CONFIG_CHECK_LEVELS: return "CHECK_LEVELS";
				case CONFIG_WATCH_JUMPS: return "WATCH_JUMPS";
				case CONFIG_LIVE_LOG: return "LIVE_LOG";
				case CONFIG_CHAT_AT_ONCE: return "CHAT_AT_ONCE";
				case CONFIG_CHAT_MS_PER_MESSAGE: return "CHAT_MS_PER_MESSAGE";
				case CONFIG_CHAT_LONGEST: return "CHAT_LONGEST";
				case CONFIG_CHAT_SAME_AGAIN_MS: return "CHAT_SAME_AGAIN_MS";
				case CONFIG_CHAT_MUTE_AFTER: return "CHAT_MUTE_AFTER";
				case CONFIG_CHAT_MUTE_MS: return "CHAT_MUTE_MS";
				case CONFIG_CHAT_LOBBY: return "CHAT_LOBBY";
				case CONFIG_CHAT_BLOCKED_WORDS: return "CHAT_BLOCKED_WORDS";
				case CONFIG_CHAT_INVITES_AT_ONCE: return "CHAT_INVITES_AT_ONCE";
				case CONFIG_CHAT_MS_PER_INVITE: return "CHAT_MS_PER_INVITE";
				default: return "UNKNOWN";
			}
		};

		pugi::xml_document document;
		if (auto configs = document.append_child("configs")) {
			for (size_t i = 0; i < mConfig.size(); ++i) {
				auto config = configs.append_child("config");
				config.append_attribute("key").set_value(value_to_string(static_cast<ConfigKey>(i)));
				config.append_attribute("value").set_value(mConfig[i].c_str());
			}
		}

		if (document.save_file(path.c_str(), "\t", 1U, pugi::encoding_latin1)) {
			std::cout << "Generated a default config.xml" << std::endl;
		} else {
			std::cout << "Could not generate a default config.xml" << std::endl;
		}
	}
}
