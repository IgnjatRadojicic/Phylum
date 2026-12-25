
// Include
#include "requestfields.h"

// Blaze
namespace Blaze::RequestFields {
	namespace {
		const rapidjson::Value* Find(const rapidjson::Value& request, const char* name) {
			if (!request.IsObject()) {
				return nullptr;
			}
			const auto found = request.FindMember(name);
			return found != request.MemberEnd() ? &found->value : nullptr;
		}
	}

	uint64_t Integer(const rapidjson::Value& request, const char* name) {
		const auto value = Find(request, name);
		return value && value->IsUint64() ? value->GetUint64() : 0;
	}

	std::string Text(const rapidjson::Value& request, const char* name) {
		const auto value = Find(request, name);
		return value && value->IsString() ? std::string(value->GetString(), value->GetStringLength()) : std::string();
	}

	std::map<std::string, std::string> Texts(const rapidjson::Value& request, const char* name) {
		std::map<std::string, std::string> texts;
		for (const auto& entry : Struct(Struct(request, name), "_Content").GetObject()) {
			if (entry.value.IsString()) {
				texts[entry.name.GetString()] = entry.value.GetString();
			}
		}
		return texts;
	}

	const rapidjson::Value& Struct(const rapidjson::Value& request, const char* name) {
		static const rapidjson::Value nothing(rapidjson::kObjectType);
		const auto value = Find(request, name);
		return value && value->IsObject() ? *value : nothing;
	}

	std::vector<const rapidjson::Value*> List(const rapidjson::Value& request, const char* name) {
		std::vector<const rapidjson::Value*> entries;
		if (const auto content = Find(Struct(request, name), "_Content"); content && content->IsArray()) {
			for (const auto& entry : content->GetArray()) {
				entries.push_back(&entry);
			}
		}
		return entries;
	}
}
