
// Include
#include "absentplayers.h"
#include "object.h"
#include "sporenet/user.h"

// Game
namespace Game {
	void AbsentPlayers::Keep(const PlayerPtr& player) {
		Absent absent { .player = player, .deployed = player->GetCurrentDeckIndex() };
		for (uint32_t i = 0; i < absent.heroes.size(); ++i) {
			if (const auto hero = player->GetCharacterObject(i)) {
				absent.heroes[i] = { hero->GetHealth(), hero->GetMana() };
			}
		}
		mAbsent.insert_or_assign(player->GetUser()->get_id(), std::move(absent));
	}

	PlayerPtr AbsentPlayers::Get(int64_t userId) const {
		const auto found = mAbsent.find(userId);
		return found != mAbsent.end() ? found->second.player : nullptr;
	}

	std::vector<int64_t> AbsentPlayers::GetUsers() const {
		std::vector<int64_t> users;
		for (const auto& [userId, _] : mAbsent) {
			users.push_back(userId);
		}
		return users;
	}

	void AbsentPlayers::Forget(int64_t userId) {
		mAbsent.erase(userId);
	}

	uint32_t AbsentPlayers::Restore(int64_t userId) const {
		const auto& absent = mAbsent.at(userId);
		const auto& player = *absent.player;
		absent.player->SetSquad(player.GetSquad());
		for (uint32_t i = 0; i < absent.heroes.size(); ++i) {
			if (const auto hero = player.GetCharacterObject(i)) {
				hero->SetHealth(absent.heroes[i].health);
				hero->SetMana(absent.heroes[i].mana);
				absent.player->SyncCharacterData(i);
			}
		}
		const auto isAlive = [&](uint32_t index) { return player.GetCharacterObject(index) && !player.GetCharacterObject(index)->IsDead(); };
		if (isAlive(absent.deployed)) {
			return absent.deployed;
		}
		for (uint32_t i = 0; i < absent.heroes.size(); ++i) {
			if (isAlive(i)) {
				return i;
			}
		}
		return absent.deployed;
	}
}
