
// Include
#include "abilityscripts.h"
#include "scriptsource.h"

#include "utils/functions.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

// Game
namespace {
	// "anything" stands for all that the game would give a script: it can be called, indexed and counted with, and is
	// again itself. A script's own table comes from "new" or "newClass", and knows what the one it was made from knows.
	constexpr const char* emptyGame = R"(
		local anything, fresh = {}, nil
		local function same() return anything end
		local function never() return false end
		function fresh(parent)
			parent = parent or anything
			return setmetatable({}, { __index = function(_, key)
				if key == "new" then return fresh end
				return parent[key]
			end })
		end
		setmetatable(anything, {
			__index = function(_, key) return key == "new" and fresh or anything end,
			__newindex = function() end, __call = same, __concat = same, __unm = same, __add = same, __sub = same,
			__mul = same, __div = same, __mod = same, __pow = same, __lt = never, __le = never
		})
		local function module(known) return setmetatable(known, { __index = same }) end

		local register = register
		local scripts = {}
		local function first(value) return type(value) == "table" and rawget(value, 1) or value end
		local function keep(name, script)
			if type(name) == "string" and type(script) == "table" then
				scripts[hash(name)], scripts[script] = script, name
				register(name, first(script.localizedGroup), first(script.localizedName), first(script.localizedDescription))
			end
		end
		Class = module({ newClass = fresh })
		local function round(value) return math.floor(value + 0.5) end
		nUtil = module({ SPID = hash, ToGUID = number, Round = round })
		nMathUtil = module({ Clamp = function(value, least, most) return math.min(math.max(value, least), most) end })
		-- The scripts' own (global.lua)
		function GetRankedValueHelper(value, rank)
			if type(value) ~= "table" or value == anything then return value end
			return rawget(value, rank) or rawget(value, #value)
		end
		nModifier = module({ RegisterModifier = keep })
		-- Names stand for themselves, so that we see which one a script means.
		local names = setmetatable({}, { __index = function(_, name) return name end })
		nAttributeType, nAbilityPrimaryStat = names, names
		local weapon, stat
		nAbility = module({
			RegisterAbility = keep, GetRankedValueWithRank = GetRankedValueHelper,
			GetAbilityAttributeValue = function() return attribute(stat, "") end
		})
		nClient = module({
			GetWeaponDamage = function() return weapon end, GetMyPlayerObjectId = function() return 0 end,
			GetStackCount = function() return 0 end,
			GetPlayerObjectAttribute = function(name) return attribute(stat, name) end
		})
		-- Nobody is hurt on the ship.
		local function whole() return 1 end
		nPlayer = module({ GetCurrentDeckIndex = whole, GetHealthOfCreatureAtDeckIndex = whole, GetMaxHealthOfCreatureAtDeckIndex = whole })
		nAttribute = module({ GetAttributeValue = function(_, name) return attribute(stat, name) end })
		local function tuning(name) return function() return attribute(stat, name) end end
		nTuning = module({
			DefenseRatingPerPercent = tuning("DefenseRatingPerPercent"), DodgePercentCap = tuning("DodgePercentCap"),
			ResistPercentCap = tuning("ResistPercentCap")
		})

		function traits(ability)
			local script = scripts[ability]
			-- The game does not mind capitals in these names, and three scripts write them so.
			local function either(kind, small, capital)
				return type(script[capital]) == kind and script[capital] or script[small]
			end
			local source = either("number", "primaryAttributeStatDelegate", "PrimaryAttributeStatDelegate")
			return first(script.damageCoefficient), first(script.healingCoefficient), script.scalingAttribute,
				either("string", "primaryAttributeStat", "PrimaryAttributeStat"), scripts[source] and scripts[scripts[source]]
		end

		-- As nAbility.TranslateToken (global.lua), which finds the script by its namespace.
		function translate(ability, token, least, most, hero)
			local script = scripts[ability]
			weapon, stat = { least, most }, hero
			local own = script.TranslateToken
			local value = type(own) == "function" and own(token, 1, 0) or nil
			if type(value) == "number" then return value end
			local place = token == "minDamage" and 1 or token == "maxDamage" and 2
			if place then
				value = GetRankedValueHelper(script.damage, 1)
				return type(value) == "table" and rawget(value, place) or value
			end
			if token == "radius" or token == "maxStackCount" then return GetRankedValueHelper(script[token], 1) end
		end
		-- Some scripts make their table only if there is none yet.
		local isAbility = isAbility
		setmetatable(_G, { __index = function(_, name) if not isAbility(name) then return anything end end })
	)";

	int Hash(lua_State* L) {
		lua_pushnumber(L, lua_type(L, 1) == LUA_TSTRING ? utils::hash_id(lua_tostring(L, 1)) : 0);
		return 1;
	}

	int Number(lua_State* L) {
		lua_pushnumber(L, lua_type(L, 1) == LUA_TSTRING ? static_cast<uint32_t>(std::strtoul(lua_tostring(L, 1), nullptr, 0)) : 0);
		return 1;
	}

	uint32_t NumberAt(lua_State* L, int index) {
		return lua_type(L, index) == LUA_TNUMBER ? static_cast<uint32_t>(lua_tonumber(L, index)) : 0;
	}

	// The few of Lua's own functions that defining an ability needs.
	void Open(lua_State* L, const char* name, lua_CFunction function) {
		lua_pushcfunction(L, function);
		lua_setglobal(L, name);
	}

	int SetMetatable(lua_State* L) {
		lua_settop(L, 2);
		lua_setmetatable(L, 1);
		return 1;
	}

	int Type(lua_State* L) {
		lua_pushstring(L, luaL_typename(L, 1));
		return 1;
	}

	// "nAbility_X" and "nModifier_X" are made by the scripts themselves, all but the templates they are made from.
	int IsAbility(lua_State* L) {
		const std::string_view name = lua_type(L, 1) == LUA_TSTRING ? lua_tostring(L, 1) : "";
		const bool isMade = name.starts_with("nAbility_") || name.starts_with("nModifier_");
		lua_pushboolean(L, isMade && name.find("Template") == std::string_view::npos);
		return 1;
	}

	int Attribute(lua_State* L) {
		const auto* hero = static_cast<const Game::AbilityScripts::Hero*>(lua_touserdata(L, 1));
		lua_pushnumber(L, hero && hero->attribute && lua_type(L, 2) == LUA_TSTRING ? hero->attribute(lua_tostring(L, 2)) : 0);
		return 1;
	}

	int RawGet(lua_State* L) {
		lua_settop(L, 2);
		lua_rawget(L, 1);
		return 1;
	}
}

namespace Game {
	void AbilityScripts::Closer::operator()(lua_State* L) const {
		lua_close(L);
	}

	AbilityScripts::AbilityScripts() : mState(luaL_newstate()), mTexts(std::make_unique<std::unordered_map<uint32_t, Text>>()),
		mAsking(std::make_unique<std::mutex>()) {
		auto* L = mState.get();
		if (!L) {
			throw std::runtime_error("no memory for the abilities' scripts");
		}
		lua_pushvalue(L, LUA_GLOBALSINDEX);
		lua_setglobal(L, "_G");
		lua_pushcfunction(L, luaopen_math);
		lua_pushliteral(L, LUA_MATHLIBNAME);
		lua_call(L, 1, 0);
		Open(L, "hash", Hash);
		Open(L, "number", Number);
		Open(L, "setmetatable", SetMetatable);
		Open(L, "type", Type);
		Open(L, "rawget", RawGet);
		Open(L, "isAbility", IsAbility);
		Open(L, "attribute", Attribute);
		lua_pushlightuserdata(L, mTexts.get());
		lua_pushcclosure(L, Register, 1);
		lua_setglobal(L, "register");
		if (luaL_loadstring(L, emptyGame) != 0 || lua_pcall(L, 0, 0, 0) != 0) {
			throw std::runtime_error(lua_tostring(L, -1));
		}
	}

	int AbilityScripts::Register(lua_State* L) {
		auto& texts = *static_cast<std::unordered_map<uint32_t, Text>*>(lua_touserdata(L, lua_upvalueindex(1)));
		// What belongs to no hero alone names no table: all 141 texts of that kind are in this one.
		constexpr uint32_t sharedTable = 0x46a91a19;
		const auto table = NumberAt(L, 2);
		const Text text { table != 0 ? table : sharedTable, NumberAt(L, 3), NumberAt(L, 4) };
		if (text.name != 0) {
			texts.insert_or_assign(utils::hash_id(lua_tostring(L, 1)), text);
		}
		return 0;
	}

	bool AbilityScripts::Read(const std::string& script) {
		auto* L = mState.get();
		const bool ran = luaL_loadbuffer(L, script.data(), script.size(), "ability") == 0 && lua_pcall(L, 0, 0, 0) == 0;
		lua_settop(L, 0);
		return ran;
	}

	const AbilityScripts::Text* AbilityScripts::Find(uint32_t ability) const {
		const auto it = mTexts->find(ability);
		return it != mTexts->end() ? &it->second : nullptr;
	}

	void AbilityScripts::Ask(const char* function, uint32_t ability) const {
		auto* L = mState.get();
		lua_settop(L, 0);
		lua_getglobal(L, function);
		lua_pushnumber(L, ability);
	}

	AbilityScripts::Traits AbilityScripts::GetTraits(uint32_t ability) const {
		const std::lock_guard lock(*mAsking);
		auto* L = mState.get();
		Ask("traits", ability);
		if (lua_pcall(L, 1, 5, 0) != 0) {
			return {}; // No script made it
		}
		const auto number = [L](int index) { return lua_type(L, index) == LUA_TNUMBER ? static_cast<float>(lua_tonumber(L, index)) : 0.f; };
		const auto text = [L](int index) { return std::string(lua_type(L, index) == LUA_TSTRING ? lua_tostring(L, index) : ""); };
		return { .damageCoefficient = number(1), .healingCoefficient = number(2), .scalingAttribute = text(3), .shownAs = text(4), .shownFrom = text(5) };
	}

	std::optional<float> AbilityScripts::GetNumber(uint32_t ability, const std::string& token, const Hero& hero) const {
		const std::lock_guard lock(*mAsking);
		auto* L = mState.get();
		Ask("translate", ability);
		lua_pushstring(L, token.c_str());
		lua_pushnumber(L, hero.weaponMin);
		lua_pushnumber(L, hero.weaponMax);
		lua_pushlightuserdata(L, const_cast<Hero*>(&hero)); // Only handed back to Attribute, which reads it
		if (lua_pcall(L, 5, 1, 0) != 0 || lua_type(L, 1) != LUA_TNUMBER) {
			return std::nullopt;
		}
		return static_cast<float>(lua_tonumber(L, 1));
	}

	const AbilityScripts& AbilityScripts::Instance() {
		static const AbilityScripts texts = [] {
			AbilityScripts read;
			// Twice: one that is made from another may come before it, and only then finds what it gets from that.
			for (const auto folder : { "data/serverdata/Modifiers", "data/serverdata/Abilities", "data/serverdata/Modifiers", "data/serverdata/Abilities" }) {
				if (!std::filesystem::exists(folder)) {
					std::cout << "No abilities' scripts in " << folder << std::endl;
					continue;
				}
				for (const auto& path : ScriptSource::List(folder)) {
					try {
						read.Read(ScriptSource::Read(path));
					} catch (const std::runtime_error& error) {
						std::cout << "Cannot read " << path << ": " << error.what() << std::endl;
					}
				}
			}
			return read;
		}();
		return texts;
	}
}
