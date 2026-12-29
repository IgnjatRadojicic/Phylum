
// Include
#include "onlineclients.h"
#include "client.h"

#include <boost/asio/post.hpp>

#include <exception>
#include <iostream>
#include <algorithm>
#include <utility>

// Blaze
namespace Blaze {
	OnlineClients& OnlineClients::Instance() {
		static OnlineClients clients;
		return clients;
	}

	void OnlineClients::Add(int64_t userId, Client& client) {
		std::scoped_lock lock(mMutex);
		mClients[userId] = &client;
		mGreeted.erase(userId);
	}

	bool OnlineClients::Greet(int64_t userId) {
		std::scoped_lock lock(mMutex);
		return mGreeted.insert(userId).second;
	}

	void OnlineClients::Remove(const Client& client) {
		std::scoped_lock lock(mMutex);
		std::erase_if(mClients, [&](const auto& entry) { return entry.second == &client; });
	}

	bool OnlineClients::IsOnline(const Client& client) {
		std::scoped_lock lock(mMutex);
		return std::ranges::any_of(mClients, [&](const auto& entry) { return entry.second == &client; });
	}

	bool OnlineClients::IsOnline(int64_t userId) {
		std::scoped_lock lock(mMutex);
		return mClients.contains(userId);
	}

	std::optional<std::string> OnlineClients::GetAddress(int64_t userId) {
		std::scoped_lock lock(mMutex);
		const auto found = mClients.find(userId);
		return found != mClients.end() ? std::optional(found->second->get_address()) : std::nullopt;
	}

	std::optional<uint32_t> OnlineClients::GetServerAddress(int64_t userId) {
		std::scoped_lock lock(mMutex);
		const auto found = mClients.find(userId);
		return found != mClients.end() ? found->second->get_server_address() : std::nullopt;
	}

	std::vector<int64_t> OnlineClients::GetUsers() {
		const std::scoped_lock lock(mMutex);
		std::vector<int64_t> users;
		for (const auto& [userId, _] : mClients) {
			users.push_back(userId);
		}
		return users;
	}

	void OnlineClients::Notify(int64_t userId, std::shared_ptr<const TDF::Packet> packet, uint16_t component, uint16_t command) {
		std::scoped_lock lock(mMutex);
		const auto found = mClients.find(userId);
		if (found == mClients.end()) {
			return;
		}
		boost::asio::post(found->second->get_io_service(), [this, userId, packet = std::move(packet), component, command] {
			// It may have gone in the meantime. From here on it cannot: it ends on this thread.
			const auto client = Find(userId);
			if (!client) {
				return;
			}
			try {
				client->notify(*packet, component, command);
				client->flush();
			} catch (const std::exception& error) {
				// Its own read finds the broken connection, and ends it.
				std::cout << "Could not notify user " << userId << ": " << error.what() << std::endl;
			}
		});
	}

	void OnlineClients::Run(int64_t userId, std::function<void()> work) {
		std::scoped_lock lock(mMutex);
		if (const auto found = mClients.find(userId); found != mClients.end()) {
			boost::asio::post(found->second->get_io_service(), std::move(work));
		}
	}

	void OnlineClients::HangUp(int64_t userId) {
		if (const auto client = Find(userId)) {
			client->HangUp();
		}
	}

	Client* OnlineClients::Find(int64_t userId) {
		std::scoped_lock lock(mMutex);
		const auto found = mClients.find(userId);
		return found != mClients.end() ? found->second : nullptr;
	}
}
