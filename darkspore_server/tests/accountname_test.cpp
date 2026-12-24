// Include
#include <doctest/doctest.h>

#include "sporenet/accountname.h"

using SporeNet::IsAccountName;

TEST_CASE("An account is named by an e-mail address or a simple name") {
	CHECK(IsAccountName("someone@example.com"));
	CHECK(IsAccountName("some.one+game@example.com"));
	CHECK(IsAccountName("6f9619ff8b86d011b42d00c04fc964ff@phylum.local"));
	CHECK(IsAccountName("player one"));
}

TEST_CASE("An account's name cannot lead out of the accounts' folder") {
	for (const auto name : { "", "..", "../config", "..\\config", "/etc/x", "C:x", "a/b", "a\nb", "name.", "name " }) {
		CHECK_FALSE(IsAccountName(name));
	}
}
