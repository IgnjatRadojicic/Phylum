
#ifndef _LAUNCHERORDER_HEADER
#define _LAUNCHERORDER_HEADER

// Include
#include "sporenet/accountchange.h"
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

// NewItemsOrder
// Whether the player's game has the file that shows our new items (docs/variants.md).
struct NewItemsOrder {
	std::string account;
	bool areShown = false;
};

// ReleaseOrder
// The player goes to another computer: save them, and forget them, so that the next sign-in reads the file again.
struct ReleaseOrder {
	std::string account;
	std::string answer; // The name of the file that tells the launcher when it is done
};

// MuteOrder
// The player writes nothing in the chat for so long. 0 seconds: they may again.
struct MuteOrder {
	std::string account;
	uint32_t seconds = 0;
};

// SayOrder
// The host has something to say to everybody.
struct SayOrder {
	std::string text;
};

// ChangeOrder
// The host gives the player something, or takes it from them.
struct ChangeOrder {
	std::string account;
	std::string answer; // The name of the file that tells the launcher how it went
	SporeNet::AccountChange change;
	std::string text; // What the player is told
};

using LauncherOrder = std::variant<SporeNet::SignInTicket, PictureOrder, NewItemsOrder, ReleaseOrder, MuteOrder, SayOrder, ChangeOrder, StopOrder>;

// What a line from the launcher asks for (docs/signin.md). Nothing if it is not exactly in the agreed form.
std::optional<LauncherOrder> ParseLauncherOrder(std::string_view line);

#endif
