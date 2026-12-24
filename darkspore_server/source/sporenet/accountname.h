
#ifndef _SPORENET_ACCOUNTNAME_HEADER
#define _SPORENET_ACCOUNTNAME_HEADER

// Include
#include <string_view>

// SporeNet
namespace SporeNet {
	// Whether an account may have this name (an e-mail address). It names the account's file, so it must not lead
	// out of the folder, or mean something else to Windows.
	bool IsAccountName(std::string_view name);
}

#endif
