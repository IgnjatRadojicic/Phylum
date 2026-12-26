
// Include
#include "abilitytexts.h"
#include "scriptsource.h"

#include "utils/functions.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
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
		local function first(value) return type(value) == "table" and rawget(value, 1) or value end
		local function keep(name, script)
			if type(name) == "string" and type(script) == "table" then
				register(name, first(script.localizedGroup), first(script.localizedName), first(script.localizedDescription))
			end
		end
		Class = module({ newClass = fresh })
		nUtil = module({ SPID = hash, ToGUID = number })
		nAbility = module({ RegisterAbility = keep })
		nModifier = module({ RegisterModifier = keep })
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

	int RawGet(lua_State* L) {
		lua_settop(L, 2);
		lua_rawget(L, 1);
		return 1;
	}
}

namespace Game {
	void AbilityTexts::Closer::operator()(lua_State* L) const {
		lua_close(L);
	}

	AbilityTexts::AbilityTexts() : mState(luaL_newstate()), mTexts(std::make_unique<std::unordered_map<uint32_t, Text>>()) {
		auto* L = mState.get();
		if (!L) {
			throw std::runtime_error("no memory for the abilities' texts");
		}
		lua_pushvalue(L, LUA_GLOBALSINDEX);
		lua_setglobal(L, "_G");
		Open(L, "hash", Hash);
		Open(L, "number", Number);
		Open(L, "setmetatable", SetMetatable);
		Open(L, "type", Type);
		Open(L, "rawget", RawGet);
		Open(L, "isAbility", IsAbility);
		lua_pushlightuserdata(L, mTexts.get());
		lua_pushcclosure(L, Register, 1);
		lua_setglobal(L, "register");
		if (luaL_loadstring(L, emptyGame) != 0 || lua_pcall(L, 0, 0, 0) != 0) {
			throw std::runtime_error(lua_tostring(L, -1));
		}
	}

	int AbilityTexts::Register(lua_State* L) {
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

	bool AbilityTexts::Read(const std::string& script) {
		auto* L = mState.get();
		const bool ran = luaL_loadbuffer(L, script.data(), script.size(), "ability") == 0 && lua_pcall(L, 0, 0, 0) == 0;
		lua_settop(L, 0);
		return ran;
	}

	const AbilityTexts::Text* AbilityTexts::Find(uint32_t ability) const {
		const auto it = mTexts->find(ability);
		return it != mTexts->end() ? &it->second : nullptr;
	}

	const AbilityTexts& AbilityTexts::Instance() {
		static const AbilityTexts texts = [] {
			AbilityTexts read;
			// Twice: one that is made from another may come before it, and only then finds what it gets from that.
			for (const auto folder : { "data/serverdata/Modifiers", "data/serverdata/Abilities", "data/serverdata/Modifiers", "data/serverdata/Abilities" }) {
				if (!std::filesystem::exists(folder)) {
					std::cout << "No abilities' texts without " << folder << std::endl;
					continue;
				}
				for (const auto& path : ScriptSource::List(folder)) {
					try {
						read.Read(ScriptSource::Read(path));
					} catch (const std::runtime_error& error) {
						std::cout << "No texts from " << path << ": " << error.what() << std::endl;
					}
				}
			}
			return read;
		}();
		return texts;
	}
}
