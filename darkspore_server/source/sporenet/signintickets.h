
#ifndef _SPORENET_SIGNINTICKETS_HEADER
#define _SPORENET_SIGNINTICKETS_HEADER

// Include
#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <string_view>

// SporeNet
namespace SporeNet {
	// SignInTicket
	struct SignInTicket {
		std::string account;
		std::string code; // What the game sends in place of a password
		std::chrono::seconds lifetime {};
		std::string player; // The name a new account gets
	};

	// SignInTickets
	// The launcher signs its player in without a password (docs/signin.md). A ticket is good for one sign-in of one
	// account, and an account has one at most.
	class SignInTickets {
		public:
			using Time = std::chrono::steady_clock::time_point;

			void Add(const SignInTicket& ticket, Time now);

			// The player's name if the code is this account's ticket, which is then used up.
			std::optional<std::string> Use(const std::string& account, std::string_view code, Time now);

		private:
			struct Held {
				std::string code;
				std::string player;
				Time expiresAt;
			};
			std::map<std::string, Held> mTickets;
	};
}

#endif
