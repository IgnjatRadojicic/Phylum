// Include
#include <doctest/doctest.h>

#include "blaze/messagebuffer.h"
#include "blaze/tdf.h"

#include <stdexcept>

using Blaze::MessageBuffer;

namespace {
	using Bytes = std::vector<uint8_t>;

	// A message for component 9 whose body is these bytes.
	Bytes Message(const Bytes& body) {
		Bytes message { 0, static_cast<uint8_t>(body.size()), 0, 9, 0, 7, 0, 0, 0, 0, 0, 1 };
		message.insert(message.end(), body.begin(), body.end());
		return message;
	}

	void Read(const Bytes& body) {
		DataBuffer buffer;
		buffer.reserve(body.size());
		(void)buffer.write<uint8_t>(body.data(), body.size());
		buffer.set_position(0);
		Blaze::TDF::Parser().Read(buffer);
	}

	const Bytes label { 0x92, 0x2B, 0x25 };

	Bytes Value(Blaze::TDF::Type type, const Bytes& rest) {
		Bytes value = label;
		value.push_back(static_cast<uint8_t>(type));
		value.insert(value.end(), rest.begin(), rest.end());
		return value;
	}
}

TEST_CASE("A message that comes in pieces waits until it is whole") {
	MessageBuffer buffer;
	const auto message = Message({ 1, 2, 3 });
	for (size_t i = 0; i + 1 < message.size(); ++i) {
		buffer.Add({ &message[i], 1 });
		CHECK_FALSE(buffer.Next());
	}
	buffer.Add({ &message.back(), 1 });
	const auto whole = buffer.Next();
	REQUIRE(whole);
	CHECK(whole->size() == message.size());
	CHECK_FALSE(buffer.Next());
}

TEST_CASE("Messages that come together are taken one by one") {
	MessageBuffer buffer;
	auto both = Message({ 1 });
	const auto second = Message({ 2, 3 });
	both.insert(both.end(), second.begin(), second.end());
	buffer.Add(both);
	CHECK(buffer.Next()->size() == MessageBuffer::HeaderSize + 1);
	CHECK(buffer.Next()->size() == MessageBuffer::HeaderSize + 2);
	CHECK_FALSE(buffer.Next());
}

TEST_CASE("A damaged message is an error, and never read past its end") {
	using enum Blaze::TDF::Type;
	CHECK_NOTHROW(Read(Value(String, { 0x00 })));
	CHECK_NOTHROW(Read(Value(String, { 0x03, 'h', 'i', 0 })));
	CHECK_THROWS_AS(Read(Value(String, { 0x09, 'h', 'i', 0 })), std::out_of_range);
	CHECK_THROWS_AS(Read(Value(String, { 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F })), std::out_of_range);
	CHECK_THROWS_AS(Read(Value(Struct, { 0x92 })), std::out_of_range);
}

TEST_CASE("The game's own message with a spare zero at its end is read whole") {
	const Bytes fromTheGame {
		0x8f, 0x68, 0x72, 0x07, 0x01, 0xa8, 0xc9, 0x89, 0x85, 0x18, 0x8f, 0x68, 0x72, 0x03, 0x9f, 0x2c, 0x00, 0x00, 0x01,
		0xb3, 0x6b, 0x00, 0x00, 0xad, 0xb0, 0x07, 0xcf, 0x48, 0x74, 0x00, 0x03, 0xe3, 0x4c, 0xa1, 0x00, 0x00, 0x00, 0x00
	};
	CHECK_NOTHROW(Read(fromTheGame));
}
