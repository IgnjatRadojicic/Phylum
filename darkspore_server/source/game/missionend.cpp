
// Include
#include "missionend.h"

#include "enemyspawner.h"
#include "instance.h"
#include "itemroller.h"
#include "levelencounters.h"
#include "levellayout.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectives.h"

#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <format>

// Game
namespace Game {
	namespace {
		// What BeamOutModifier waits before it hides the hero.
		constexpr uint64_t beamOutTime = 500;
	}

	MissionEnd::MissionEnd(Instance& game) : mGame(game) {}

	void MissionEnd::Leave(const PlayerPtr& player) {
		if (HasBegun() || !player || !mGame.GetEncounters().IsBossDead()) {
			return;
		}
		mGame.GetLua().Trace(std::format("MISSION leave player={}", player->GetId()));
		if (const auto hero = player->GetDeployedCharacterObject()) {
			mGame.GetModifiers().RequestByGuid(utils::hash_id("BeamOutModifier"), hero->GetId(), {});
		}
		mResultsAt = mGame.GetTime() + beamOutTime;
	}

	void MissionEnd::Update() {
		if (mResultsAt && mGame.GetTime() >= *mResultsAt) {
			mResultsAt.reset();
			mIsOver = true;
			ShowResults();
		}
	}

	void MissionEnd::Collect(const PlayerPtr& player) {
		auto& cashOut = mGame.GetCashOutData();
		if (!mIsOver || !player || player->GetId() >= cashOut.players.size() || !mPaidPlayers.insert(player->GetId()).second) {
			return;
		}
		auto& reward = cashOut.players[player->GetId()];
		const auto completed = mGame.GetChainData().GetResult()->levelIndex;
		const MedalCount medals {
			.bronze = static_cast<uint8_t>(reward.bronzeMedals),
			.silver = static_cast<uint8_t>(reward.silverMedals),
			.gold = static_cast<uint8_t>(reward.goldMedals)
		};
		reward.odds = mGame.GetLua().GetCashOutOdds(cashOut.planetsCompleted, CashOutRules::World(completed), medals, false);

		const ItemRoller roller(ItemTables::Instance(), [](size_t count) { return utils::random::get<size_t>(0, count - 1); });
		const auto& user = player->GetUser();
		for (uint32_t i = 0; i < CashOutRules::ItemCount(cashOut.planetsCompleted); ++i) {
			const auto roll = utils::random::get<uint32_t>(1, 100);
			const auto rolled = roller.Roll(CashOutRules::ItemLevel(completed, cashOut.planetsCompleted), CashOutRules::RarityOf(roll, reward.odds));
			if (!rolled) {
				continue;
			}
			SporeNet::Part item(rolled->part);
			item.SetPrefix(rolled->prefix);
			item.SetPrefix(rolled->secondPrefix, true);
			item.SetSuffix(rolled->suffix);
			item.SetLevel(static_cast<uint16_t>(rolled->level));
			item.SetRarity(rolled->rarity);
			item.SetCost(rolled->price);
			item.SetCreationDate(utils::get_unix_time());
			mGame.GetLua().Trace(std::format("REWARD player={} part={:#010x} level={} rarity={} roll={} rare={} epic={}", player->GetId(),
				item.GetRigblockAssetHash(), item.GetLevel(), static_cast<int>(item.GetRarity()), roll, reward.odds.rare, reward.odds.epic));
			user->AddPart(item);
			reward.items.push_back({ std::move(item), roll });
		}
		user->Save();
	}

	bool MissionEnd::HasBegun() const {
		return mResultsAt || mIsOver;
	}

	void MissionEnd::ShowResults() {
		auto& chain = mGame.GetChainData();
		const auto completed = chain.GetLevelIndex();
		const auto medals = mGame.GetObjectives().CountMedals();

		RakNet::MissionResult result;
		result.level = chain.GetLevel();
		result.levelIndex = completed;
		result.seconds = static_cast<uint32_t>(mGame.GetTimeElapsed() / 1000);
		result.players = mGame.GetMissionStats().GetPlayers();

		// The planet that comes next, as the player would find it.
		if (chain.SetLevelByIndex(completed + 1)) {
			Level next;
			if (next.Load(chain.GetDifficultyName(), std::string(chain.GetName()), LevelLayout::RollSeed())) {
				EnemySpawner spawner(mGame);
				spawner.Load(next, chain.GetLevelIndex(), true, LevelLayout::RollSeed());
				spawner.Describe(chain);
			}
		}
		chain.SetProgression(1);
		chain.SetResult(result);

		auto& cashOut = mGame.GetCashOutData();
		cashOut.planetsCompleted = 1;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (const auto index = player->GetId(); index < medals.size()) {
				const auto xp = player->GetUser()->get_account().xp;
				cashOut.players[index] = {
					.startXp = xp, .finalXp = xp,
					.goldMedals = medals[index].gold, .silverMedals = medals[index].silver, .bronzeMedals = medals[index].bronze
				};
			}
		}
		KeepProgress();

		mGame.GetLua().Trace(std::format("MISSION complete level={} seconds={} kills={} gold={} silver={} bronze={}", completed,
			result.seconds, result.players[0].kills, medals[0].gold, medals[0].silver, medals[0].bronze));
		mGame.SendMissionResults();
	}

	void MissionEnd::KeepProgress() const {
		const auto completed = mGame.GetChainData().GetResult()->levelIndex;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto& user = player->GetUser();
			if (auto& account = user->get_account(); account.chainProgression < completed) {
				account.chainProgression = completed;
				user->Save();
			}
		}
	}
}
