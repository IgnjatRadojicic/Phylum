// Include
#include <doctest/doctest.h>

#include "blaze/functions.h"
#include "blaze/requestfields.h"
#include "blaze/tdf.h"
#include "databuffer.h"

using namespace Blaze;

namespace {
	// What the other side reads of a packet.
	TDF::Parser Sent(const TDF::Packet& packet) {
		DataBuffer buffer;
		packet.Write(buffer);
		buffer.set_position(0);
		TDF::Parser parser;
		parser.Read(buffer);
		return parser;
	}
}

TEST_CASE("Presence survives the way over the wire, and what follows it too") {
	PresenceInfo presence;
	presence.typeId = 0xC0513268;
	presence.state = PresenceState::Online_Navigation;
	presence.level = 61785;
	presence.partySize = 2;
	presence.extra = 25;

	TDF::Packet packet;
	presence.Write(packet);
	packet.put_integer("USID", 7);

	const auto parser = Sent(packet);
	PresenceInfo read;
	read.Read(RequestFields::Struct(parser.GetDocument(), "CVAR"));
	CHECK(read == presence);
	CHECK(RequestFields::Integer(parser.GetDocument(), "USID") == 7);
}

TEST_CASE("A player who has not said where they are is sent as nothing") {
	TDF::Packet packet;
	PresenceInfo().Write(packet);
	packet.put_integer("USID", 7);

	const auto parser = Sent(packet);
	PresenceInfo read;
	read.Read(RequestFields::Struct(parser.GetDocument(), "CVAR"));
	CHECK(read == PresenceInfo());
	CHECK(RequestFields::Integer(parser.GetDocument(), "USID") == 7);
}

TEST_CASE("The fields of a request are read, whatever a client sends") {
	TDF::Packet packet;
	packet.push_struct("PGRP");
	packet.put_string("UKEY", "12");
	packet.pop();
	packet.push_map("ATTR", TDF::Type::String, TDF::Type::String);
	packet.put_string("a", "b");
	packet.pop();

	const auto parser = Sent(packet);
	const auto& request = parser.GetDocument();
	CHECK(RequestFields::Text(RequestFields::Struct(request, "PGRP"), "UKEY") == "12");
	CHECK(RequestFields::Texts(request, "ATTR").at("a") == "b");
	CHECK(RequestFields::Texts(request, "PGRP").empty());
	CHECK(RequestFields::Text(request, "PGRP").empty());
	CHECK(RequestFields::Integer(RequestFields::Struct(request, "NONE"), "UKEY") == 0);
}

TEST_CASE("A request is read as what it should be, whatever it holds") {
	TDF::Packet packet;
	packet.put_integer("GID", 5'000'000'000);
	packet.put_string("NAME", "meow");
	packet.push_list("TARG", TDF::Type::Struct);
	packet.push_struct("");
	packet.put_integer("PID", 7);
	packet.pop();
	packet.pop();

	const auto parser = Sent(packet);
	const RequestField request(parser.GetDocument());
	CHECK(request["GID"].GetUint64() == 5'000'000'000);
	CHECK(request["GID"].GetUint() == static_cast<uint32_t>(5'000'000'000)); // The lower half, as before
	CHECK(request["NAME"].GetString() == "meow");
	CHECK(request["TARG"]["_Content"].At(0)["PID"].GetUint() == 7);

	// Missing, or something else
	CHECK(request["TARG"]["_Content"].At(1)["PID"].GetUint() == 0);
	CHECK(request["NONE"]["_Content"].At(0)["PID"].GetUint() == 0);
	CHECK(request["NAME"].GetUint() == 0);
	CHECK(request["NAME"].GetArray().empty());
	CHECK(request["GID"].GetString().empty());
	CHECK(request["GID"].GetObject().empty());
	CHECK(request["GID"].GetStruct().IsObject());
}

TEST_CASE("The records of the game are read from an empty request") {
	const rapidjson::Value nothing(rapidjson::kObjectType);
	GameManager::CreateGameRequest game;
	game.Read(nothing);
	CHECK(game.name.empty());
	ClientMessage message;
	message.Read(nothing);
	CHECK(message.attributes.empty());
	ClientData data;
	data.Read(nothing);
	CHECK(data.serviceName.empty());
}

TEST_CASE("A message nested thousands deep is refused, and the next one read") {
	DataBuffer buffer;
	for (int i = 0; i < 5000; ++i) {
		buffer.write_u32_be(static_cast<uint32_t>(TDF::Type::Struct) | 0x86EB0000); // Some label
	}
	buffer.set_position(0);
	TDF::Parser parser;
	CHECK_THROWS(parser.Read(buffer));

	TDF::Packet packet;
	packet.push_struct("GAME");
	packet.put_integer("GID", 3);
	packet.pop();
	DataBuffer next;
	packet.Write(next);
	next.set_position(0);
	parser.Read(next);
	CHECK(RequestField(parser.GetDocument())["GAME"]["GID"].GetUint() == 3);
}
