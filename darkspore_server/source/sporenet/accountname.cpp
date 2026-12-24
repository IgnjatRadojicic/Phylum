
// Include
#include "accountname.h"

#include <algorithm>

// SporeNet
namespace SporeNet {
	bool IsAccountName(std::string_view name) {
		constexpr size_t longest = 200;
		constexpr std::string_view forbidden = "/\\:*?\"<>|";
		return !name.empty() && name.size() <= longest && name.front() != '.' && name.back() != '.' && name.back() != ' '
			&& std::ranges::none_of(name, [&](char c) {
				return static_cast<unsigned char>(c) < 0x20 || forbidden.contains(c);
			});
	}
}
