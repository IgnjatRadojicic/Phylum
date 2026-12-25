
#include <doctest/doctest.h>

#include "sporenet/contacts.h"

using SporeNet::Contacts;
using List = SporeNet::Contacts::List;

TEST_CASE("A new player has no friends and ignores nobody, least of all themselves") {
	const Contacts contacts;
	CHECK(contacts.Get(List::Friends).empty());
	CHECK(contacts.Get(List::Ignored).empty());
}

TEST_CASE("Somebody is in a list once, and in the other only if put there") {
	Contacts contacts;
	CHECK(contacts.Add(List::Friends, { 7, "friend", 1 }));
	CHECK_FALSE(contacts.Add(List::Friends, { 7, "friend", 2 }));
	CHECK(contacts.Has(List::Friends, 7));
	CHECK_FALSE(contacts.Has(List::Ignored, 7));
	CHECK(contacts.Remove(List::Friends, 7));
	CHECK_FALSE(contacts.Remove(List::Friends, 7));
	CHECK(contacts.Get(List::Friends).empty());
}

TEST_CASE("A list has an end") {
	Contacts contacts;
	for (size_t id = 1; id <= Contacts::mostOfAList; ++id) {
		CHECK(contacts.Add(List::Ignored, { static_cast<int64_t>(id), "someone", 0 }));
	}
	CHECK_FALSE(contacts.Add(List::Ignored, { 1000, "one too many", 0 }));
}

TEST_CASE("Both lists are kept with the account") {
	Contacts contacts;
	contacts.Add(List::Friends, { 7, "friend", 11 });
	contacts.Add(List::Ignored, { 8, "stranger", 12 });
	pugi::xml_document document;
	auto user = document.append_child("user");
	contacts.Write(user);

	Contacts read;
	read.Read(user);
	REQUIRE(read.Get(List::Friends).size() == 1);
	CHECK(read.Get(List::Friends).front().name == "friend");
	CHECK(read.Get(List::Friends).front().since == 11);
	REQUIRE(read.Get(List::Ignored).size() == 1);
	CHECK(read.Get(List::Ignored).front().id == 8);

	read.Read(document.append_child("older account"));
	CHECK(read.Get(List::Friends).empty());
}
