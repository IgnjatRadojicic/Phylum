
// Include
#include "playgroupscomponent.h"

#include "usersessioncomponent.h"

#include "blaze/client.h"
#include "blaze/functions.h"
#include "blaze/onlineclients.h"
#include "blaze/requestfields.h"
#include "game/botaccounts.h"
#include "game/instance.h"
#include "sporenet/instance.h"
#include "sporenet/user.h"
#include "utils/functions.h"

#include <memory>
#include <set>
#include <string_view>

enum PacketID : uint16_t {
	CreatePlaygroup = 0x01,
	DestroyPlaygroup = 0x02,
	JoinPlaygroup = 0x03,
	LeavePlaygroup = 0x04,
	SetPlaygroupAttributes = 0x05,
	SetMemberAttributes = 0x06,
	KickPlaygroupMember = 0x07,
	SetPlaygroupJoinControls = 0x08,
	FinalizePlaygroupCreation = 0x09,
	LookupPlaygroupInfo = 0x0A,
	ResetPlaygroupSession = 0x0B,

	// Notifications
	NotifyDestroyPlaygroup = 0x32,
	NotifyJoinPlaygroup = 0x33,
	NotifyMemberJoinedPlaygroup = 0x34,
	NotifyMemberRemovedFromPlaygroup = 0x35,
	NotifyPlaygroupAttributesSet = 0x36,
	NotifyMemberAttributesSet = 0x4B,
	NotifyLeaderChange = 0x4F,
	NotifyMemberPermissionsChange = 0x50,
	NotifyJoinControlsChange = 0x55,
	NotifyXboxSessionInfo = 0x56,
	NotifyXboxSessionChange = 0x57
};

// Blaze
namespace Blaze {
	namespace {
		// May change what the party shows. The game gives it to the leader.
		constexpr uint32_t leaderPermission = 8;

		uint32_t Now() {
			return static_cast<uint32_t>(utils::get_unix_time());
		}

		// Only what the game itself sets. The rest would go to the other players unchecked.
		std::map<std::string, std::string> Keep(const std::map<std::string, std::string>& attributes, const std::set<std::string_view>& known) {
			std::map<std::string, std::string> kept;
			for (const auto& [name, value] : attributes) {
				if (known.contains(name) && value.size() <= 64) {
					kept.emplace(name, value);
				}
			}
			return kept;
		}

		void WriteAttributes(TDF::Packet& packet, const std::map<std::string, std::string>& attributes) {
			packet.push_map("ATTR", TDF::Type::String, TDF::Type::String);
			for (const auto& [name, value] : attributes) {
				packet.put_string(name, value);
			}
			packet.pop();
		}
	}

	// PlaygroupsComponent
	uint16_t PlaygroupsComponent::GetId() const {
		return Id;
	}

	std::string_view PlaygroupsComponent::GetName() const {
		return "Playgroups";
	}

	std::string_view PlaygroupsComponent::GetReplyPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::CreatePlaygroup: return "createPlaygroup";
			case PacketID::DestroyPlaygroup: return "destroyPlaygroup";
			case PacketID::JoinPlaygroup: return "joinPlaygroup";
			case PacketID::LeavePlaygroup: return "leavePlaygroup";
			case PacketID::SetPlaygroupAttributes: return "setPlaygroupAttributes";
			case PacketID::SetMemberAttributes: return "setMemberAttributes";
			case PacketID::KickPlaygroupMember: return "kickPlaygroupMember";
			case PacketID::SetPlaygroupJoinControls: return "setPlaygroupJoinControls";
			case PacketID::FinalizePlaygroupCreation: return "finalizePlaygroupCreation";
			case PacketID::LookupPlaygroupInfo: return "lookupPlaygroupInfo";
			case PacketID::ResetPlaygroupSession: return "resetPlaygroupSession";

			default: return "";
		}
	}

	std::string_view PlaygroupsComponent::GetNotificationPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::NotifyDestroyPlaygroup: return "NotifyDestroyPlaygroup";
			case PacketID::NotifyJoinPlaygroup: return "NotifyJoinPlaygroup";
			case PacketID::NotifyMemberJoinedPlaygroup: return "NotifyMemberJoinedPlaygroup";
			case PacketID::NotifyMemberRemovedFromPlaygroup: return "NotifyMemberRemovedFromPlaygroup";
			case PacketID::NotifyPlaygroupAttributesSet: return "NotifyPlaygroupAttributesSet";
			case PacketID::NotifyMemberAttributesSet: return "NotifyMemberAttributesSet";
			case PacketID::NotifyLeaderChange: return "NotifyLeaderChange";
			case PacketID::NotifyMemberPermissionsChange: return "NotifyMemberPermissionsChange";
			case PacketID::NotifyJoinControlsChange: return "NotifyJoinControlsChange";
			case PacketID::NotifyXboxSessionInfo: return "NotifyXboxSessionInfo";
			case PacketID::NotifyXboxSessionChange: return "NotifyXboxSessionChange";

			default: return "";
		}
	}

	static Game::InstancePtr GameOf(int64_t userId) {
		const auto user = SporeNet::Get().GetUserManager().GetUserById(userId);
		return user ? user->get_game() : nullptr;
	}

	bool PlaygroupsComponent::ParsePacket(Request& request) {
		if (!request.get_user()) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return true;
		}

		switch (request.get_command()) {
			case PacketID::CreatePlaygroup: CreatePlaygroup(request); break;
			case PacketID::DestroyPlaygroup: DestroyPlaygroup(request); break;
			case PacketID::JoinPlaygroup: JoinPlaygroup(request); break;
			case PacketID::LeavePlaygroup: LeavePlaygroup(request); break;
			case PacketID::SetPlaygroupAttributes: SetPlaygroupAttributes(request); break;
			case PacketID::SetMemberAttributes: SetMemberAttributes(request); break;
			case PacketID::KickPlaygroupMember: KickPlaygroupMember(request); break;
			case PacketID::SetPlaygroupJoinControls: SetPlaygroupJoinControls(request); break;
			case PacketID::LookupPlaygroupInfo: LookupPlaygroupInfo(request); break;

			// Nothing to do, but the client waits for an answer.
			case PacketID::FinalizePlaygroupCreation:
			case PacketID::ResetPlaygroupSession: request.reply(); break;

			default: return false;
		}

		return true;
	}

	void PlaygroupsComponent::CreatePlaygroup(Request& request) {
		const auto& user = request.get_user();
		auto& parties = Parties::Instance();
		if (parties.GetOf(user->get_id())) {
			// The host's client asks twice for the party of its match. With every yes it keeps one more party of the same
			// number, writes into the one and reads from the other: so it forgot that the party stays together (StayInParty).
			request.reply(ErrorCode::PLAYGROUPS_ERR_ALREADY_IN_GROUP);
			return;
		}
		const auto& wanted = RequestFields::Struct(request.get_request(), "PGRP");
		const auto key = RequestFields::Text(wanted, "UKEY");

		// Players who stay together after a mission all create a party with the number of their match as its key.
		const auto game = user->get_game();
		const bool isOfMatch = game && RequestFields::Integer(request.get_request(), "JOIN") == 1 && key == std::to_string(game->GetId());

		// The client of one who comes back is still at its login page, and crashes on the first other member it shows
		// (0x444340). So it hears of the others only when it is in the level (ComeBack). It must be the same party: the
		// client shows only what happens in one that it has asked for itself (0xc2eaf0).
		const auto keptGame = user->GetKeptGame();
		const bool isComingBack = keptGame != 0;

		const auto partyGame = isOfMatch ? game->GetId() : 0;
		auto party = parties.Create(user->get_id(), isComingBack ? keptGame : partyGame, user->get_name(), Now());
		if (!party && isComingBack) {
			party = parties.Create(user->get_id(), 0, user->get_name(), Now()); // Somebody else has taken the place
		}
		if (!party) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_GROUP_FULL);
			return;
		}
		if (party->members.size() == 1 && key.size() <= 64) {
			parties.SetAttributes(party->id, { { "PlaygroupKey", key } });
		}
		parties.SetArriving(user->get_id(), isComingBack);

		// Whose client asks first is chance. The one who led the party into the match goes on leading it.
		const bool isTakingTheLead = isOfMatch && !isComingBack && party->leaderId != user->get_id() && game->GetRoster().IsHost(user->get_id());
		if (isTakingTheLead) {
			parties.SetLeader(user->get_id());
		}
		ReplyJoined(request, *party);
		if (isOfMatch) {
			BringBotsOf(*game, party->id);
		}
		if (isTakingTheLead) {
			for (const auto& member : party->members) {
				if (member.userId != user->get_id()) {
					TellLeader(member.userId, *party);
				}
			}
		}
	}

	SporeNet::UserPtr PlaygroupsComponent::TakeBot(Game::BotBrain::Skill skill) {
		return Game::BotAccounts::Instance().Take(skill, [](const SporeNet::User& bot) {
			return !bot.IsInMatch() && !Parties::Instance().GetOf(bot.get_id());
		});
	}

	bool PlaygroupsComponent::SeatBot(const SporeNet::User& bot, uint32_t partyId) {
		return Parties::Instance().Bring(partyId, bot.get_id(), Now());
	}

	void PlaygroupsComponent::ShowBot(const SporeNet::User& bot, uint32_t partyId) {
		if (const auto party = Parties::Instance().Get(partyId); party && party->Find(bot.get_id())) {
			TellJoined(bot, *party);
		}
	}

	void PlaygroupsComponent::BringBotsOf(const Game::Instance& game, uint32_t partyId) {
		for (const auto userId : game.GetRoster().GetUsers()) {
			const auto own = Parties::Instance().GetOf(userId);
			const auto user = SporeNet::Get().GetUserManager().GetUserById(userId);
			if (user && user->IsBot() && !(own && own->id == partyId)) {
				Leave(userId, LeaveReason::Left);
				if (SeatBot(*user, partyId)) {
					ShowBot(*user, partyId);
				}
			}
		}
	}

	void PlaygroupsComponent::JoinPlaygroup(Request& request) {
		const auto userId = request.get_user()->get_id();
		const auto partyId = static_cast<uint32_t>(RequestFields::Integer(request.get_request(), "PGID"));

		auto& parties = Parties::Instance();
		switch (parties.CanJoin(partyId, userId, Now())) {
			case Parties::JoinResult::NotFound: request.reply(ErrorCode::PLAYGROUPS_ERR_GROUP_NOT_FOUND); return;
			case Parties::JoinResult::NotInvited: request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED); return;
			case Parties::JoinResult::Full: request.reply(ErrorCode::PLAYGROUPS_ERR_GROUP_FULL); return;

			case Parties::JoinResult::AlreadyThere: request.reply(ErrorCode::PLAYGROUPS_ERR_ALREADY_IN_GROUP); return;
			case Parties::JoinResult::Joined: break;
		}
		Leave(userId, LeaveReason::Left); // Their own, if the client has not done that itself
		parties.Join(partyId, userId, Now());
		ReplyJoined(request, *parties.Get(partyId));
	}

	void PlaygroupsComponent::ReplyJoined(Request& request, const Party& party) {
		TDF::Packet packet;
		packet.push_struct("INFO");
		WriteInfo(packet, party.SeenBy(request.get_user()->get_id()));
		packet.pop();
		request.reply(packet);
		TellJoined(*request.get_user(), party);
	}

	void PlaygroupsComponent::ComeBack(int64_t userId, uint32_t gameId) {
		OnlineClients::Instance().Run(userId, [userId, gameId] {
			const auto user = SporeNet::Get().GetUserManager().GetUserById(userId);
			const auto game = user ? user->get_game() : nullptr;
			auto& parties = Parties::Instance();
			const auto party = parties.GetOf(userId);
			if (!game || game->GetId() != gameId || !party || !party->Find(userId)->isArriving) {
				return;
			}
			parties.SetArriving(userId, false);
			TellOfEachOther(*user, *party);
			for (const auto& member : party->members) {
				if (member.userId != userId) {
					TellMemberJoined(userId, *party, member);
				}
			}
			if (party->leaderId != userId) {
				TellLeader(userId, *party);
			}
		});
	}

	void PlaygroupsComponent::StayAway(int64_t userId) {
		const auto party = Parties::Instance().GetOf(userId);
		if (party && party->Find(userId)->isArriving) {
			Leave(userId, LeaveReason::Left);
		}
	}

	void PlaygroupsComponent::TellJoined(const SporeNet::User& user, const Party& party) {
		const auto userId = user.get_id();
		const auto seen = party.SeenBy(userId);

		// The client makes a party of this each time. The others get only the new member: a whole list would show everybody
		// twice (Darkspin).
		Tell(userId, PacketID::NotifyJoinPlaygroup, [&](TDF::Packet& joined) {
			joined.push_struct("INFO");
			WriteInfo(joined, seen);
			joined.pop();
			joined.push_list("MLST", TDF::Type::Struct);
			for (const auto& member : seen.members) {
				joined.push_struct("");
				WriteMember(joined, seen, member);
				joined.pop();
			}
			joined.pop();
			joined.put_integer("USER", userId);
		});
		TellOfEachOther(user, party);
	}

	void PlaygroupsComponent::TellOfEachOther(const SporeNet::User& user, const Party& party) {
		const auto userId = user.get_id();
		for (const auto& member : party.members) {
			if (member.userId == userId || !party.Sees(member.userId, userId)) {
				continue;
			}
			UserSessionComponent::TellUserAdded(member.userId, user);
			if (const auto other = SporeNet::Get().GetUserManager().GetUserById(member.userId)) {
				UserSessionComponent::TellUserAdded(userId, *other);
			}
			TellMemberJoined(member.userId, party, *party.Find(userId));
		}
	}

	void PlaygroupsComponent::TellMemberJoined(int64_t userId, const Party& party, const PartyMember& member) {
		Tell(userId, PacketID::NotifyMemberJoinedPlaygroup, [&](TDF::Packet& joined) {
			joined.push_struct("MEMB");
			WriteMember(joined, party, member);
			joined.pop();
			joined.put_integer("PGID", party.id);
		});
	}

	void PlaygroupsComponent::TellLeader(int64_t userId, const Party& party) {
		Tell(userId, PacketID::NotifyLeaderChange, [&](TDF::Packet& packet) {
			packet.put_integer("HSID", party.Find(party.leaderId)->place);
			packet.put_integer("LID", party.leaderId);
			packet.put_integer("PGID", party.id);
		});
		Tell(userId, PacketID::NotifyMemberPermissionsChange, [&](TDF::Packet& packet) {
			packet.put_integer("LID", party.leaderId);
			packet.put_integer("PERM", leaderPermission);
			packet.put_integer("PGID", party.id);
		});
	}

	void PlaygroupsComponent::LeavePlaygroup(Request& request) {
		if (!GetOwnParty(request)) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_IN_GROUP);
			return;
		}
		request.reply();
		Leave(request.get_user()->get_id(), LeaveReason::Left);
	}

	void PlaygroupsComponent::KickPlaygroupMember(Request& request) {
		const auto party = GetOwnParty(request);
		const auto memberId = static_cast<int64_t>(RequestFields::Integer(request.get_request(), "EID"));
		if (!party || party->leaderId != request.get_user()->get_id() || !party->Find(memberId)) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return;
		}
		request.reply();
		Leave(memberId, LeaveReason::Kicked);
	}

	void PlaygroupsComponent::Leave(int64_t userId, LeaveReason reason) {
		auto& parties = Parties::Instance();
		const auto party = parties.GetOf(userId);
		if (!party) {
			return;
		}
		const auto partyId = party->id;
		const auto previousLeader = party->leaderId;
		// When a match begins, each client leaves the ship's party for that of the match. Those who fly along would read
		// "has left the party", or hear of a new leader, about somebody who is still with them.
		const auto game = GameOf(userId);
		const bool isMovingOn = reason == LeaveReason::Left && game && party->gameId != game->GetId();
		const auto hears = [&](int64_t memberId) { return !isMovingOn || GameOf(memberId) != game; };

		for (const auto& member : party->members) {
			if (!party->Sees(member.userId, userId)) {
				continue;
			}
			if (hears(member.userId)) {
				TellRemoved(member.userId, partyId, userId, reason);
			} else if (member.userId != userId) {
				parties.KeepUntold(member.userId, userId);
			}
		}
		parties.Leave(userId);

		const auto left = parties.Get(partyId);
		if (!left || left->leaderId == previousLeader) {
			return;
		}
		for (const auto& member : left->members) {
			if (left->Sees(member.userId, left->leaderId) && hears(member.userId)) {
				TellLeader(member.userId, *left);
			}
		}
	}

	void PlaygroupsComponent::StayBehind(int64_t userId) {
		auto& parties = Parties::Instance();
		const auto leavers = parties.TakeUntold(userId);
		if (leavers.empty()) {
			return;
		}
		const auto party = parties.GetOf(userId);
		for (const auto leaver : leavers) {
			TellRemoved(userId, party->id, leaver, LeaveReason::Left);
		}
		TellLeader(userId, *party);
	}

	void PlaygroupsComponent::TellRemoved(int64_t userId, uint32_t partyId, int64_t memberId, LeaveReason reason) {
		Tell(userId, PacketID::NotifyMemberRemovedFromPlaygroup, [&](TDF::Packet& packet) {
			packet.put_integer("MLST", memberId);
			packet.put_integer("PGID", partyId);
			packet.put_integer("REAS", static_cast<uint64_t>(reason));
		});
	}

	void PlaygroupsComponent::DestroyPlaygroup(Request& request) {
		const auto party = GetOwnParty(request);
		if (!party || party->leaderId != request.get_user()->get_id()) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return;
		}
		request.reply();
		const auto reason = RequestFields::Integer(request.get_request(), "REAS");
		TellAll(*party, PacketID::NotifyDestroyPlaygroup, [&](TDF::Packet& packet) {
			packet.put_integer("PGID", party->id);
			packet.put_integer("REAS", reason);
		});
		const auto members = party->members;
		for (const auto& member : members) {
			Parties::Instance().Leave(member.userId);
		}
	}

	void PlaygroupsComponent::SetPlaygroupAttributes(Request& request) {
		const auto party = GetOwnParty(request);
		if (!party || party->leaderId != request.get_user()->get_id()) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return;
		}
		request.reply();
		const auto attributes = Keep(RequestFields::Texts(request.get_request(), "ATTR"), { "MatchmakingStatus", "ArenaSkill" });
		if (attributes.empty()) {
			return;
		}
		Parties::Instance().SetAttributes(party->id, attributes);
		TellAll(*party, PacketID::NotifyPlaygroupAttributesSet, [&](TDF::Packet& packet) {
			WriteAttributes(packet, attributes);
			packet.put_integer("PGID", party->id);
		});
	}

	void PlaygroupsComponent::SetMemberAttributes(Request& request) {
		const auto party = GetOwnParty(request);
		const auto userId = request.get_user()->get_id();
		if (!party || static_cast<int64_t>(RequestFields::Integer(request.get_request(), "EID")) != userId) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return;
		}
		request.reply();
		const auto attributes = Keep(RequestFields::Texts(request.get_request(), "ATTR"), { "StayInParty" });
		if (attributes.empty()) {
			return;
		}
		Parties::Instance().SetMemberAttributes(userId, attributes);
		TellAbout(userId, *party, PacketID::NotifyMemberAttributesSet, [&](TDF::Packet& packet) {
			WriteAttributes(packet, attributes);
			packet.put_integer("EID", userId);
			packet.put_integer("PGID", party->id);
		});
	}

	void PlaygroupsComponent::SetPlaygroupJoinControls(Request& request) {
		const auto party = GetOwnParty(request);
		if (!party || party->leaderId != request.get_user()->get_id()) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_NOT_AUTHORIZED);
			return;
		}
		request.reply();
		const auto state = static_cast<PlaygroupJoinState>(RequestFields::Integer(request.get_request(), "OPEN"));
		Parties::Instance().SetOpen(party->id, state == PlaygroupJoinState::Open);
		TellAll(*party, PacketID::NotifyJoinControlsChange, [&](TDF::Packet& packet) {
			packet.put_integer("OPEN", state);
			packet.put_integer("PGID", party->id);
		});
	}

	void PlaygroupsComponent::LookupPlaygroupInfo(Request& request) {
		const auto party = GetOwnParty(request);
		if (!party) {
			request.reply(ErrorCode::PLAYGROUPS_ERR_GROUP_NOT_FOUND);
			return;
		}
		TDF::Packet packet;
		packet.push_struct("INFO");
		WriteInfo(packet, party->SeenBy(request.get_user()->get_id()));
		packet.pop();
		request.reply(packet);
	}

	const Party* PlaygroupsComponent::GetOwnParty(const Request& request) {
		const auto party = Parties::Instance().GetOf(request.get_user()->get_id());
		return party && party->id == RequestFields::Integer(request.get_request(), "PGID") ? party : nullptr;
	}

	void PlaygroupsComponent::WriteInfo(TDF::Packet& packet, const Party& party) {
		PlaygroupInfo info {};
		info.attributes = party.attributes;
		info.name = party.name;
		if (const auto key = party.attributes.find("PlaygroupKey"); key != party.attributes.end()) {
			info.ukey = key->second;
		}
		info.ownerId = party.leaderId;
		info.playgroupId = party.id;
		info.memberLimit = Parties::mostMembers;
		info.hostSlotId = party.Find(party.leaderId)->place;
		info.state = party.isOpen ? PlaygroupJoinState::Open : PlaygroupJoinState::Closed;
		// The games talk to the server only, never to each other.
		info.ntop = GameNetworkTopology::ClientServerDedicated;
		info.pres = PresenceMode::Standard;
		info.uprs = true;
		info.Write(packet);
	}

	void PlaygroupsComponent::WriteMember(TDF::Packet& packet, const Party& party, const PartyMember& member) {
		PlaygroupMemberInfo info {};
		info.attributes = member.attributes;
		info.jtim = member.joinedAt;
		info.permissions = member.userId == party.leaderId ? leaderPermission : 0;
		info.slot = member.place;
		info.user.id = member.userId;
		if (const auto user = SporeNet::Get().GetUserManager().GetUserById(member.userId)) {
			info.user.name = user->get_name();
		}
		info.Write(packet);
	}

	void PlaygroupsComponent::Tell(int64_t userId, uint16_t command, const std::function<void(TDF::Packet&)>& write) {
		const auto packet = std::make_shared<TDF::Packet>();
		write(*packet);
		OnlineClients::Instance().Notify(userId, packet, Id, command);
	}

	void PlaygroupsComponent::TellAbout(int64_t memberId, const Party& party, uint16_t command, const std::function<void(TDF::Packet&)>& write) {
		for (const auto& member : party.members) {
			if (party.Sees(member.userId, memberId)) {
				Tell(member.userId, command, write);
			}
		}
	}

	void PlaygroupsComponent::TellAll(const Party& party, uint16_t command, const std::function<void(TDF::Packet&)>& write) {
		for (const auto& member : party.members) {
			Tell(member.userId, command, write);
		}
	}
}
