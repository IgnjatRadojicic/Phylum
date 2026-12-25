
#ifndef _BLAZE_REQUESTFIELDS_HEADER
#define _BLAZE_REQUESTFIELDS_HEADER

// Include
#include <rapidjson/document.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Blaze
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
