
// Include
#include "experience.h"

#include "aicontrol.h"
#include "attributes.h"
#include "gamerules.h"
#include "instance.h"
#include "lua.h"
#include "noun.h"
#include "object.h"
#include "player.h"
#include "playerlevels.h"
#include "serverevent.h"

#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <format>

// Game
namespace Game {
	Experience::Experience(Instance& game) : mGame(game) {}

	void Experience::EnemyDied(const Object& enemy) {
		const auto& noun = enemy.GetNoun();
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		if (!data || !noun->IsCreature() || !enemy.IsWorthExperience() || enemy.GetPlayerIndex() != 0xFF || IsHeroSummon(enemy)) {
			return;
		}

		const auto& players = mGame.GetPlayers();
		for (const auto& [_, player] : players) {
			const auto hero = player->GetDeployedCharacterObject();
			const auto usual = Worth(data->GetChallengeValue(), players.size(), hero ? hero->GetAttributeValue(AttributeType::XPBoost) : 0.f);
			const auto worth = static_cast<uint32_t>(std::lround(static_cast<float>(usual) * GameRules::Get().experience));
			if (player->GetId() >= mEarned.size() || worth == 0) {
				continue;
			}
			auto& earned = mEarned[player->GetId()];
			earned += worth;
			if (player->ShowExperience(player->GetUser()->get_account().xp + earned) && hero) {
				ServerEvent event;
				event.mServerEventDef = utils::hash_id("level_up_effect.ServerEventDef");
				event.mObjectId = hero->GetId();
				event.mPosition = hero->GetPosition();
				mGame.SendServerEvent(event);
				mGame.GetLua().Trace(std::format("LEVELUP player={} level={}", player->GetId(), player->GetLevel()));
			}
			mGame.SendLabsPlayerUpdate(player);
		}
	}

	void Experience::Keep(PlayerEarnings& earnings) {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (player->GetId() >= mEarned.size()) {
				continue;
			}
			const auto lock = player->GetUser()->Lock();
			auto& account = player->GetUser()->get_account();
			const auto before = account.xp;
			account.xp = std::max(before, std::min(before + mEarned[player->GetId()], PlayerLevels::MostExperience()));
			if (const auto level = PlayerLevels::Of(account.xp); level > account.level) {
				account.creatureRewards += PlayerLevels::HeroesFor(level) - PlayerLevels::HeroesFor(account.level);
				account.level = level;
			}
			earnings[player->GetId()].experience += account.xp - before;
		}
		mEarned.fill(0);
	}

	uint32_t Experience::Worth(int32_t challenge, size_t players, float bonus) {
		// The game's own rule was on EA's servers only. Footage shows an enemy gives its challenge value; the rest is Darkspin's.
		constexpr float perOtherPlayer = 0.2f;
		if (challenge <= 0 || players == 0) {
			return 0;
		}
		const float company = 1.f + static_cast<float>(players - 1) * perOtherPlayer;
		return static_cast<uint32_t>(std::lround(static_cast<float>(challenge) * company * std::max(0.f, 1.f + bonus)));
	}
}
