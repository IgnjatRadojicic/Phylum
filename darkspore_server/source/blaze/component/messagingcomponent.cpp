
// Include
#include "messagingcomponent.h"
#include "gamemanagercomponent.h"
#include "playgroupscomponent.h"
#include "roomscomponent.h"
#include "usersessioncomponent.h"

#include "sporenet/instance.h"
#include "sporenet/room.h"
#include "sporenet/user.h"

#include "game/botaccounts.h"
#include "game/devcommandline.h"
#include "game/config.h"
#include "game/devcommands.h"
#include "game/gamemanager.h"
#include "game/lua.h"

#include "raknet/server.h"

#include "blaze/client.h"
#include "blaze/functions.h"
#include "blaze/onlineclients.h"
#include "utils/functions.h"

#include <iostream>

/*
	Message types
		0-2 = user message types
		2 = playgroup, lobby & game message types

		static var kMessageType_Tell = 0;
		static var kMessageType_Party = 7;
		static var kMessageType_Game = 8;
		static var kMessageType_Lobby = 9;
		static var kMessageType_System = 14;
		static var kMessageType_Warning = 15;
		static var kMessageType_SporeNetBroadcast = 16;
*/

#ifdef SendMessage
#	undef SendMessage
#endif

enum PacketID : uint16_t {
	SendMessage = 0x01,
	FetchMessages = 0x02,
	PurgeMessages = 0x03,
	TouchMessages = 0x04,
	GetMessages = 0x05,

	// Notifications
	NotifyMessage = 0x01
};

// Blaze
namespace Blaze {
	namespace {
		constexpr uint32_t textAttribute = 0xFF02;
		constexpr uint32_t partyAttribute = 0xB0001; // Which party an invite is for
		constexpr size_t longestText = 512;

		constexpr uint32_t inviteStatus = 0;
		constexpr uint32_t partyInvite = 1;
		constexpr uint32_t chat = 2;

		// The game looks up "HardBot" before each whisper as it does before an invite, and then gets one that is free. The one in the party is meant.
		SporeNet::UserPtr FindBotIn(const Party& party, const SporeNet::UserPtr& asked) {
			if (party.Find(asked->get_id())) {
				return asked;
			}
			const auto& bots = Game::BotAccounts::Instance();
			const auto skill = bots.GetSkill(asked->get_id());
			const auto meant = std::ranges::find_if(party.members, [&](const auto& member) { return skill && bots.GetSkill(member.userId) == skill; });
			return meant != party.members.end() ? SporeNet::Get().GetUserManager().GetUserById(meant->userId) : nullptr;
		}
	}

	// MessagingComponent
	uint16_t MessagingComponent::GetId() const {
		return Id;
	}

	std::string_view MessagingComponent::GetName() const {
		return "Messaging";
	}

	std::string_view MessagingComponent::GetReplyPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::SendMessage: return "sendMessage";
			case PacketID::FetchMessages: return "fetchMessages";
			case PacketID::PurgeMessages: return "purgeMessages";
			case PacketID::TouchMessages: return "touchMessages";
			case PacketID::GetMessages: return "getMessages";

			default: return "";
		}
	}

	std::string_view MessagingComponent::GetNotificationPacketName(uint16_t command) const {
		switch (static_cast<PacketID>(command)) {
			case PacketID::NotifyMessage: return "NotifyMessage";

			default: return "";
		}
	}

	bool MessagingComponent::ParsePacket(Request& request) {
		switch (request.get_command()) {
			case PacketID::SendMessage:
				OnSendMessage(request);
				break;

			case PacketID::FetchMessages:
				OnFetchMessages(request);
				break;

			case PacketID::PurgeMessages:
				OnPurgeMessages(request);
				break;

			case PacketID::TouchMessages:
				OnTouchMessages(request);
				break;

			case PacketID::GetMessages:
				OnGetMessages(request);
				break;

			default:
				return false;
		}

		return true;
	}

	void MessagingComponent::OnSendMessage(Request& request) {
		if (!request.get_user()) {
			request.reply(ErrorCode::MESSAGING_ERR_UNKNOWN);
			return;
		}

		ClientMessage received;
		received.Read(request.get_request());

		// Only what the game itself sends: the rest would reach the other players unchecked.
		ClientMessage message = received;
		std::erase_if(message.attributes, [](const auto& entry) {
			return (entry.first != textAttribute && entry.first != partyAttribute) || entry.second.size() > longestText;
		});

		ErrorCode result = ErrorCode::MESSAGING_ERR_TARGET_TYPE_INVALID;
		if (!IsAllowed(request, message)) {
			result = ErrorCode::NONE; // With an error the client says that the other player is not there
		} else switch (std::get<0>(message.target)) {
			case GameManagerComponent::Id: result = SendToMatch(request, message); break;
			case PlaygroupsComponent::Id: result = SendToParty(request, message); break;
			case UserSessionComponent::Id: result = SendToPlayer(request, message); break;
			case RoomsComponent::Id: result = SendToRoom(request, message); break;
		}
		if (result != ErrorCode::NONE) {
			request.reply(result);
			return;
		}

		TDF::Packet packet;
		packet.put_integer("MGID", received.attributes.empty() ? 0 : received.attributes.begin()->first);
		packet.push_list("MIDS", TDF::Type::Integer); // vector<uint32_t>
		for (const auto& [id, _] : received.attributes) {
			packet.put_integer("", id);
		}
		packet.pop();
		request.reply(packet);
	}

	ChatGuard& MessagingComponent::GetChatGuard() {
		using namespace Game;
		static ChatGuard guard(ChatRules {
			.messages = { .atOnce = Config::GetU32(CONFIG_CHAT_AT_ONCE), .oneEveryMs = Config::GetU32(CONFIG_CHAT_MS_PER_MESSAGE) },
			.invites = { .atOnce = Config::GetU32(CONFIG_CHAT_INVITES_AT_ONCE), .oneEveryMs = Config::GetU32(CONFIG_CHAT_MS_PER_INVITE) },
			.longest = Config::GetU32(CONFIG_CHAT_LONGEST),
			.sameAgainMs = Config::GetU32(CONFIG_CHAT_SAME_AGAIN_MS),
			.muteAfter = Config::GetU32(CONFIG_CHAT_MUTE_AFTER),
			.muteMs = Config::GetU32(CONFIG_CHAT_MUTE_MS),
			.hasLobby = Config::GetBool(CONFIG_CHAT_LOBBY),
			.blockedWords = ChatRules::ReadWords(Config::Get(CONFIG_CHAT_BLOCKED_WORDS))
		});
		return guard;
	}

	bool MessagingComponent::IsAllowed(const Request& request, const ClientMessage& message) {
		const auto& user = request.get_user();
		const auto& account = user->get_username();
		const auto now = utils::get_milliseconds();
		auto& guard = GetChatGuard();
		if (message.type == partyInvite) {
			return guard.MayInvite(account, now);
		}
		if (message.type != chat) {
			return true; // How an invite went
		}
		const auto text = message.attributes.find(textAttribute);
		const auto verdict = guard.Check(account, text == message.attributes.end() ? std::string_view() : text->second, std::get<0>(message.target) == RoomsComponent::Id, now);
		if (verdict == ChatGuard::Verdict::Fine) {
			return true;
		}
		if (auto reason = guard.Explain(account, verdict, now); !reason.empty()) {
			auto answer = message; // For the one who wrote only, where they wrote
			answer.attributes[textAttribute] = std::move(reason);
			Deliver(user->get_id(), *user, answer);
		}
		return false;
	}

	ErrorCode MessagingComponent::SendToMatch(Request& request, const ClientMessage& message) {
		const auto& user = request.get_user();
		const auto game = Game::GameManager::GetGame(static_cast<uint32_t>(std::get<2>(message.target)));
		if (!game || !game->GetRoster().Has(user->get_id())) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}

		const auto text = message.attributes.find(textAttribute);
		if (text != message.attributes.end() && text->second.starts_with("!") && Game::DevCommands::AreEnabled() && game->GetRoster().IsHost(user->get_id())
			&& Game::MayGiveDevCommands(request.get_client().get_address())) {
			auto answer = message; // For the one who asked only
			answer.attributes[textAttribute] = RunCommand(game, text->second.substr(1));
			Deliver(user->get_id(), *user, answer);
			return ErrorCode::NONE;
		}
		for (const auto userId : game->GetRoster().GetUsers()) {
			Deliver(userId, *user, message);
		}
		return ErrorCode::NONE;
	}

	ErrorCode MessagingComponent::SendToParty(Request& request, const ClientMessage& message) {
		const auto& user = request.get_user();
		const auto party = Parties::Instance().GetOf(user->get_id());
		if (!party || party->id != std::get<2>(message.target)) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		for (const auto& member : party->SeenBy(user->get_id()).members) {
			Deliver(member.userId, *user, message);
		}
		return ErrorCode::NONE;
	}

	ErrorCode MessagingComponent::SendToRoom(Request& request, const ClientMessage& message) {
		const auto& user = request.get_user();
		const auto room = SporeNet::Get().GetRoomManager().GetRoomOf(user->get_id());
		if (!room || room->GetId() != std::get<2>(message.target)) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		if (message.type != chat) {
			return ErrorCode::MESSAGING_ERR_TARGET_TYPE_INVALID; // An invite is for one player
		}
		for (const auto memberId : room->GetMembers()) {
			Deliver(memberId, *user, message);
		}
		return ErrorCode::NONE;
	}

	ErrorCode MessagingComponent::SendToPlayer(Request& request, const ClientMessage& message) {
		const auto& user = request.get_user();
		const auto targetId = static_cast<int64_t>(std::get<2>(message.target));
		if (const auto bot = SporeNet::Get().GetUserManager().GetUserById(targetId); bot && bot->IsBot()) {
			switch (message.type) {
				case partyInvite: return InviteBot(*user, *bot, message);
				case chat: return AnswerAsBot(*user, bot, message);
				default: return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
			}
		}
		if (targetId == user->get_id() || !OnlineClients::Instance().IsOnline(targetId)) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		if (message.type != chat && !HandleInvite(user->get_id(), targetId, message)) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		Deliver(targetId, *user, message);
		if (message.type == chat) {
			Deliver(user->get_id(), *user, message); // The client shows its own whispers only when it gets them back
		}
		return ErrorCode::NONE;
	}

	ErrorCode MessagingComponent::InviteBot(const SporeNet::User& sender, const SporeNet::User& asked, const ClientMessage& message) {
		const auto senderId = sender.get_id();
		const auto skill = Game::BotAccounts::Instance().GetSkill(asked.get_id());
		// The game remembers who has a name, so it asks for the same bot again when the player wants a second one.
		const auto bot = skill ? PlaygroupsComponent::TakeBot(*skill) : nullptr;
		if (!bot || !HandleInvite(senderId, bot->get_id(), message)) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		auto& parties = Parties::Instance();
		parties.EndInvite(senderId, bot->get_id()); // Said yes
		const auto partyId = parties.GetOf(senderId)->id;
		if (!PlaygroupsComponent::SeatBot(*bot, partyId)) { // Now, or the next invite would get the same one
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		Game::BotAccounts::Instance().Dress(*bot, sender);
		auto& presence = bot->get_extended_data().presence;
		presence = sender.get_extended_data().presence;
		presence.state = PresenceState::Online_Navigation; // Always ready: the leader's client waits for all to be there

		// After the answer to the invite.
		OnlineClients::Instance().Run(senderId, [senderId, bot, partyId] {
			PlaygroupsComponent::ShowBot(*bot, partyId);
			ClientMessage joined;
			joined.attributes[textAttribute] = "3";
			joined.target = { static_cast<uint16_t>(UserSessionComponent::Id), 1, static_cast<uint64_t>(senderId) };
			joined.type = inviteStatus;
			Deliver(senderId, *bot, joined);
		});
		return ErrorCode::NONE;
	}

	ErrorCode MessagingComponent::AnswerAsBot(const SporeNet::User& sender, const SporeNet::UserPtr& asked, const ClientMessage& message) {
		const auto senderId = sender.get_id();
		const auto party = Parties::Instance().GetOf(senderId);
		const auto bot = party ? FindBotIn(*party, asked) : nullptr;
		if (!bot) {
			return ErrorCode::MESSAGING_ERR_TARGET_NOT_FOUND;
		}
		Deliver(senderId, sender, message); // The client shows its own whispers only when it gets them back

		const auto text = message.attributes.find(textAttribute);
		const bool isSentAway = text != message.attributes.end() && utils::string_iequals(std::string_view(text->second), std::string_view("leave"));
		ClientMessage answer;
		answer.target = message.target;
		answer.type = chat;
		if (bot->IsInMatch()) {
			answer.attributes[textAttribute] = "I stay until this match is over.";
		} else if (!isSentAway || party->leaderId != senderId) {
			answer.attributes[textAttribute] = "I go when the party's leader tells me: leave";
		} else {
			// Ours: the game offers to remove only members who have lost their connection (its movie `party`).
			answer.attributes[textAttribute] = "See you!";
			OnlineClients::Instance().Run(senderId, [bot, partyId = party->id] {
				if (const auto current = Parties::Instance().GetOf(bot->get_id()); current && current->id == partyId) {
					PlaygroupsComponent::Leave(bot->get_id(), PlaygroupsComponent::LeaveReason::Left);
				}
			});
		}
		Deliver(senderId, *bot, answer);
		return ErrorCode::NONE;
	}

	bool MessagingComponent::HandleInvite(int64_t senderId, int64_t targetId, const ClientMessage& message) {
		auto& parties = Parties::Instance();
		if (message.type == partyInvite) {
			const auto partyId = message.attributes.find(partyAttribute);
			const auto party = parties.GetOf(senderId);
			if (IsIgnored(targetId, senderId)) {
				return true; // The sender is not told, and nobody hears of it (Deliver)
			}
			return partyId != message.attributes.end() && party && partyId->second == std::to_string(party->id)
				&& parties.Invite(senderId, targetId, static_cast<uint32_t>(utils::get_unix_time()));
		}

		// How it went, as one digit. Read from Darkspin: 3 is told after the invited player has joined, 6 takes the
		// invite back, and the others turn it down.
		const auto status = message.attributes.find(textAttribute);
		if (message.type != inviteStatus || status == message.attributes.end() || status->second.size() != 1) {
			return false;
		}
		if (status->second == "3") {
			const auto party = parties.GetOf(senderId);
			return party && party->Find(targetId);
		}
		return status->second == "6" ? parties.EndInvite(senderId, targetId) : parties.EndInvite(targetId, senderId);
	}

	bool MessagingComponent::IsIgnored(int64_t userId, int64_t senderId) {
		const auto user = SporeNet::Get().GetUserManager().GetUserById(userId);
		if (!user) {
			return false;
		}
		const auto lock = user->Lock();
		return user->GetContacts().Has(SporeNet::Contacts::List::Ignored, senderId);
	}

	void MessagingComponent::Deliver(int64_t userId, const SporeNet::User& sender, const ClientMessage& message) {
		if (message.type != inviteStatus && IsIgnored(userId, sender.get_id())) {
			return;
		}
		ServerMessage delivered;
		delivered.name = sender.get_name();
		delivered.messageId = 1;
		delivered.time = static_cast<uint32_t>(utils::get_unix_time());
		delivered.source = { static_cast<uint16_t>(UserSessionComponent::Id), 1, static_cast<uint64_t>(sender.get_id()) };
		delivered.message = message;

		const auto packet = std::make_shared<TDF::Packet>();
		delivered.Write(*packet);
		OnlineClients::Instance().Notify(userId, packet, Id, PacketID::NotifyMessage);
	}

	void MessagingComponent::Say(int64_t userId, const std::string& text) {
		const auto user = SporeNet::Get().GetUserManager().GetUserById(userId);
		if (!user) {
			return;
		}
		if (const auto game = user->get_game()) {
			SayIn(userId, { static_cast<uint16_t>(GameManagerComponent::Id), 1, game->GetId() }, text);
		} else if (const auto room = SporeNet::Get().GetRoomManager().GetRoomOf(userId)) {
			SayIn(userId, { static_cast<uint16_t>(RoomsComponent::Id), 1, room->GetId() }, text);
		}
	}

	void MessagingComponent::Say(int64_t userId, uint32_t gameId, const std::string& text) {
		SayIn(userId, { static_cast<uint16_t>(GameManagerComponent::Id), 1, gameId }, text);
	}

	void MessagingComponent::SayIn(int64_t userId, const decltype(ClientMessage::target)& target, const std::string& text) {
		ServerMessage message;
		message.name = "Server";
		message.messageId = 1;
		message.time = static_cast<uint32_t>(utils::get_unix_time());
		message.message.attributes[textAttribute] = text;
		message.message.target = target;
		message.message.type = chat;

		const auto packet = std::make_shared<TDF::Packet>();
		message.Write(*packet);
		OnlineClients::Instance().Notify(userId, packet, Id, PacketID::NotifyMessage);
	}

	std::string MessagingComponent::RunCommand(const Game::InstancePtr& game, const std::string& text) {
		const std::string_view command = text;
		if (command.starts_with("packet ")) {
			// packet id
			const auto packet = command.substr(7);
			if (packet.starts_with("reload")) {
				game->AddClientTask(0, RakNet::PacketID::ReloadLevel);
				return "<reloaded level>";
			}
			if (packet.starts_with("deploycharacter")) {
				game->AddClientTask(0, RakNet::PacketID::PlayerCharacterDeploy);
				return "<tried to deploy character>";
			}
			game->AddClientTask(0, utils::to_number<RakNet::PacketID>(packet, 0));
			return "<sent packet " + std::string(packet) + ">";
		}
		if (command.starts_with("lua ")) {
			const auto script = command.substr(4);
			if (script.starts_with("reload")) {
				game->AddServerTask([game] { game->GetLua().Reload(); });
				return "<reload lua scripts>";
			}
			game->AddServerTask([game, buffer = std::string(script)] { game->GetLua().LoadBuffer(buffer); });
			return "<load lua buffer>";
		}
		if (command.starts_with("debug")) {
			game->AddClientTask(0, RakNet::PacketID::PhysicsChanged);
			return text;
		}
		return Game::DevCommands::Run(game, command);
	}

	void MessagingComponent::OnFetchMessages(Request& request) {
		std::cout << "OnFetchMessages" << std::endl;
	}

	void MessagingComponent::OnPurgeMessages(Request& request) {
		std::cout << "OnPurgeMessages" << std::endl;
	}

	void MessagingComponent::OnTouchMessages(Request& request) {
		std::cout << "OnTouchMessages" << std::endl;
	}

	void MessagingComponent::OnGetMessages(Request& request) {
		std::cout << "OnGetMessages" << std::endl;
	}
}
