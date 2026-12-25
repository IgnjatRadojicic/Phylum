
// Include
#include "requestfields.h"

// Blaze
namespace Blaze {
	RequestField RequestField::operator[](const char* name) const {
		const auto& fields = GetStruct();
		const auto found = fields.FindMember(name);
		return found != fields.MemberEnd() ? RequestField(found->value) : RequestField();
	}

	RequestField RequestField::At(size_t index) const {
		return mValue && mValue->IsArray() && index < mValue->Size() ? RequestField((*mValue)[static_cast<rapidjson::SizeType>(index)]) : RequestField();
	}

	uint64_t RequestField::GetUint64() const {
		if (!mValue) {
			return 0;
		}
		return mValue->IsUint64() ? mValue->GetUint64() : mValue->IsInt64() ? static_cast<uint64_t>(mValue->GetInt64()) : 0;
	}

	std::string RequestField::GetString() const {
		return mValue && mValue->IsString() ? std::string(mValue->GetString(), mValue->GetStringLength()) : std::string();
	}

	std::vector<RequestField> RequestField::GetArray() const {
		std::vector<RequestField> entries;
		if (mValue && mValue->IsArray()) {
			for (const auto& entry : mValue->GetArray()) {
				entries.emplace_back(entry);
			}
		}
		return entries;
	}

	std::vector<RequestField::Member> RequestField::GetObject() const {
		std::vector<Member> members;
		for (const auto& entry : GetStruct().GetObject()) {
			members.push_back({ RequestField(entry.name).GetString(), entry.value });
		}
		return members;
	}

	const rapidjson::Value& RequestField::GetStruct() const {
		static const rapidjson::Value nothing(rapidjson::kObjectType);
		return mValue && mValue->IsObject() ? *mValue : nothing;
	}
}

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
