
#ifndef _HOSTCHANGES_HEADER
#define _HOSTCHANGES_HEADER

// Include
#include "launcherorder.h"

// HostChanges
// Carries out what the host gives to a player or takes from them (docs/hostchanges.md). Only on the network's thread.
class HostChanges {
	public:
		// Done only once it is saved. Nothing if it could not be saved: then the launcher has to ask again.
		static std::optional<SporeNet::ChangeAnswer> Apply(const ChangeOrder& order);
};

#endif
