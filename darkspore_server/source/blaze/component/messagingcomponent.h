
#ifndef _BLAZE_COMPONENT_MESSAGING_HEADER
#define _BLAZE_COMPONENT_MESSAGING_HEADER

// Include
#include "blaze/component.h"
#include "blaze/chatguard.h"
#include "blaze/functions.h"
#include "predefined.h"

// Blaze
namespace Blaze {
	// MessagingComponent
	class MessagingComponent : public Component {
		public:
			enum : uint16_t { Id = 0x0F };

			uint16_t GetId() const override;

			std::string_view GetName() const override;
			std::string_view GetReplyPacketName(uint16_t command) const override;
			std::string_view GetNotificationPacketName(uint16_t command) const override;

			bool ParsePacket(Request& request) override;

		public:
			// Something the server says to a player in the chat of their match. From any thread.
			static void Say(int64_t userId, uint32_t gameId, const std::string& text);
			// The same wherever they are: in the chat of their match, or of the ships' room. Only on the network's thread.
			static void Say(int64_t userId, const std::string& text);
			// What the host allows in the chat, and who is muted. Only for the network's thread.
			static ChatGuard& GetChatGuard();

		private:
			static void OnSendMessage(Request& request);
			// Whether the message goes out. If not, the sender is told why.
			static bool IsAllowed(const Request& request, const ClientMessage& message);
			// Each brings the message to those it is for, or says what is wrong with it.
			static ErrorCode SendToMatch(Request& request, const ClientMessage& message);
			static ErrorCode SendToParty(Request& request, const ClientMessage& message);
			static ErrorCode SendToRoom(Request& request, const ClientMessage& message);
			static ErrorCode SendToPlayer(Request& request, const ClientMessage& message);
			// Whether the sender may send this about an invite to a party, which also keeps the invite or ends it.
			static bool HandleInvite(int64_t senderId, int64_t targetId, const ClientMessage& message);
			// A bot always comes.
			static ErrorCode InviteBot(const SporeNet::User& sender, const SporeNet::User& bot, const ClientMessage& message);
			// A bot that is told to leave does, if the one who says it leads the party.
			static ErrorCode AnswerAsBot(const SporeNet::User& sender, const SporeNet::UserPtr& bot, const ClientMessage& message);
			// Whether this user does not want to hear from the sender.
			static bool IsIgnored(int64_t userId, int64_t senderId);
			static void Deliver(int64_t userId, const SporeNet::User& sender, const ClientMessage& message);
			// From "Server", which is no player.
			static void SayIn(int64_t userId, const decltype(ClientMessage::target)& target, const std::string& text);

			static void OnFetchMessages(Request& request);
			static void OnPurgeMessages(Request& request);
			static void OnTouchMessages(Request& request);
			static void OnGetMessages(Request& request);

			// A development command from the chat, without its "!". What to show in answer.
			static std::string RunCommand(const Game::InstancePtr& game, const std::string& text);
	};
}

#endif
