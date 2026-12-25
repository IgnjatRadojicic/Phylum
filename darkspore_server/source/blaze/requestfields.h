
#ifndef _BLAZE_REQUESTFIELDS_HEADER
#define _BLAZE_REQUESTFIELDS_HEADER

// Include
#include <rapidjson/document.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Blaze
namespace Blaze {
	// RequestField
	// A value in what a client sent. It is read as the value it should be, and gives zero, empty or nothing when it is
	// missing or something else: rapidjson itself does not check, and one odd message would end the server.
	class RequestField {
		public:
			struct Member;

			RequestField() = default;
			RequestField(const rapidjson::Value& value) : mValue(&value) {}

			RequestField operator[](const char* name) const;
			RequestField At(size_t index) const; // Of a list

			uint32_t GetUint() const { return static_cast<uint32_t>(GetUint64()); }
			uint64_t GetUint64() const;
			int64_t GetInt64() const { return static_cast<int64_t>(GetUint64()); }
			std::string GetString() const;
			std::vector<RequestField> GetArray() const;
			std::vector<Member> GetObject() const;

			// An empty struct for what is none.
			const rapidjson::Value& GetStruct() const;

		private:
			const rapidjson::Value* mValue = nullptr; // Lives as long as the request
	};

	struct RequestField::Member {
		std::string name;
		RequestField value;
	};
}

namespace Blaze::RequestFields {
	// What a client sent under a name. Zero or empty when it is missing or something else: a client can send anything.
	uint64_t Integer(const rapidjson::Value& request, const char* name);
	std::string Text(const rapidjson::Value& request, const char* name);
	std::map<std::string, std::string> Texts(const rapidjson::Value& request, const char* name);
	// The struct's own fields. An empty one when it is missing.
	const rapidjson::Value& Struct(const rapidjson::Value& request, const char* name);
	// The entries of a list. They live as long as the request.
	std::vector<const rapidjson::Value*> List(const rapidjson::Value& request, const char* name);
}

#endif
