
// Include
#include "messagingcomponent.h"
#include "gamemanagercomponent.h"
#include "usersessioncomponent.h"

#include "sporenet/instance.h"
#include "sporenet/user.h"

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

	void MessagingComponent::OnSendMessageResponse(Request& request) {
		ClientMessage message;
		message.Read(request.get_request());

		uint32_t id;
		if (!message.attributes.empty()) {
			id = message.attributes.begin()->first;
		} else {
			id = 0;
		}

		TDF::Packet packet;
		packet.put_integer("MGID", id);
		packet.push_list("MIDS", TDF::Type::Integer); // vector<uint32_t>
		for (const auto& [id, _] : message.attributes) {
			packet.put_integer("", id);
		}
		packet.pop();

		request.reply(packet);

		// Notifications
		NotifyMessage(request, message);
	}

	void MessagingComponent::NotifyMessage(Request& request, const ClientMessage& clientMessage) {
		ServerMessage serverMessage;
		serverMessage.flags = 0;
		serverMessage.messageId = 1;
		serverMessage.time = static_cast<uint32_t>(utils::get_unix_time());
		serverMessage.message = clientMessage;

		auto componentId = std::get<0>(clientMessage.target);
		auto localId = std::get<2>(clientMessage.target);
		switch (componentId) {
			case GameManagerComponent::Id: {
				const auto& user = request.get_user();
				const auto game = Game::GameManager::GetGame(static_cast<uint32_t>(localId));
				if (!user || !game || !game->GetRoster().Has(user->get_id())) {
					break;
				}
				serverMessage.name = user->get_name();

				auto& messageText = serverMessage.message.attributes[0xFF02];
				if (messageText.starts_with("!") && Game::DevCommands::AreEnabled() && game->GetRoster().IsHost(user->get_id())) {
					messageText = RunCommand(game, messageText.substr(1));
					break; // Its answer is for the one who asked
				}

				for (const auto userId : game->GetRoster().GetUsers()) {
					if (userId != user->get_id()) {
						const auto packet = std::make_shared<TDF::Packet>();
						serverMessage.Write(*packet);
						OnlineClients::Instance().Notify(userId, packet, Id, PacketID::NotifyMessage);
					}
				}
				break;
			}

			case UserSessionComponent::Id: {
				const auto& user = SporeNet::Get().GetUserManager().GetUserById(localId);
				if (user) {
					serverMessage.name = user->get_name();
				}

				break;
			}
		}

		if (!serverMessage.name.empty()) {
			TDF::Packet packet;
			serverMessage.Write(packet);

			request.notify(packet, Id, PacketID::NotifyMessage);
		}
	}

	void MessagingComponent::Say(int64_t userId, uint32_t gameId, const std::string& text) {
		constexpr uint32_t chat = 2;

		ServerMessage message;
		message.name = "Server";
		message.messageId = 1;
		message.time = static_cast<uint32_t>(utils::get_unix_time());
		message.message.attributes[0xFF02] = text;
		message.message.target = { static_cast<uint16_t>(GameManagerComponent::Id), 1, gameId };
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

	void MessagingComponent::OnSendMessage(Request& request) {
		std::cout << "OnSendMessage" << std::endl;
		OnSendMessageResponse(request);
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
