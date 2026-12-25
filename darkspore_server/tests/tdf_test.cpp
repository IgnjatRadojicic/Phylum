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
