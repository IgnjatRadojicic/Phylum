
// Include
#include "usersessioncomponent.h"
#include "gamemanagercomponent.h"
#include "playgroupscomponent.h"

#include "blaze/client.h"
#include "blaze/onlineclients.h"
#include "blaze/parties.h"
#include "blaze/requestfields.h"
#include "game/botaccounts.h"
#include "game/gamerules.h"
#include "sporenet/instance.h"
#include "sporenet/typedname.h"
#include "sporenet/user.h"
#include "utils/functions.h"
#include "utils/log.h"

#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

enum PacketID : uint16_t {
	FetchExtendedData = 0x03,
	UpdateExtendedDataAttribute = 0x05,
	UpdateHardwareFlags = 0x08,
	LookupUser = 0x0C,
	LookupUsers = 0x0D,
	LookupUsersByPrefix = 0x0E,
	UpdateNetworkInfo = 0x14,
	LookupUserGeoIPData = 0x17,
	OverrideUserGeoIPData = 0x18,
	UpdateUserSessionClientData = 0x19,
	SetUserInfoAttribute = 0x1A,
	ResetUserGeoIPData = 0x1B,

	// Notifications
	UserSessionExtendedDataUpdate = 0x01,
	UserAdded = 0x02,
	UserRemoved = 0x03,
	UserSessionDisconnected = 0x04,
	UserUpdated = 0x05
};

// Blaze
namespace Blaze {
	namespace {
		// Without the address: all play goes over the server, and where a player lives is nobody's business.
		void WriteForOthers(TDF::Packet& packet, const SporeNet::User& user) {
			auto data = user.get_extended_data();
			data.ip = {};
			data.Write(packet);
		}
	}

	// UserSessionComponent
	uint16_t UserSessionComponent::GetId() const {
		return Id;
	}

	std::string_view UserSessionComponent::GetName() const {
		return "UserSessions";
	}

	std::string_view UserSessionComponent::GetReplyPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::FetchExtendedData: return "fetchExtendedData";
			case PacketID::UpdateExtendedDataAttribute: return "updateExtendedDataAttribute";
			case PacketID::UpdateHardwareFlags: return "updateHardwareFlags";
			case PacketID::LookupUser: return "lookupUser";
			case PacketID::LookupUsers: return "lookupUsers";
			case PacketID::LookupUsersByPrefix: return "lookupUsersByPrefix";
			case PacketID::UpdateNetworkInfo: return "updateNetworkInfo";
			case PacketID::LookupUserGeoIPData: return "lookupUserGeoIPData";
			case PacketID::OverrideUserGeoIPData: return "overrideUserGeoIPData";
			case PacketID::UpdateUserSessionClientData: return "updateUserSessionClientData";
			case PacketID::SetUserInfoAttribute: return "setUserInfoAttribute";
			case PacketID::ResetUserGeoIPData: return "resetUserGeoIPData";

			default: return "";
		}
	}

	std::string_view UserSessionComponent::GetNotificationPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::UserSessionExtendedDataUpdate: return "UserSessionExtendedDataUpdate";
			case PacketID::UserAdded: return "UserAdded";
			case PacketID::UserRemoved: return "UserRemoved";
			case PacketID::UserSessionDisconnected: return "UserSessionDisconnected";
			case PacketID::UserUpdated: return "UserUpdated";

			default: return "";
		}
	}

	bool UserSessionComponent::ParsePacket(Request& request) {
		switch (request.get_command()) {
			case PacketID::LookupUser:
				LookupUser(request);
				break;

			case PacketID::UpdateNetworkInfo:
				UpdateNetworkInfo(request);
				break;

			case PacketID::UpdateUserSessionClientData:
				UpdateUserSessionClientData(request);
				break;

			default:
				return false;
		}

		return true;
	}

	void UserSessionComponent::NotifyUserSessionExtendedDataUpdate(Request& request, int64_t userId, const UserSessionExtendedData& extendedData) {
		TDF::Packet packet;

		packet.push_struct("DATA");
		extendedData.Write(packet);
		packet.pop();

		packet.put_integer("USID", userId);

		request.notify(packet, Id, PacketID::UserSessionExtendedDataUpdate);
	}

	void UserSessionComponent::NotifyUserAdded(Request& request, const SporeNet::UserPtr& user) {
		if (!user) {
			return;
		}

		// Change to get user from userId
		const auto& extendedData = user->get_extended_data();

		UserIdentification userIdentification;
		userIdentification.localization = request.get_client().data().lang;
		userIdentification.id = user->get_id();
		userIdentification.name = user->get_name();

		TDF::Packet packet;
		packet.push_struct("DATA");
		extendedData.Write(packet);
		packet.pop();

		packet.push_struct("USER");
		userIdentification.Write(packet);
		packet.pop();

		request.notify(packet, Id, PacketID::UserAdded);
	}

	void UserSessionComponent::TellUserAdded(int64_t recipientId, const SporeNet::User& user) {
		UserIdentification identification {};
		identification.id = user.get_id();
		identification.name = user.get_name();

		const auto added = std::make_shared<TDF::Packet>();
		added->push_struct("DATA");
		WriteForOthers(*added, user);
		added->pop();
		added->push_struct("USER");
		identification.Write(*added);
		added->pop();
		OnlineClients::Instance().Notify(recipientId, added, Id, PacketID::UserAdded);

		const auto updated = std::make_shared<TDF::Packet>();
		updated->put_integer("FLGS", SessionState::Authenticated);
		updated->put_integer("ID", user.get_id());
		OnlineClients::Instance().Notify(recipientId, updated, Id, PacketID::UserUpdated);
		// Not taken from the first message by a client that knew the player already.
		TellPresence(recipientId, user);
	}

	void UserSessionComponent::TellUserLeft(int64_t recipientId, const SporeNet::User& user) {
		constexpr uint32_t known = 1; // And not online any more (see LookupUser)
		const auto updated = std::make_shared<TDF::Packet>();
		updated->put_integer("FLGS", known);
		updated->put_integer("ID", user.get_id());
		OnlineClients::Instance().Notify(recipientId, updated, Id, PacketID::UserUpdated);
	}

	void UserSessionComponent::TellPresence(int64_t recipientId, const SporeNet::User& user) {
		const auto packet = std::make_shared<TDF::Packet>();
		packet->push_struct("DATA");
		WriteForOthers(*packet, user);
		packet->pop();
		packet->put_integer("USID", user.get_id());
		OnlineClients::Instance().Notify(recipientId, packet, Id, PacketID::UserSessionExtendedDataUpdate);
	}

	void UserSessionComponent::NotifyUserUpdated(Request& request, const SporeNet::UserPtr& user, SessionState state) {
		if (!user) {
			return;
		}

		TDF::Packet packet;
		packet.put_integer("FLGS", state);
		packet.put_integer("ID", user->get_id());

		request.notify(packet, Id, PacketID::UserUpdated);
	}

	void UserSessionComponent::LookupUser(Request& request) {
		if (!request.get_user()) {
			return;
		}

		// By name when the player typed one, as to invite somebody.
		const auto name = RequestFields::Text(request.get_request(), "NAME");
		const auto id = static_cast<int64_t>(RequestFields::Integer(request.get_request(), "ID"));
		const auto& users = SporeNet::Get().GetUserManager();
		auto found = name.empty() ? users.GetUserById(id) : users.GetUserByName(name);
		if (!found && !name.empty() && !Game::BotAccounts::ReadName(name)) {
			std::vector<SporeNet::UserPtr> here;
			std::vector<std::string> names;
			for (const auto& other : users.GetUsers()) {
				if (OnlineClients::Instance().IsOnline(other->get_id())) {
					here.push_back(other);
					names.push_back(other->get_name());
				}
			}
			if (const auto meant = SporeNet::FindTypedName(name, names)) {
				found = here[*meant];
			}
		}
		if (const auto skill = Game::GameRules::Get().pvpBots ? Game::BotAccounts::ReadName(name) : std::nullopt; skill && (!found || found->IsBot())) {
			found = PlaygroupsComponent::TakeBot(*skill);
		}
		if (!found) {
			request.reply(ErrorCode::USER_ERR_USER_NOT_FOUND);
			return;
		}

		// The client takes a player for online by the second of these only.
		constexpr uint32_t known = 1, online = 2;
		UserData userData {};
		userData.user.id = found->get_id();
		userData.user.name = found->get_name();
		userData.extendedData = found->get_extended_data();
		userData.extendedData.ip = {};
		userData.statusFlags = found->IsBot() || OnlineClients::Instance().IsOnline(found->get_id()) ? known | online : known;

		TDF::Packet packet;
		userData.Write(packet);

		request.reply(packet);
	}

	void UserSessionComponent::UpdateNetworkInfo(Request& request) {
		// UDEV = router info?
		// USTA = upnp on or off

		const auto& user = request.get_user();
		if (!user) {
			return;
		}

		UserSessionExtendedData& extendedData = user->get_extended_data();
		extendedData.ip.Read(request["ADDR"]["VALU"].GetStruct());

		request.reply();

		// Notifications
		NotifyUserSessionExtendedDataUpdate(request, user->get_id(), extendedData);
	}

	void UserSessionComponent::UpdateUserSessionClientData(Request& request) {
		const auto& user = request.get_user();
		request.reply();
		if (!user) {
			return;
		}

		// The client says this again and again, whether or not anything has changed.
		PresenceInfo presence;
		presence.Read(RequestFields::Struct(request.get_request(), "CVAR"));
		if (presence == std::exchange(user->get_extended_data().presence, presence)) {
			return;
		}
		std::cout << utils::timestamp << "Presence of " << user->get_id() << ": " << static_cast<uint32_t>(presence.state) << std::endl;
		// A party can start only when its leader's client knows that all are in the navigation room.
		if (const auto party = Parties::Instance().GetOf(user->get_id())) {
			for (const auto& member : party->members) {
				if (member.userId != user->get_id() && party->Sees(member.userId, user->get_id())) {
					TellPresence(member.userId, *user);
				}
			}
		}
	}
}
