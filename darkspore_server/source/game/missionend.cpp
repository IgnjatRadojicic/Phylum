
// Include
#include "missionend.h"

#include "campaign.h"
#include "enemyspawner.h"
#include "gamerules.h"
#include "instance.h"
#include "itemlevel.h"
#include "itemroller.h"
#include "ownedpart.h"
#include "levelencounters.h"
#include "levellayout.h"
#include "lua.h"
#include "modifiersystem.h"
#include "newitems.h"
#include "newplayer.h"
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
		if (HasEnded() || !player || IsBack(*player) || !mGame.GetEncounters().IsBossDead()) {
			return;
		}
		mGame.GetLua().Trace(std::format("MISSION leave player={}", player->GetId()));
		BeamOut(*player);
		mCountdown.Start(mGame.GetTime());

		if (ArePeopleBack()) {
			return;
		}
		mGame.Say(player->GetUser()->get_id(), "Waiting for the others to return to the ship.");
		for (const auto& [_, other] : mGame.GetPlayers()) {
			if (!IsBack(*other) && !other->IsBot()) {
				mGame.Say(other->GetUser()->get_id(), player->GetUser()->get_name() + " has returned to the ship.");
			}
		}
	}

	void MissionEnd::ReturnFallen() {
		mBeamedOutAt = mGame.GetTime();
		for (const auto& [_, player] : mGame.GetPlayers()) {
			mGame.GetLua().Trace(std::format("MISSION fallen after the win player={}", player->GetId()));
			mReturned.insert(player->GetId());
		}
	}

	void MissionEnd::BeamOut(Player& player) {
		mReturned.insert(player.GetId());
		mBeamedOutAt = mGame.GetTime();
		player.StartSwapWait(mBeamedOutAt); // The hero who leaves is the one on the field
		if (const auto hero = player.GetDeployedCharacterObject()) {
			mGame.GetModifiers().RequestByGuid(utils::hash_id("BeamOutModifier"), hero->GetId(), {});
		}
	}

	bool MissionEnd::IsBack(const Player& player) const {
		// Nobody waits for one whose squad is dead.
		return mReturned.contains(player.GetId()) || !player.HasLivingHero();
	}

	bool MissionEnd::ArePeopleBack() const {
		return std::ranges::all_of(mGame.GetPlayers(), [this](const auto& entry) { return entry.second->IsBot() || IsBack(*entry.second); });
	}

	void MissionEnd::AwaitTheOthers() {
		const auto now = mGame.GetTime();
		const auto warning = mCountdown.TakeWarning(now);
		const bool isTimeUp = mCountdown.IsOver(now);
		const bool arePeopleBack = ArePeopleBack();
		bool isEverybodyBack = true;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (IsBack(*player)) {
				continue;
			}
			if (isTimeUp || (arePeopleBack && player->IsBot())) {
				mGame.GetLua().Trace(std::format("MISSION fetch player={}", player->GetId()));
				BeamOut(*player);
				continue;
			}
			isEverybodyBack = false;
			if (warning) {
				mGame.Say(player->GetUser()->get_id(), std::format("The others are waiting on the ship. You return in {} seconds.", *warning));
			}
		}
		if (isEverybodyBack) {
			mResultsAt = mBeamedOutAt + beamOutTime;
		} else if (warning) {
			TellTheWaiting(*warning);
		}
	}

	void MissionEnd::TellTheWaiting(uint32_t seconds) const {
		// Their client goes on showing the level, with a button that does nothing any more.
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (mReturned.contains(player->GetId())) {
				mGame.Say(player->GetUser()->get_id(), std::format("Waiting for the others to return to the ship, {} seconds at most.", seconds));
			}
		}
	}

	void MissionEnd::Update() {
		if (IsWon() && !HasEnded()) {
			AwaitTheOthers();
		}
		if (mResultsAt && mGame.GetTime() >= *mResultsAt) {
			mResultsAt.reset();
			mIsOver = true;
			mGame.KeepPlayerStats(); // Before the players are saved
			mWasShared = mGame.GetPlayers().size() > 1;
			mGame.ForgetAbsentPlayers();
			if (mGame.IsTutorial()) {
				EndTutorial();
			} else {
				ShowResults();
			}
		}
	}

	bool MissionEnd::CanFlyOn(const Player& player) const {
		const auto& result = mGame.GetChainData().GetResult();
		return mIsOver && !mPaidPlayers.contains(player.GetId()) && result && result->mostPlanets != 0;
	}

	bool MissionEnd::WasShared() const {
		return mWasShared;
	}

	void MissionEnd::Collect(const PlayerPtr& player) {
		auto& cashOut = mGame.GetCashOutData();
		// The tutorial ends without a result, and pays nothing here.
		const auto& result = mGame.GetChainData().GetResult();
		if (!mIsOver || !result || !player || player->GetId() >= cashOut.players.size() || !mPaidPlayers.insert(player->GetId()).second) {
			return;
		}
		auto& reward = cashOut.players[player->GetId()];
		const auto completed = result->levelIndex;
		const MedalCount medals {
			.bronze = static_cast<uint8_t>(reward.bronzeMedals),
			.silver = static_cast<uint8_t>(reward.silverMedals),
			.gold = static_cast<uint8_t>(reward.goldMedals)
		};
		const auto& user = player->GetUser();
		const auto lock = user->Lock();
		auto& lastBonus = user->get_account().cashoutBonusTime;
		const auto now = utils::get_unix_time();
		reward.hasDailyBonus = GameRules::Get().dailyBonus && CashOutRules::HasDailyBonus(lastBonus, now);
		if (reward.hasDailyBonus) {
			lastBonus = static_cast<uint32_t>(now);
		}
		reward.odds = mGame.GetLua().GetCashOutOdds(cashOut.planetsCompleted, ItemLevel::World(completed), medals, reward.hasDailyBonus).Times(GameRules::Get().runRewards);

		const ItemRoller roller(ItemTables::Instance(), [](size_t count) { return utils::random::get<size_t>(0, count - 1); }, NewItems::AreFor(*user));
		for (uint32_t i = 0; i < CashOutRules::ItemCount(cashOut.planetsCompleted); ++i) {
			const auto roll = utils::random::get<uint32_t>(1, 100);
			const auto rarity = CashOutRules::RarityOf(roll, reward.odds);
			const auto rolled = roller.Roll(completed, ItemLevel::Of(completed, rarity, cashOut.planetsCompleted), rarity);
			if (!rolled) {
				continue;
			}
			auto item = MakeOwnedPart(*rolled);
			mGame.GetLua().Trace(std::format("REWARD player={} part={:#010x} level={} rarity={} roll={} rare={} epic={} daily={}", player->GetId(),
				item.GetRigblockAssetHash(), item.GetLevel(), static_cast<int>(item.GetRarity()), roll, reward.odds.rare, reward.odds.epic, reward.hasDailyBonus));
			user->TakePart(item);
			reward.items.push_back({ std::move(item), roll });
		}
		user->Save();
	}

	bool MissionEnd::IsWon() const {
		return !mReturned.empty();
	}

	bool MissionEnd::HasEnded() const {
		return mResultsAt || mIsOver;
	}

	void MissionEnd::EndTutorial() {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto& user = player->GetUser();
			const auto lock = user->Lock();
			NewPlayer::FinishTutorial(*user);
			user->Save();
			mGame.GetLua().Trace(std::format("TUTORIAL complete player={} level={}", player->GetId(), user->get_account().level));
		}
		mGame.SendTutorialEnd();
	}

	void MissionEnd::ShowResults() {
		const auto& campaign = Campaign::Instance();
		auto& chain = mGame.GetChainData();
		auto& run = mGame.GetRun();
		const auto completed = chain.GetLevelIndex();
		const auto stars = chain.GetStarLevel();
		const auto medals = mGame.GetObjectives().CountMedals();
		auto earnings = mGame.GetMissionStats().GetEarnings();
		mGame.GetExperience().Keep(earnings);
		run.Add(medals, mGame.GetMissionStats().GetPlayers(), earnings);

		RakNet::MissionResult result;
		result.earnings = earnings;
		result.level = chain.GetLevel();
		result.levelIndex = completed;
		result.seconds = static_cast<uint32_t>(mGame.GetLevelTime() / 1000);
		result.players = mGame.GetMissionStats().GetPlayers();
		result.run = run.GetDeeds();
		if (KeepProgress(completed, stars)) {
			result.film = campaign.FilmAfter(completed);
		}

		// The planet that comes next, as the players will find it. The last level comes again, with one star more each time.
		const bool isLast = completed == campaign.GetLast();
		const auto following = isLast ? completed : completed + 1;
		if (mGame.ChooseLevel(following, isLast ? stars + 1 : 0)) {
			chain.SetIntroduction(0, chain.IsReplay() ? 0 : campaign.Get(following)->voice);
			result.mostPlanets = MostPlanets();
			Level next;
			if (next.Load(chain.GetDifficultyName(), chain.GetName(), chain.GetLayoutSeed())) {
				EnemySpawner spawner(mGame);
				spawner.Load(next, chain);
				spawner.Describe(chain);
			}
		}
		chain.SetProgression(run.GetPlanets());
		chain.SetResult(result);

		auto& cashOut = mGame.GetCashOutData();
		cashOut.planetsCompleted = run.GetPlanets();
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (const auto index = player->GetId(); index < medals.size()) {
				const auto xp = player->GetUser()->get_account().xp;
				const auto& earned = run.GetMedals()[index];
				const auto& found = run.GetEarnings()[index];
				cashOut.players[index] = {
					.dna = found.dna, .startXp = xp - found.experience, .finalXp = xp,
					.goldMedals = earned.gold, .silverMedals = earned.silver, .bronzeMedals = earned.bronze
				};
			}
		}

		mGame.GetLua().Trace(std::format("MISSION complete level={} stars={} planets={} seconds={} kills={} gold={} silver={} bronze={}", completed, stars,
			run.GetPlanets(), result.seconds, result.players[0].kills, medals[0].gold, medals[0].silver, medals[0].bronze));
		mGame.SendMissionResults();
	}

	uint32_t MissionEnd::MostPlanets() const {
		// The squad flies as far as its smallest ship.
		uint32_t most = ChainRun::MostPlanets(~0u);
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (!player->IsBot()) {
				most = std::min<uint32_t>(most, ChainRun::MostPlanets(player->GetUser()->get_account().unlockFuelTanks));
			}
		}
		return mGame.GetRun().CanFlyOn(most) ? most : 0;
	}

	bool MissionEnd::KeepProgress(uint32_t completed, uint32_t stars) const {
		bool isNew = false;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto& user = player->GetUser();
			const auto lock = user->Lock();
			auto& account = user->get_account();
			account.starLevel = std::max(account.starLevel, stars);
			if (account.chainProgression < completed) {
				isNew = true;
				account.chainProgression = completed;
				player->SetChainProgression(completed);
				mGame.SendLabsPlayerUpdate(player);
			}
			user->Save(); // The DNA found on the way, too
		}
		return isNew;
	}
}
