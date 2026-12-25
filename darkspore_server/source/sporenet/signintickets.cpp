
// Include
#include "signintickets.h"

// SporeNet
namespace SporeNet {
	void SignInTickets::Add(const SignInTicket& ticket, Time now) {
		auto& held = mTickets.insert_or_assign(ticket.account, Held { ticket, now + ticket.lifetime }).first->second;
		if (const auto picture = mPictures.find(ticket.account); picture != mPictures.end()) {
			held.ticket.picture = picture->second;
		}
	}

	void SignInTickets::SetPicture(const std::string& account, uint32_t picture) {
		mPictures.insert_or_assign(account, picture);
	}

	std::optional<SignInTicket> SignInTickets::Use(const std::string& account, std::string_view code, Time now) {
		const auto it = mTickets.find(account);
		if (it == mTickets.end()) {
			return std::nullopt;
		}
		if (now >= it->second.expiresAt) {
			mTickets.erase(it);
			return std::nullopt;
		}
		if (it->second.ticket.code != code) {
			return std::nullopt;
		}
		auto ticket = std::move(it->second.ticket);
		mTickets.erase(it);
		return ticket;
	}
}
