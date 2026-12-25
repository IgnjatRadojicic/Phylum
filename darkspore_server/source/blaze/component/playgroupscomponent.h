
#ifndef _BLAZE_COMPONENT_PLAYGROUPS_HEADER
#define _BLAZE_COMPONENT_PLAYGROUPS_HEADER

// Include
#include "blaze/component.h"
#include "blaze/parties.h"
#include "blaze/tdf.h"

#include <functional>

// Blaze
namespace Blaze {
	// PlaygroupsComponent
	// The party on the ship: what the client asks about it, and what its members are told (docs/party.md).
	class PlaygroupsComponent : public Component {
		public:
			enum : uint16_t { Id = 0x06 };

			// Why somebody is no longer in it.
			enum class LeaveReason : uint8_t { Left, Disconnected, Kicked };

			uint16_t GetId() const override;

			std::string_view GetName() const override;
			std::string_view GetReplyPacketName(uint16_t command) const override;
			std::string_view GetNotificationPacketName(uint16_t command) const override;

			bool ParsePacket(Request& request) override;

			// Tells everybody, the one who leaves too. Does nothing for a player without a party.
			static void Leave(int64_t userId, LeaveReason reason);

		private:
			static void CreatePlaygroup(Request& request);
			static void DestroyPlaygroup(Request& request);
			static void JoinPlaygroup(Request& request);
			static void LeavePlaygroup(Request& request);
			static void SetPlaygroupAttributes(Request& request);
			static void SetMemberAttributes(Request& request);
			static void KickPlaygroupMember(Request& request);
			static void SetPlaygroupJoinControls(Request& request);
			static void LookupPlaygroupInfo(Request& request);

			// The party that the request names, if it comes from one of its members.
			static const Party* GetOwnParty(const Request& request);
			// The answer to a player who is now in it, and what they and the others are told.
			static void ReplyJoined(Request& request, const Party& party, bool isNew);

			static void WriteInfo(TDF::Packet& packet, const Party& party);
			static void WriteMember(TDF::Packet& packet, const Party& party, const PartyMember& member);

			static void Tell(int64_t userId, uint16_t command, const std::function<void(TDF::Packet&)>& write);
			static void TellAll(const Party& party, uint16_t command, const std::function<void(TDF::Packet&)>& write);
	};
}

#endif
