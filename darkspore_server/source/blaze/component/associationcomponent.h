
#ifndef _BLAZE_COMPONENT_ASSOCIATION_HEADER
#define _BLAZE_COMPONENT_ASSOCIATION_HEADER

// Include
#include "blaze/component.h"
#include "blaze/functions.h"
#include "sporenet/contacts.h"
#include "sporenet/user.h"

#include <optional>
#include <vector>

// Blaze
namespace Blaze {
	// AssociationComponent
	class AssociationComponent : public Component {
		public:
			enum : uint16_t { Id = 0x19 };

			uint16_t GetId() const override;

			std::string_view GetName() const override;
			std::string_view GetReplyPacketName(uint16_t command) const override;
			std::string_view GetNotificationPacketName(uint16_t command) const override;

			bool ParsePacket(Request& request) override;

		public:
			// Responses
			static void UpdateListMembersResponse(TDF::Packet& packet, const std::vector<ListMemberInfo>& memberInfoList, const std::vector<ListMemberId>& removeList);
			static void WriteLists(TDF::Packet& packet, const std::vector<ListMembers>& listMembersData);

			// Notifications
			static void NotifyUpdateListMembership(Request& request, const std::vector<ListMemberInfoUpdate>& listMemberInfoUpdate, const ListIdentification& listId);

			// Tells everybody who has this player as a friend.
			static void TellSignedOut(const SporeNet::User& user);

		private:
			// The players who are online and have this one as a friend.
			static std::vector<int64_t> GetThoseWhoKnow(const SporeNet::User& user);
			static std::optional<SporeNet::Contacts::List> GetList(const Request& request);
			static SporeNet::UserPtr FindMember(const rapidjson::Value& member);

			static void AddUsersToList(Request& request);
			static void RemoveUsersFromList(Request& request);
			static void GetLists(Request& request);
	};
}

#endif
