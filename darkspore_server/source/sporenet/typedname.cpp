
// Include
#include "typedname.h"

#include <algorithm>
#include <cctype>

// SporeNet
namespace SporeNet {
	namespace {
		bool AreSame(char a, char b) {
			return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
		}
	}

	std::optional<size_t> FindTypedName(std::string_view typed, std::span<const std::string> names) {
		if (typed.empty()) {
			return std::nullopt;
		}
		if (const auto exact = std::ranges::find_if(names, [&](const auto& name) { return std::ranges::equal(name, typed, AreSame); }); exact != names.end()) {
			return exact - names.begin();
		}
		const auto beginsWithIt = [&](const std::string& name) {
			return name.size() > typed.size() && name[typed.size()] == ' ' && std::ranges::equal(std::string_view(name).substr(0, typed.size()), typed, AreSame);
		};
		const auto first = std::ranges::find_if(names, beginsWithIt);
		if (first == names.end() || std::find_if(first + 1, names.end(), beginsWithIt) != names.end()) {
			return std::nullopt;
		}
		return first - names.begin();
	}
}
