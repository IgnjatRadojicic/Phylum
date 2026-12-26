
#ifndef _SPORENET_TYPED_NAME_HEADER
#define _SPORENET_TYPED_NAME_HEADER

// Include
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

// SporeNet
namespace SporeNet {
	// Whom a player means who typed a name. The client takes only the first word of what follows /invite, and most names have
	// two. So where nobody has just that name, it is the one whose name begins with it and a space, if there is no second one.
	std::optional<size_t> FindTypedName(std::string_view typed, std::span<const std::string> names);
}

#endif
