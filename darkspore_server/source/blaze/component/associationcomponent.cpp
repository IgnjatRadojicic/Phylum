
// Include
#include "associationcomponent.h"
#include "playgroupscomponent.h"
#include "usersessioncomponent.h"

#include "blaze/client.h"
#include "blaze/functions.h"
#include "blaze/onlineclients.h"
#include "blaze/requestfields.h"
#include "sporenet/instance.h"
#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <iostream>

/*
	Packet IDs
		0x01 = AddUsersToList
		0x02 = RemoveUsersFromList
		0x03 = ClearLists
		0x04 = SetUsersToList
		0x05 = GetListForUser
		0x06 = GetLists
		0x07 = SubscribeToLists
		0x08 = UnsubscribeFromLists

	Notification Packet IDs
		0x01 = UpdateListMembership

	Blaze fields
		LMAP
			list of ListMember

		ALST
			list of ListInfo

		ListMemberInfoUpdate
			LMID = 0x18
			LUPT = 0x1C (ListUpdateType)

		ListMemberInfo
			LMID = 0x18
			TIME = 0x34

		ListMemberId
			BLID = 0x34
			PNAM = 0x24
			XREF = 0x30
			XTYP = 0x1C

		ListMember
			INFO = 0x18
			MEML = 0x58
			OFRC = 0x38
			TOCT = 0x38

		ListInfo
			BOID = 0x08
			FLGS = 0x28
			LID = 0x18
			LMS = 0x38
			PRID = 0x38

		LID
			LNM = 0x24
			TYPE = 0x38

		BIDL
			list of structs with {
				ListMemberInfoUpdate ()
			}

		PresenceInfo
			GRP = 0x40
			LVL = 0x38
			STAT = 0x1C
			XTRA = 0x40

		UpdateListWithMembersRequest
			BIDL = 0x58
			LID = 0x18

	Request Packets
		GetLists
			ALST = 0x58
			MXRC = 0x38
			OFRC = 0x38
*/

enum PacketID : uint16_t {
	AddUsersToList = 0x01,
	RemoveUsersFromList = 0x02,
	ClearLists = 0x03,
	SetUsersToList = 0x04,
	GetListForUser = 0x05,
	GetLists = 0x06,
	SubscribeToLists = 0x07,
	UnsubscribeFromLists = 0x08,

	// Notifications
	NotifyUpdateListMembership = 0x01,
};

// Blaze
namespace Blaze {
	// AssociationComponent
	uint16_t AssociationComponent::GetId() const {
		return Id;
	}

	std::string_view AssociationComponent::GetName() const {
		return "AssociationLists";
	}

	std::string_view AssociationComponent::GetReplyPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::AddUsersToList: return "addUsersToList";
			case PacketID::RemoveUsersFromList: return "removeUsersFromList";
			case PacketID::ClearLists: return "clearLists";
			case PacketID::SetUsersToList: return "setUsersToList";
			case PacketID::GetListForUser: return "getListForUser";
			case PacketID::GetLists: return "getLists";
			case PacketID::SubscribeToLists: return "subscribeToLists";
			case PacketID::UnsubscribeFromLists: return "unsubscribeFromLists";

			default: return "";
		}
	}

	std::string_view AssociationComponent::GetNotificationPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::NotifyUpdateListMembership: return "NotifyUpdateListMembership";

			default: return "";
		}
	}

	bool AssociationComponent::ParsePacket(Request& request) {
		switch (request.get_command()) {
			case PacketID::AddUsersToList:
				AddUsersToList(request);
				break;

			case PacketID::RemoveUsersFromList:
				RemoveUsersFromList(request);
				break;

			case PacketID::GetLists:
				GetLists(request);
				break;

			default:
				return false;
		}

		return true;
	}

	void AssociationComponent::UpdateListMembersResponse(TDF::Packet& packet, const std::vector<ListMemberInfo>& memberInfoList, const std::vector<ListMemberId>& removeList) {
		if (!memberInfoList.empty()) {
			packet.push_list("LMID", TDF::Type::Struct);
			for (const auto& memberInfo : memberInfoList) {
				packet.push_struct("");
				memberInfo.Write(packet);
				packet.pop();
			}
			packet.pop();
		}

		if (!removeList.empty()) {
			packet.push_list("REM", TDF::Type::Struct);
			for (const auto& memberId : removeList) {
				packet.push_struct("");
				memberId.Write(packet);
				packet.pop();
			}
			packet.pop();
		}
	}

	void AssociationComponent::WriteLists(TDF::Packet& packet, const std::vector<ListMembers>& listMembersData) {
		/*
		4 = ignore list
		5 = friend list
		*/
		packet.push_list("LMAP", TDF::Type::Struct);
		for (const auto& listMembers : listMembersData) {
			packet.push_struct("");
			listMembers.Write(packet);
			packet.pop();
		}
		packet.pop();
	}

	void AssociationComponent::NotifyUpdateListMembership(Request& request, const std::vector<ListMemberInfoUpdate>& listMemberInfoUpdate, const ListIdentification& listId) {
		if (listMemberInfoUpdate.empty()) {
			return;
		}

		const auto& user = request.get_user();
		if (!user) {
			return;
		}

		TDF::Packet packet;
		packet.push_list("BIDL", TDF::Type::Struct);
		for (const auto& memberInfoUpdate : listMemberInfoUpdate) {
			packet.push_struct("");
			memberInfoUpdate.Write(packet);
			packet.pop();
		}
		packet.pop();

		packet.push_struct("LID");
		listId.Write(packet);
		packet.pop();

		request.notify(packet, Id, PacketID::NotifyUpdateListMembership);
	}

	SporeNet::UserPtr AssociationComponent::FindMember(const rapidjson::Value& member) {
		// The client sends the name when the player has typed one.
		const auto id = static_cast<int64_t>(RequestFields::Integer(member, "BLID"));
		const auto& users = SporeNet::Get().GetUserManager();
		return id != 0 ? users.GetUserById(id) : users.GetUserByName(RequestFields::Text(member, "PNAM"));
	}

	void AssociationComponent::AddUsersToList(Request& request) {
		const auto& user = request.get_user();
		const auto list = GetList(request);
		const auto members = RequestFields::List(request.get_request(), "BIDL");
		if (!user || !list || members.empty()) {
			request.reply(ErrorCode::ASSOCIATIONLIST_ERR_INVALID_LIST_NAME);
			return;
		}
		// The game adds one at a time. An error is all that it tells the player.
		const auto other = FindMember(*members.front());
		if (!other) {
			request.reply(ErrorCode::ASSOCIATIONLIST_ERR_USER_NOT_FOUND);
			return;
		}
		if (other == user) {
			request.reply(ErrorCode::ASSOCIATIONLIST_ERR_CANNOT_INCLUDE_SELF);
			return;
		}
		const auto now = static_cast<uint32_t>(utils::get_unix_time());
		{
			const auto lock = user->Lock();
			if (!user->GetContacts().Add(*list, { other->get_id(), other->get_name(), now })) {
				request.reply(ErrorCode::ASSOCIATIONLIST_ERR_MEMBER_ALREADY_IN_THE_LIST);
				return;
			}
			user->Save();
		}

		ListMemberInfo info;
		info.id.id = other->get_id();
		info.id.name = other->get_name();
		info.time = now;

		TDF::Packet packet;
		UpdateListMembersResponse(packet, { info }, {});
		request.reply(packet);

		if (*list == SporeNet::Contacts::List::Friends && OnlineClients::Instance().IsOnline(other->get_id())) {
			UserSessionComponent::TellUserAdded(user->get_id(), *other);
		}
		ListIdentification listId;
		listId.Read(RequestFields::Struct(request.get_request(), "LID"));
		NotifyUpdateListMembership(request, { { info, ListUpdateType::Add } }, listId);
	}

	void AssociationComponent::RemoveUsersFromList(Request& request) {
		const auto& user = request.get_user();
		const auto list = GetList(request);
		const auto members = RequestFields::List(request.get_request(), "BIDL");
		if (!user || !list || members.empty()) {
			request.reply(ErrorCode::ASSOCIATIONLIST_ERR_INVALID_LIST_NAME);
			return;
		}

		// By the list and not by who is there: a friend need not be signed in.
		ListMemberInfo info;
		{
			const auto lock = user->Lock();
			const auto id = static_cast<int64_t>(RequestFields::Integer(*members.front(), "BLID"));
			const auto name = RequestFields::Text(*members.front(), "PNAM");
			const auto& contacts = user->GetContacts().Get(*list);
			const auto found = std::ranges::find_if(contacts, [&](const SporeNet::Contact& contact) {
				return id != 0 ? contact.id == id : utils::string_iequals(contact.name, name);
			});
			if (found == contacts.end()) {
				request.reply(ErrorCode::ASSOCIATIONLIST_ERR_MEMBER_NOT_FOUND_IN_THE_LIST);
				return;
			}
			info.id.id = found->id;
			info.id.name = found->name;
			info.time = found->since;
			user->GetContacts().Remove(*list, info.id.id);
			user->Save();
		}

		TDF::Packet packet;
		UpdateListMembersResponse(packet, {}, { info.id });
		request.reply(packet);

		ListIdentification listId;
		listId.Read(RequestFields::Struct(request.get_request(), "LID"));
		NotifyUpdateListMembership(request, { { info, ListUpdateType::Remove } }, listId);
	}

	std::optional<SporeNet::Contacts::List> AssociationComponent::GetList(const Request& request) {
		using List = SporeNet::Contacts::List;
		const auto type = RequestFields::Integer(RequestFields::Struct(request.get_request(), "LID"), "TYPE");
		for (const auto list : { List::Friends, List::Ignored }) {
			if (type == static_cast<uint32_t>(list)) {
				return list;
			}
		}
		return std::nullopt;
	}

	void AssociationComponent::GetLists(Request& request) {
		const auto& user = request.get_user();
		if (!user) {
			return;
		}

		std::vector<ListMembers> lists;
		std::vector<SporeNet::Contact> friends;
		{
			const auto lock = user->Lock();
			for (const auto* wanted : RequestFields::List(request.get_request(), "ALST")) {
				auto& list = lists.emplace_back();
				list.info.Read(*wanted);
				list.ofrc = static_cast<uint32_t>(RequestFields::Integer(request.get_request(), "OFRC"));
				list.toct = 0; // unknown so far, some sort of id?
				for (const auto& contact : user->GetContacts().Get(static_cast<SporeNet::Contacts::List>(list.info.identification.type))) {
					auto& member = list.memberList.emplace_back();
					member.id.id = contact.id;
					member.id.name = contact.name;
					member.time = contact.since;
				}
			}
			friends = user->GetContacts().Get(SporeNet::Contacts::List::Friends);
		}

		TDF::Packet packet;
		WriteLists(packet, lists);
		request.reply(packet);

		for (const auto& contact : friends) {
			const auto other = SporeNet::Get().GetUserManager().GetUserById(contact.id);
			if (other && OnlineClients::Instance().IsOnline(contact.id)) {
				UserSessionComponent::TellUserAdded(user->get_id(), *other);
			}
		}
		// The client asks once, when it has signed in.
		for (const auto friendId : GetThoseWhoKnow(*user)) {
			UserSessionComponent::TellUserAdded(friendId, *user);
		}
	}

	void AssociationComponent::TellSignedOut(const SporeNet::User& user) {
		for (const auto friendId : GetThoseWhoKnow(user)) {
			UserSessionComponent::TellUserLeft(friendId, user);
		}
	}

	std::vector<int64_t> AssociationComponent::GetThoseWhoKnow(const SporeNet::User& user) {
		auto users = OnlineClients::Instance().GetUsers();
		std::erase_if(users, [&](int64_t userId) {
			const auto other = SporeNet::Get().GetUserManager().GetUserById(userId);
			if (!other || userId == user.get_id()) {
				return true;
			}
			const auto lock = other->Lock();
			return !other->GetContacts().Has(SporeNet::Contacts::List::Friends, user.get_id());
		});
		return users;
	}
}
