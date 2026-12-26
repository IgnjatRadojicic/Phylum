
// Include
#include "objectivescripts.h"

#include "utils/functions.h"

// Game
namespace Game {
	namespace {
		// nObjectiveFns
		enum Function { Init = 1, HandleEvent = 2, ObjectiveStatus = 3 };
	}

	ObjectiveScripts::ObjectiveScripts(Report report) : mReport(std::move(report)) {}

	void ObjectiveScripts::Register(const std::string& name, sol::table definition) {
		mDefinitions.insert_or_assign(name, std::move(definition));
	}

	size_t ObjectiveScripts::Size() const {
		return mDefinitions.size();
	}

	std::vector<ObjectiveScript> ObjectiveScripts::Get(const std::vector<std::string>& names) const {
		std::vector<ObjectiveScript> scripts;
		for (const auto& name : names) {
			if (const auto definition = mDefinitions.find(name); definition != mDefinitions.end()) {
				scripts.push_back(Build(utils::hash_id(name), definition->second));
			}
		}
		return scripts;
	}

	ObjectiveScript ObjectiveScripts::Build(uint32_t id, const sol::table& definition) const {
		// Each runs in a context of its own, where its private data stays (nObjective.CallFunctionInContext).
		const auto run = [id, definition, report = mReport](Function function, const auto&... arguments) {
			const sol::state_view state(definition.lua_state());
			const sol::protected_function call = state["nObjective"]["CallFunctionInContext"];
			sol::protected_function_result result = call(id, definition[static_cast<int>(function)], arguments...);
			if (!result.valid()) {
				const sol::error error = result;
				report(error.what());
			}
			return result;
		};

		return {
			.id = id,
			.handledEvents = definition.get_or("handledEvents", 0u),
			.isGroup = definition.get_or("groupObjective", false),
			.isTimeRequired = definition.get_or("timeObjectiveRequires", false),
			.voiceover = definition.get_or("completedVoiceOver", 0u),
			.start = [run] { run(Init); },
			.handle = [run, definition](const ObjectiveEvent& event) {
				sol::state_view state(definition.lua_state());
				auto data = state.create_table();
				for (size_t slot = 0; slot < event.data.size(); ++slot) {
					data[slot] = event.data[slot];
				}
				const auto type = static_cast<uint32_t>(event.type);
				run(HandleEvent, type, state.create_table_with("type", type, "data", data));
			},
			.status = [run](uint8_t player) {
				const auto result = run(ObjectiveStatus, player);
				return result.valid() ? static_cast<ObjectiveMedal>(result.template get<sol::optional<int>>().value_or(0)) : ObjectiveMedal::InProgress;
			}
		};
	}
}
