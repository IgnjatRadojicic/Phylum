
// Include
#include "hostchanges.h"

#include "sporenet/instance.h"
#include "sporenet/user.h"

#include "game/instance.h"
#include "game/itemroller.h"
#include "game/ownedpart.h"
#include "game/player.h"
#include "game/serverevent.h"

#include "blaze/component/messagingcomponent.h"
#include "blaze/onlineclients.h"

#include "utils/functions.h"

namespace {
	using SporeNet::AccountChange;
	using SporeNet::ChangeAnswer;
	using SporeNet::ChangeKind;

	// The game adds an item in a level as loot. On the ship it asks for the list when the editor opens.
	void ShowInLevel(const SporeNet::User& user, const SporeNet::Part& part) {
		if (const auto game = user.get_game(); game && game->HasStarted()) {
			game->AddServerTask([id = user.get_id(), part, instance = std::weak_ptr(game)] {
				const auto level = instance.lock();
				if (const auto player = level ? level->GetPlayer(id) : nullptr) {
					Game::ClientEvent event;
					event.SetLootPickup(player->GetId(), part);
					level->SendClientEvent(event);
				}
			});
		}
	}

	ChangeAnswer GiveItem(SporeNet::User& user, const AccountChange& change) {
		const Game::ItemRoller roller(Game::ItemTables::Instance(), [](size_t count) { return utils::random::get<size_t>(0, count - 1); });
		const auto what = static_cast<uint16_t>(change.what);
		const auto item = change.kind == ChangeKind::GiveNamedItem ? roller.RollNamed(what, change.level, change.rarity) : roller.RollFor(what, change.level, change.rarity);
		if (!item) {
			return ChangeAnswer::Unknown;
		}
		const auto part = Game::MakeOwnedPart(*item);
		if (!user.GiveItem(part)) {
			return ChangeAnswer::Full;
		}
		ShowInLevel(user, part);
		return ChangeAnswer::Done;
	}

	ChangeAnswer Change(SporeNet::User& user, const AccountChange& change) {
		switch (change.kind) {
			case ChangeKind::GiveHero: return user.GiveHero(change.what);
			case ChangeKind::TakeHero: return user.TakeHero(change.what);
			case ChangeKind::GiveHeroPick: return user.GiveHeroPick();
			case ChangeKind::GiveItem:
			case ChangeKind::GiveNamedItem: return GiveItem(user, change);
			case ChangeKind::TakeItem: return user.get_parts().Take(change.what);
		}
		return ChangeAnswer::Unknown;
	}
}

std::optional<ChangeAnswer> HostChanges::Apply(const ChangeOrder& order) {
	auto& users = SporeNet::Get().GetUserManager();
	const auto user = users.Peek(order.account);
	if (!user) {
		return ChangeAnswer::Later; // They have never played here
	}
	const auto lock = user->Lock();
	if (user->GetReceipts().Has(order.change.number)) {
		return user->Save() ? std::optional(ChangeAnswer::Done) : std::nullopt;
	}
	const auto answer = Change(*user, order.change);
	if (answer != ChangeAnswer::Done) {
		return answer;
	}
	user->GetReceipts().Add(order.change.number);
	if (!user->Save()) {
		return std::nullopt;
	}
	if (Blaze::OnlineClients::Instance().IsOnline(user->get_id())) {
		Blaze::MessagingComponent::Say(user->get_id(), order.text);
	} else {
		users.AddNews(order.account, order.text);
	}
	return answer;
}
