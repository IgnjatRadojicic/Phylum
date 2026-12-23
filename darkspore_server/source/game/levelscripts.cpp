
// Include
#include "levelscripts.h"
#include "scriptsource.h"

#include <filesystem>
#include <iostream>

// Game
namespace Game {
	LevelScripts::LevelScripts(sol::state& state, Report report) : mState(state), mReport(std::move(report)) {}

	void LevelScripts::Load() {
		// The server's own half. The client runs the other, with the messages, from its own files.
		const std::string folder = "0x24F78AA1";
		const auto path = std::filesystem::path("data/serverdata") / folder;
		if (!std::filesystem::exists(path)) {
			return;
		}
		size_t loaded = 0;
		sol::protected_function require = mState["require"];
		// nLevelObject, which the listeners name. No other script asks for it.
		if (const sol::protected_function_result result = require("Lua!0xE5FF67D3.lua"); !result.valid()) {
			const sol::error error = result;
			std::cout << error.what() << std::endl;
		}
		for (const auto& script : ScriptSource::List(path)) {
			const sol::protected_function_result result = require(folder + "!" + script.filename().string());
			if (!result.valid()) {
				const sol::error error = result;
				std::cout << error.what() << std::endl;
			} else if (Has("n" + script.stem().string() + ".main")) {
				++loaded;
			}
		}
		std::cout << "Game level scripts: " << loaded << " loaded." << std::endl;
	}

	bool LevelScripts::Has(const std::string& name) const {
		return Find(name).valid();
	}

	bool LevelScripts::Run(const std::string& name, uint32_t marker, uint32_t object) {
		const auto script = Find(name);
		if (!script.valid()) {
			if (!name.empty()) {
				mReport("LEVEL no script " + name);
			}
			return false;
		}
		const sol::protected_function_result result = script(marker, object);
		if (!result.valid()) {
			const sol::error error = result;
			mReport("ERROR level script " + name + ": " + error.what());
			return false;
		}
		mReport("LEVEL script " + name);
		return true;
	}

	sol::main_protected_function LevelScripts::Find(const std::string& name) const {
		const auto dot = name.find('.');
		if (dot == std::string::npos) {
			return {};
		}
		const sol::object library = mState[name.substr(0, dot)];
		if (library.get_type() != sol::type::table) {
			return {};
		}
		const sol::object function = library.as<sol::table>()[name.substr(dot + 1)];
		return function.get_type() == sol::type::function ? function.as<sol::main_protected_function>() : sol::main_protected_function();
	}
}
