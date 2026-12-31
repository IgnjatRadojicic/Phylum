
#ifndef _SPORENET_SIGNINTICKETS_HEADER
#define _SPORENET_SIGNINTICKETS_HEADER

// Include
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>

// SporeNet
namespace SporeNet {
	// SignInTicket
	struct SignInTicket {
		std::string account;
		std::string code; // What the game sends in place of a password
		std::chrono::seconds lifetime {};
		std::string player; // Their name from now on, also in an account that had another
		std::optional<uint32_t> picture; // The one the player chose in the launcher, if it told
		bool showsNewItems = false; // Their game has the file for them (docs/variants.md)
	};

	// SignInTickets
	// The launcher signs its player in without a password (docs/signin.md). A ticket is good for one sign-in of one
	// account, and an account has one at most.
	class SignInTickets {
		public:
			using Time = std::chrono::steady_clock::time_point;

			void Add(const SignInTicket& ticket, Time now);

			// Goes with every ticket this account gets from now on.
			void SetPicture(const std::string& account, uint32_t picture);
			void SetShowsNewItems(const std::string& account, bool shows);

			// The ticket if the code is this account's. It is then used up.
			std::optional<SignInTicket> Use(const std::string& account, std::string_view code, Time now);

		private:
			struct Held {
				SignInTicket ticket;
				Time expiresAt;
			};
			std::map<std::string, Held> mTickets;
			std::map<std::string, uint32_t> mPictures;
			std::set<std::string> mShowNewItems;
	};
}

#endif
