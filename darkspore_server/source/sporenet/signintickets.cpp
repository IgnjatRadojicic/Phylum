
// Include
#include "signintickets.h"

// SporeNet
namespace SporeNet {
	void SignInTickets::Add(const SignInTicket& ticket, Time now) {
		mTickets.insert_or_assign(ticket.account, Held { ticket.code, ticket.player, now + ticket.lifetime });
	}

	std::optional<std::string> SignInTickets::Use(const std::string& account, std::string_view code, Time now) {
		const auto it = mTickets.find(account);
		if (it == mTickets.end()) {
			return std::nullopt;
		}
		if (now >= it->second.expiresAt) {
			mTickets.erase(it);
			return std::nullopt;
		}
		if (it->second.code != code) {
			return std::nullopt;
		}
		auto player = std::move(it->second.player);
		mTickets.erase(it);
		return player;
	}
}
