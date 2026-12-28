
// Include
#include "client.h"
#include "component.h"
#include "onlineclients.h"

#include "component/associationcomponent.h"
#include "component/authcomponent.h"
#include "component/gamemanagercomponent.h"
#include "component/messagingcomponent.h"
#include "component/playgroupscomponent.h"
#include "component/roomscomponent.h"
#include "component/usersessioncomponent.h"

#include "utils/log.h"

#include <boost/bind/bind.hpp>
#include <iostream>

// Blaze
namespace Blaze {
	namespace {
		// What a client that reads slowly may leave waiting, in bytes. The longest answers have some ten thousand.
		constexpr size_t mostOutgoing = 4 * 1024 * 1024;
	}

	// Client
	Client::Client(boost::asio::io_context& io_service, boost::asio::ssl::context& context) :
		Network::Client(io_service), mSocket(io_service, context)
	{
		static uint32_t id = 0;
		mId = ++id;
		
		//
		int timeout = -1;

		auto nativeHandle = get_socket().native_handle();
		setsockopt(nativeHandle, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(int));
		setsockopt(nativeHandle, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(int));

		mSocket.set_verify_mode(boost::asio::ssl::verify_none);
		mReadBuffer.resize(10240);
	}

	Client::~Client() {
		OnlineClients::Instance().Remove(*this);
	}

	void Client::set_user(const SporeNet::UserPtr& user) {
		OnlineClients::Instance().Remove(*this);
		mUser = user;
		if (mUser) {
			// Signed in again before their old connection was found broken. Its place in the match and the party is not this one's.
			if (OnlineClients::Instance().IsOnline(mUser->get_id())) {
				GiveUpPlaces(*mUser);
			}
			OnlineClients::Instance().Add(mUser->get_id(), *this);
		}
	}

	std::string Client::get_address() const {
		boost::system::error_code error;
		const auto endpoint = mSocket.lowest_layer().remote_endpoint(error);
		return error ? std::string() : endpoint.address().to_string();
	}

	std::optional<uint32_t> Client::get_server_address() const {
		boost::system::error_code error;
		const auto address = mSocket.lowest_layer().local_endpoint(error).address();
		return !error && address.is_v4() ? std::optional(address.to_v4().to_uint()) : std::nullopt;
	}

	void Client::start() {
		mSocket.async_handshake(boost::asio::ssl::stream_base::server,
			boost::bind(&Client::handle_handshake, this, boost::asio::placeholders::error));
	}

	void Client::send(MessageType message_type, uint32_t message_id, uint16_t component_id, uint16_t command_id, uint16_t error_code, const DataBuffer& buffer) {
		const auto component = ComponentManager::Get(component_id);
		if (component) {
			bool dontSend = component_id == UserSessionComponent::Id && command_id == 25;
			if (!dontSend) {
				std::cout << utils::timestamp << component->GetName() << "::";
				if (message_type == MessageType::Notification) {
					std::cout << component->GetNotificationPacketName(command_id);
				} else {
					std::cout << component->GetReplyPacketName(command_id);
				}
				std::cout << " sent" << std::endl;
			}
		} else {
			std::cout << utils::timestamp << " sending unknown? (" << component_id << ", " << command_id << ")" << std::endl;
		}

#if 1
		DataBuffer& writeBuffer = mWriteBuffers.emplace_back();

		size_t length = buffer.size();

		writeBuffer.write_u16_be(static_cast<uint16_t>(length));
		writeBuffer.write_u16_be(component_id);
		writeBuffer.write_u16_be(command_id);
		writeBuffer.write_u16_be(error_code);

		uint32_t message = 0;
		message |= static_cast<uint32_t>(message_type) << 28;
		message |= message_id & 0xFFFFF;
		writeBuffer.write_u32_be(message);

		if (length > 0) {
			writeBuffer.insert(buffer);
		}
#else
		size_t length = buffer.size();

		mWriteBuffer.write_u16_be(static_cast<uint16_t>(length));
		mWriteBuffer.write_u16_be(static_cast<uint16_t>(header.component));
		mWriteBuffer.write_u16_be(header.command);
		mWriteBuffer.write_u16_be(header.error_code);

		if (header.message_type != MessageType::Notification) {
			uint32_t message = 0;
			message |= static_cast<uint32_t>(header.message_type) << 28;
			// message |= 0 & 0x3FF;
			message |= header.message_id & 0xFFFFF;
			mWriteBuffer.write_u32_be(message);
		} else {
			mWriteBuffer.write_u16_le(static_cast<uint16_t>(header.message_type) << 4);
			mWriteBuffer.write_u16_be(header.message_id);
		}

		if (length > 0) {
			mWriteBuffer.insert(buffer);
		}
#endif
	}

	void Client::notify(const TDF::Packet& packet, uint16_t component, uint16_t command, ErrorCode error) {
		DataBuffer buffer;
		packet.Write(buffer);

		send(MessageType::Notification, 0, component, command, static_cast<uint32_t>(error) >> 16, buffer);
	}

	void Client::reply(const Request& request, ErrorCode error) {
		MessageType messageType = (error != ErrorCode::NONE) ? MessageType::ErrorReply : MessageType::Reply;

		DataBuffer emptyBuffer;
		send(messageType, request.mMessageId, request.mComponent, request.mCommand, static_cast<uint32_t>(error) >> 16, emptyBuffer);
	}

	void Client::reply(const Request& request, const TDF::Packet& packet, ErrorCode error) {
		MessageType messageType = (error != ErrorCode::NONE) ? MessageType::ErrorReply : MessageType::Reply;

		DataBuffer buffer;
		packet.Write(buffer);

		send(messageType, request.mMessageId, request.mComponent, request.mCommand, static_cast<uint32_t>(error) >> 16, buffer);
	}

	void Client::flush() {
		for (auto& buffer : std::exchange(mWriteBuffers, {})) {
			mOutgoingSize += buffer.size();
			mOutgoing.push_back(std::move(buffer));
		}
		if (mOutgoingSize > mostOutgoing) {
			std::cout << "Connection closed: a client does not read what it is sent." << std::endl;
			HangUp();
			return;
		}
		WriteNext();
	}

	void Client::WriteNext() {
		if (mIsWriting || mOutgoing.empty()) {
			return;
		}
		mIsWriting = true;
		boost::asio::async_write(mSocket, boost::asio::buffer(mOutgoing.front().data(), mOutgoing.front().size()),
			boost::bind(&Client::OnWritten, this, boost::asio::placeholders::error));
	}

	void Client::OnWritten(const boost::system::error_code& error) {
		mIsWriting = false;
		if (mHasEnded) {
			delete this;
			return;
		}
		if (error) {
			HangUp(); // Its read fails then, and ends it
			return;
		}
		mOutgoingSize -= mOutgoing.front().size();
		mOutgoing.pop_front();
		WriteNext();
	}

	void Client::handle_handshake(const boost::system::error_code& error) {
		if (!error) {
			mSocket.async_read_some(boost::asio::buffer(mReadBuffer.data(), mReadBuffer.capacity()),
				boost::bind(&Client::handle_read, this, boost::asio::placeholders::error, boost::asio::placeholders::bytes_transferred));
		} else if (error == boost::asio::error::eof || error == boost::asio::error::connection_reset) {
			std::cout << "Handshake error: Client disconnected." << std::endl;
			End();
		} else {
			std::cout << "Handshake error: " << error.message() << std::endl;
			End();
		}
	}

	void Client::Receive(std::span<const uint8_t> bytes) {
		mReceived.Add(bytes);
		mWriteBuffers.clear();
		while (auto message = mReceived.Next()) {
			parse_packet(*message);
		}
	}

	void Client::handle_read(const boost::system::error_code& error, size_t bytes_transferred) {
		if (!error) {
			// Whatever a client sends, only its own connection may end by it.
			try {
				Receive({ mReadBuffer.data(), bytes_transferred });
				flush();

				mSocket.async_read_some(boost::asio::buffer(mReadBuffer.data(), mReadBuffer.capacity()),
					boost::bind(&Client::handle_read, this, boost::asio::placeholders::error, boost::asio::placeholders::bytes_transferred));
			} catch (const std::exception& fault) {
				std::cout << "Connection closed: " << fault.what() << std::endl;
				End();
			}
		} else if (error == boost::asio::error::eof || error == boost::asio::error::connection_reset) {
			std::cout << "Error: Client disconnected." << std::endl;
			End();
		} else {
			std::cout << "Error: " << error.message() << std::endl;
			End();
		}
	}

	void Client::HangUp() {
		boost::system::error_code ignored;
		mSocket.lowest_layer().close(ignored);
	}

	void Client::End() {
		// Not when the same player has signed in again in the meantime: the match is the new connection's.
		if (mUser && OnlineClients::Instance().IsOnline(*this)) {
			GiveUpPlaces(*mUser);
			AssociationComponent::TellSignedOut(*mUser);
		}
		if (mIsWriting) {
			OnlineClients::Instance().Remove(*this);
			mHasEnded = true;
			HangUp();
			return;
		}
		delete this;
	}

	void Client::GiveUpPlaces(const SporeNet::User& user) {
		GameManagerComponent::OnConnectionLost(user);
		PlaygroupsComponent::Leave(user.get_id(), PlaygroupsComponent::LeaveReason::Disconnected);
		RoomsComponent::Leave(user.get_id());
	}

	void Client::parse_packet(DataBuffer& message) {
		Request request(*this);
		request.mLength = message.read_u16_be();
		request.mComponent = message.read_u16_be();
		request.mCommand = message.read_u16_be();
		request.mErrorCode = message.read_u16_be();

		const uint32_t idAndType = message.read_u32_be();
		request.mMessageType = static_cast<MessageType>(idAndType >> 28);
		request.mMessageId = idAndType & 0xFFFFF;
		mParser.Read(message);

		const auto component = ComponentManager::Get(request.mComponent);
		if (!component) {
			std::cout << "Unknown component: " << request.mComponent << std::endl;
			return;
		}

		if (component->ParsePacket(request)) {
			bool dontSend = request.mComponent == UserSessionComponent::Id && request.mCommand == 25;
			if (!dontSend) {
				std::cout << utils::timestamp << component->GetName() << "::" << component->GetReplyPacketName(request.mCommand) << " received" << std::endl;
				// People send their logs around: a sign-in carries the password, and a message what somebody wrote to a friend.
				if (request.mComponent != AuthComponent::Id && request.mComponent != MessagingComponent::Id) {
					Log(get_request());
				}
				std::cout << std::endl;
			}
		} else {
			std::cout << utils::timestamp << component->GetName() << ": Command " << request.mCommand << " does not exist." << std::endl;
		}
	}

	// Request
	Request::Request(Client& client)
		: mClient(client) {}

	void Request::notify(const TDF::Packet& packet, uint16_t component, uint16_t command, ErrorCode error) const {
		mClient.notify(packet, component, command, error);
	}

	void Request::reply(ErrorCode error) const {
		mClient.reply(*this, error);
	}

	void Request::reply(const TDF::Packet& packet, ErrorCode error) const {
		mClient.reply(*this, packet, error);
	}
}

/*
	Encoded names in client
		ADDR - union
		NQOS
		NLMP
		BSDK - string
		BTIM - string
		CLNT - string
		CSKU - string
		CVER - string
		DSDK - string
		ENV - string
		FPID - union
		LOC - integer
		NAME - string
		PLAT - string
		PROF - string
		TIID - unknown
		RPRT - unknown
		PJID - unknown
		OIDS - unknown
		CSIG - unknown
		ADRS - unknown
		XDNS - integer
		SECU - integer
		MSGS - unknown
		NMAP - unknown
		AMAP - unknown
*/
