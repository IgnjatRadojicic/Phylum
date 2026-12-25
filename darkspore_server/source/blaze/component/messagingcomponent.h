
#ifndef _BLAZE_COMPONENT_MESSAGING_HEADER
#define _BLAZE_COMPONENT_MESSAGING_HEADER

// Include
#include "blaze/component.h"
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
			// Responses
			static void OnSendMessageResponse(Request& request);

			// Notifications
			static void NotifyMessage(Request& request, const ClientMessage& clientMessage);
			// Something the server says to a player in the chat of their match. From any thread.
			static void Say(int64_t userId, uint32_t gameId, const std::string& text);

		private:
			static void OnSendMessage(Request& request);
			static void OnFetchMessages(Request& request);
			static void OnPurgeMessages(Request& request);
			static void OnTouchMessages(Request& request);
			static void OnGetMessages(Request& request);

			// A development command from the chat, without its "!". What to show in answer.
			static std::string RunCommand(const Game::InstancePtr& game, const std::string& text);
	};
}

#endif
