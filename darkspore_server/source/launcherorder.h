
#ifndef _LAUNCHERORDER_HEADER
#define _LAUNCHERORDER_HEADER

// Include
#include "sporenet/signintickets.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

// StopOrder
struct StopOrder {};

// PictureOrder
struct PictureOrder {
	std::string account;
	uint32_t picture = 0; // avatar_id in the save
};

using LauncherOrder = std::variant<SporeNet::SignInTicket, PictureOrder, StopOrder>;

// What a line from the launcher asks for (docs/signin.md). Nothing if it is not exactly in the agreed form.
std::optional<LauncherOrder> ParseLauncherOrder(std::string_view line);

#endif
