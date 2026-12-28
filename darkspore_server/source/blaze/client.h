
#ifndef _BLAZE_CLIENT_HEADER
#define _BLAZE_CLIENT_HEADER

// Include
#include "types.h"
#include "functions.h"
#include "messagebuffer.h"
#include "requestfields.h"

#include "network/client.h"

#include "sporenet/user.h"

#include <boost/asio/ssl.hpp>

#include <cstdint>
#include <deque>
#include <optional>

// Blaze
namespace Blaze {
	class Request;

	// Client
	class Client : public Network::Client {
		public:
			Client(boost::asio::io_context& io_service, boost::asio::ssl::context& context);
			~Client() override;

			auto& get_io_service() { return mIoService; }

			auto& get_socket() { return mSocket.lowest_layer(); }

			auto get_id() const { return mId; }
			// Where the game connects from, without the port. Empty once the connection is gone.
			std::string get_address() const;
			// Where the game has reached this server: the same place its level is at.
			std::optional<uint32_t> get_server_address() const;

			const SporeNet::UserPtr& get_user() const { return mUser; }
			void set_user(const SporeNet::UserPtr& user);

			const auto& get_request() const { return mParser.GetDocument(); }

			auto& data() { return mData; }
			const auto& data() const { return mData; }

			void start();

			void notify(const TDF::Packet& packet, uint16_t component, uint16_t command, ErrorCode error = ErrorCode::NONE);
			// Sends what waits to go out, as fast as the other side reads. Nobody is waited for: all players share this thread.
			void flush();
			void reply(const Request& request, ErrorCode error = ErrorCode::NONE);
			void reply(const Request& request, const TDF::Packet& packet, ErrorCode error = ErrorCode::NONE);

			// Ends the connection from here. The read that waits on it then fails, which ends the client.
			void HangUp();

			void handle_handshake(const boost::system::error_code& error);
			// Carries out what has come. Throws if it makes no sense, and then the connection is to be closed.
			void Receive(std::span<const uint8_t> bytes);

			void handle_read(const boost::system::error_code& error, size_t bytes_transferred);

		private:
			void send(MessageType message_type, uint32_t message_id, uint16_t component_id, uint16_t command_id, uint16_t error_code, const DataBuffer& buffer);

			void parse_packet(DataBuffer& message);

			void WriteNext();
			void OnWritten(const boost::system::error_code& error);

			// The connection is gone. Its player leaves the match, and the client is deleted.
			void End();
			// The match may keep it for them (GameManagerComponent::OnConnectionLost).
			static void GiveUpPlaces(const SporeNet::User& user);

		protected:
			boost::asio::ssl::stream<boost::asio::ip::tcp::socket> mSocket;

			MessageBuffer mReceived;
			TDF::Parser mParser;

			std::vector<DataBuffer> mWriteBuffers;
			std::deque<DataBuffer> mOutgoing; // The first is being written
			size_t mOutgoingSize = 0;
			bool mIsWriting = false;
			bool mHasEnded = false; // Only waits for the last write to come back

			SporeNet::UserPtr mUser;

			ClientData mData;
			
			uint32_t mCurrentMessageId;
			uint32_t mId;
	};

	// Request
	class Request {
		public:
			Request(Client& client);

			const auto& get_request() const { return mClient.get_request(); }

			auto& get_client() { return mClient; }
			const auto& get_client() const { return mClient; }

			decltype(auto) get_user() const { return mClient.get_user(); }
			void set_user(const SporeNet::UserPtr& user) { mClient.set_user(user); }

			auto get_component() const { return mComponent; }
			auto get_command() const { return mCommand; }

			decltype(auto) begin() const { return get_request().MemberBegin(); }
			decltype(auto) end() const { return get_request().MemberEnd(); }
			decltype(auto) find(const std::string& field) const { return get_request().FindMember(field); }
			RequestField operator[](const char* field) const { return RequestField(get_request())[field]; }

			void notify(const TDF::Packet& packet, uint16_t component, uint16_t command, ErrorCode error = ErrorCode::NONE) const;
			void reply(ErrorCode error = ErrorCode::NONE) const;
			void reply(const TDF::Packet& packet, ErrorCode error = ErrorCode::NONE) const;

		private:
			Client& mClient;

			MessageType mMessageType = MessageType::Message;
			uint32_t mMessageId = 0;

			uint16_t mLength = 0;
			uint16_t mComponent = 0;
			uint16_t mCommand = 0;
			uint16_t mErrorCode = 0;
			
			friend class Client;
	};
}

#endif
