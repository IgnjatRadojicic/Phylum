
// Include
#include "difficultytuning.h"
#include "instance.h"
#include "directortuning.h"

#include "objectmanager.h"
#include "lua.h"
#include "modifiersystem.h"
#include "castpayment.h"
#include "damageevents.h"
#include "hitreaction.h"
#include "facing.h"
#include "actionevents.h"
#include "arenareward.h"
#include "abilityeventdelivery.h"
#include "passivemodifiers.h"
#include "fightwatch.h"
#include "gamerules.h"
#include "squadoverdrive.h"
#include "herodeploy.h"
#include "herorecall.h"
#include "scripttriggervolumes.h"
#include "serverevent.h"
#include "catalyst.h"
#include "scheduler.h"
#include "config.h"
#include "testenemyring.h"

#include "blaze/component/gamemanagercomponent.h"
#include "blaze/component/messagingcomponent.h"
#include "blaze/component/playgroupscomponent.h"
#include "gamemanager.h"
#include "raknet/server.h"
#include "sporenet/instance.h"
#include "sporenet/user.h"
#include "utils/functions.h"

#include <algorithm>
#include <bit>
#include <iostream>
#include <utility>
#include <sstream>
#include <array>
#include <format>

/*
	eeh... maybe not

	TODO: Rename Game namespace to SporeNet? Same for RakNet?
		Game -> SporeNet
		RakNet -> SporeNet
*/

namespace {
	// Who is near enough to notice a death or a hit. Approximate: 20 m is the distance modifier_arborealmight checks.
	constexpr float nearbyEventRadius = 20.f;

	// The player whose hero it is; a pet is nobody's hero.
	uint8_t HeroOf(const Game::Object& object) {
		return object.IsPlayerControlled() ? Game::MissionStats::PlayerOf(&object) : Game::ArenaTally::nobody;
	}

	// As the client counts the teams, 0 for none.
	uint32_t NumberOf(std::optional<Game::ArenaScore::Team> team) {
		return team ? static_cast<uint32_t>(*team) : 0;
	}

	// How often what the players did goes into their own statistics; who leaves in between loses no more than this.
	constexpr uint64_t statsInterval = 5000;
}

// Game
namespace Game {
	// Instance
	InstancePtr Instance::Create(uint32_t id, LevelPorts::Lease port) {
		return InstancePtr(new Instance(id, std::move(port)));
	}

	Instance::Instance(uint32_t id, LevelPorts::Lease port) :
		mPort(std::move(port)),
		mObjectives([this](const ObjectiveUpdate& update) { SendObjectiveUpdate(update); }, [this](const ObjectiveRecord& added) { SendObjectiveAdd(added); }) {
		mData.id = id;
	}

	Instance::~Instance() {
		Stop();
	}

	bool Instance::Start() {
		// The client of a host who comes back asks for it again, while the others are playing.
		if (HasStarted()) {
			return false;
		}
		// Its level may have been chosen already.
		if (!mServer) {
			CreateWorld();
		}

		if (!mServer->start(Application::GetApp().GetHostAddress(), GetPort())) {
			return false;
		}
		return true;
	}

	bool Instance::HasStarted() const {
		return mServer && mServer->HasStarted();
	}

	void Instance::CreateWorld() {
		mObjectManager = std::make_unique<ObjectManager>(*this);
		mLua = std::make_unique<Lua>(*this);
		if (mPort && mPort->GetIndex() > 0) {
			mLua->SetTracePath(std::format("script-live-{}.txt", mPort->GetIndex() + 1)); // Not mixed with that of the first
		}
		mModifiers = std::make_unique<ModifierSystem>(*this);
		mSquadOverdrive = std::make_unique<SquadOverdrive>(*this);
		mFightWatch = std::make_unique<FightWatch>(*this);
		mEnemySpawner = std::make_unique<EnemySpawner>(*this);
		mEncounters = std::make_unique<LevelEncounters>(*this, *mEnemySpawner);
		mOrbDrops = std::make_unique<OrbDrops>(*this);
		mRewardDrops = std::make_unique<RewardDrops>(*this);
		if (DevCommands::AreEnabled()) {
			mSelfCheck = std::make_unique<SelfCheck>(*this);
		}
		mCrystalEffects = std::make_unique<CrystalEffects>(*this);
		mEnemyDrops = std::make_unique<EnemyDrops>(*this);
		mExperience = std::make_unique<Experience>(*this);
		mMissionEnd = std::make_unique<MissionEnd>(*this);
		mGravityFields = std::make_unique<GravityFields>(*this);
		mHeroRecall = std::make_unique<HeroRecall>(*this);
		mNewcomers = std::make_unique<Newcomers>(*this);
		mTriggerVolumes = std::make_unique<ScriptTriggerVolumes>([this](const sol::main_function& callback, uint32_t volume, uint32_t objectId) {
			mLua->CallCoroutine<void>(nullptr, sol::function(callback), volume, objectId);
		});
		mEventDelivery = std::make_unique<AbilityEventDelivery>(*mLua, *mModifiers);
		mDamageEvents = std::make_unique<DamageEvents>(*mEventDelivery);
		mActionEvents = std::make_unique<ActionEvents>(*mEventDelivery);
		if (!mServer) {
			mServer = std::make_unique<RakNet::Server>(*this);
		}
	}

	void Instance::StartOffline(const SporeNet::UserPtr& user, std::function<void(std::string_view)> observer) {
		mGameStarted = true;
		mServer->ConnectOffline(user, std::move(observer));
	}

	void Instance::Stop() {
		auto peer = mServer ? mServer->stop() : nullptr;
		DestroyWorld();
		mServer.reset();
		if (peer) {
			GameManager::GetPeerCloser().Close(std::move(peer), std::move(*mPort));
		}
		mPort.reset(); // The next level may have it now, or once it is closed
	}

	void Instance::DestroyWorld() {
		if (!mEvents.empty()) {
			auto& scheduler = GetApp().GetScheduler();
			for (uint32_t id : mEvents) {
				scheduler.CancelTask(id);
			}
		}

		mEvents.clear();
		mPendingCreates.clear();
		mEventsAwaitingCreate.clear();
		mAnimationsAwaitingCreate.clear();
		mHeldMoves.clear();
		mObjects.clear();
		for (const auto& [_, player] : mPlayers) {
			player->LeaveWorld();
		}
		mDirectorState = {};
		mHeroesArriveAt.reset();
		mLastingEffects.clear();
		mIsFailed = false;
		mObjectives.Start({}, 0);
		mNewcomers.reset();
		mGravityFields.reset();
		mMissionEnd.reset();
		mExperience.reset();
		mEnemyDrops.reset();
		mCrystalEffects.reset();
		mSelfCheck.reset();
		mRewardDrops.reset();
		mOrbDrops.reset();
		mEncounters.reset();
		mEnemySpawner.reset();
		mSquadOverdrive.reset();
		mFightWatch.reset();
		mDamageEvents.reset();
		mActionEvents.reset();
		mEventDelivery.reset();
		mModifiers.reset(); // Holds tables that belong to Lua
		mTriggerVolumes.reset(); // Holds Lua functions
		// Objects before Lua: a trigger volume's passive ability holds Lua tables and functions,
		// which must let go while the Lua state still exists.
		mObjectManager.reset();
		mLua.reset();

		mMissionStats = {};
		mIsLevelCleared = false;
		mRecentDamage = {};
		mCastPursuit = {};
		mInteractionWalk = {};
		mMarkers.clear();
		mPlayerSpawnpoints.clear();
		mLevel = {};
		mScriptsReady = false;
		mGameStarted = false;
		mLevelLoaded = false;
	}

	float Instance::GetHealthMultiplier() const {
		return DifficultyTuning::Game().GetHealthMultiplier(mChainData.GetLevelIndex(), mChainData.GetStarLevel());
	}

	bool Instance::ChooseLevel(uint32_t index, uint32_t stars) {
		const auto finished = GetSharedProgress();
		const bool isReplay = index != Campaign::tutorial && index <= finished;
		const auto roll = [](size_t count) { return utils::random::get<size_t>(0, count - 1); };
		if (!mChainData.SetLevelByIndex(index, isReplay ? Campaign::Instance().DrawMap(finished, mChainData.GetName(), roll) : std::string())) {
			return false;
		}
		mChainData.SetReplay(isReplay);
		mChainData.SetStarLevel(stars);
		const auto testSeed = Config::GetU32(CONFIG_TEST_LAYOUT_SEED);
		mChainData.SetLayoutSeed(LevelLayout::IsAutomatic(testSeed) ? RollLayout(finished) : testSeed);
		std::cout << "Level " << index << (stars == 0 ? "" : " star " + std::to_string(stars)) << " " << mChainData.GetName() << (isReplay ? ", again" : "") << ", layout seed: " << mChainData.GetLayoutSeed() << std::endl;
		return true;
	}

	uint32_t Instance::RollLayout(uint32_t finished) const {
		if (mChainData.GetLevelIndex() == Campaign::tutorial || finished >= DirectorTuning::HordesOnTheWayAfter) {
			return LevelLayout::RollSeed();
		}
		return LevelLayout::RollSeed([this](uint32_t seed) {
			Level level;
			return level.Load(mChainData.GetDifficultyName(), mChainData.GetName(), seed) && !level.HasHordeOnTheWay();
		});
	}

	uint32_t Instance::GetSharedProgress() const {
		uint32_t shared = Campaign::Instance().GetLast();
		for (const auto id : mRoster.GetUsers()) {
			if (const auto user = mRoster.IsBot(id) ? nullptr : SporeNet::Get().GetUserManager().GetUserById(id)) {
				shared = std::min(shared, user->get_account().chainProgression);
			}
		}
		return shared;
	}

	void Instance::ChooseArena(ArenaTeams teams) {
		mArena = std::make_unique<ArenaMatch>(std::move(teams), [](size_t count) { return utils::random::get<size_t>(0, count - 1); });
		// Its difficulty is that of the first level. The heroes' own numbers are what counts.
		mChainData.SetLevelByIndex(1, std::string(mArena->GetLevelName()));
		mChainData.SetLayoutSeed(LevelLayout::RollSeed());
		std::cout << "PvP map " << mArena->GetLevelName() << std::endl;
	}

	void Instance::UpdateArena() {
		std::vector<ArenaScore::Squad> squads;
		for (const auto& [userId, player] : mPlayers) {
			auto& squad = squads.emplace_back();
			squad.team = mArena->GetTeams().GetTeam(userId).value_or(ArenaScore::Team::First);
			for (uint32_t i = 0; i < 3; ++i) {
				if (const auto& hero = player->GetCharacterObject(i)) {
					squad.living += !hero->IsDead();
					squad.health += hero->GetHealth();
					squad.mostHealth += hero->GetMaxHealth();
				}
			}
		}
		const auto coin = utils::random::get(0, 1) == 0 ? ArenaScore::Team::First : ArenaScore::Team::Second;
		const auto event = mArena->UpdateRound(mGameTime, squads, coin);
		if (!event) {
			return;
		}
		mLua->Trace(std::format("ARENA event={} wins={},{}", static_cast<int>(*event), mArena->GetScore().GetWins(ArenaScore::Team::First),
			mArena->GetScore().GetWins(ArenaScore::Team::Second)));
		switch (*event) {
			case ArenaRound::Event::Fight:
				for (const auto& [userId, player] : mPlayers) {
					const auto start = mArena->GetStart(ArenaStarts::Part::Fight, userId);
					if (const auto hero = player->GetDeployedCharacterObject(); start && hero) {
						TeleportObject(hero, start->position);
					}
				}
				break;

			case ArenaRound::Event::Over:
				// The client plays the victory and the defeat by itself (0x41BAC0)
				KeepArenaHeroes();
				break;

			case ArenaRound::Event::NextRound:
				// Ends the world that is being updated here
				AddServerTask([this] {
					FlyOn();
					mServer->SendToArenaLobby();
				});
				break;

			case ArenaRound::Event::ShowResults:
				PayArena();
				mServer->SendToArenaResults();
				break;
		}
	}

	void Instance::KeepArenaHeroes() {
		const auto share = [](float left, float most) { return most > 0 ? std::clamp(left / most, 0.f, 1.f) : 0.f; };
		for (const auto& [_, player] : mPlayers) {
			ArenaTally::Round round;
			for (uint32_t i = 0; i < round.heroes.size(); ++i) {
				if (const auto& hero = player->GetCharacterObject(i)) {
					round.heroes[i] = hero->GetAssetId();
					round.health[i] = share(hero->GetHealth(), hero->GetMaxHealth());
					round.power[i] = share(hero->GetMana(), hero->GetMaxMana());
					// The client counts the living from these, and then plays the victory or the defeat (0x9C23F0)
					player->SyncCharacterData(i);
				}
			}
			mArena->GetTally().KeepHeroes(player->GetId(), round);
		}
		mArena->GetTally().EndRound();
	}

	void Instance::PayArena() {
		for (const auto& [userId, player] : mPlayers) {
			if (player->IsBot()) {
				continue;
			}
			const auto& user = player->GetUser();
			const auto lock = user->Lock();
			auto& account = user->get_account();
			const bool hasWon = mArena->GetTeams().GetTeam(userId) == mArena->GetScore().GetWinner();
			const auto usual = ArenaReward::DNA(account.level, hasWon, mArena->GetTeams().GetSize(), mArena->GetTimeFought());
			const auto dna = static_cast<uint32_t>(std::lround(static_cast<float>(usual) * GameRules::Get().pvpDna));
			account.dna += dna;
			mArena->GetTally().Earned(player->GetId(), dna);
			mLua->Trace(std::format("ARENA pays player={} dna={}", player->GetId(), dna));
			user->Save();
		}
	}

	RakNet::ArenaResults Instance::DescribeArena() const {
		RakNet::ArenaResults results;
		if (!mArena) {
			return results;
		}
		results.players = mArena->GetTally().GetPlayers();
		results.dna = mArena->GetTally().GetDNA();
		results.winner = NumberOf(mArena->GetScore().GetLastWinner());
		results.matchWinner = NumberOf(mArena->GetScore().GetWinner());
		results.seconds = static_cast<uint32_t>(mArena->GetTimeFought() / 1000);
		results.wins = { mArena->GetScore().GetWins(ArenaScore::Team::First), mArena->GetScore().GetWins(ArenaScore::Team::Second) };
		return results;
	}

	Blaze::GameType Instance::GetGameType() const {
		if (mArena) {
			return Blaze::GameType::Arena;
		}
		return IsTutorial() ? Blaze::GameType::Tutorial : Blaze::GameType::Chain;
	}

	void Instance::FlyOn() {
		DestroyWorld();
		CreateWorld();
		mChainData.ClearResult();
		LoadLevel();
	}

	bool Instance::LoadLevel() {
		if (mLevelLoaded) {
			return true;
		}

		const std::string levelName = mArena ? std::string(mArena->GetLevelName()) : mChainData.GetName();
		const auto loadStart = utils::get_milliseconds();

		mLevelLoaded = mLevel.Load(mChainData.GetDifficultyName(), levelName, mChainData.GetLayoutSeed());
		if (mLevelLoaded) {
			mNavigation.Load(levelName);
			mGeometry.Load(levelName);

			if (mArena) {
				mArena->ReadStarts(mLevel);
				return true;
			}

			mEnemySpawner->Load(mLevel, mChainData);
			mEnemySpawner->Describe(mChainData);

			Markerset markerset;
			if (mLevel.GetMarkerset(levelName + "_design.Markerset", markerset)) {
				const auto& markers = markerset.GetMarkersByType(utils::hash_id("CameraSpawnPoint.Noun"));
				for (const auto& marker : markers) {
					mPlayerSpawnpoints.push_back(marker->GetPosition());
				}
			}

			// Check design_spawners
			if (mPlayerSpawnpoints.empty()) {
				if (mLevel.GetMarkerset(levelName + "_design_spawners.Markerset", markerset)) {
					const auto& markers = markerset.GetMarkersByType(utils::hash_id("CameraSpawnPoint.Noun"));
					for (const auto& marker : markers) {
						mPlayerSpawnpoints.push_back(marker->GetPosition());
					}
				}
			}

			glm::vec3 start {};
			std::istringstream startAt(Config::Get(CONFIG_TEST_START_AT));
			if (startAt >> start.x >> start.y >> start.z) {
				std::ranges::fill(mPlayerSpawnpoints, mNavigation.Closest(start));
			}
			// On the thread that talks to everybody's game, so this long nobody else gets an answer
			std::cout << "Loading the level's data took " << (utils::get_milliseconds() - loadStart) << " ms." << std::endl;
		}

		return mLevelLoaded;
	}

	MarkerPtr Instance::GetMarker(uint32_t id) const {
		auto it = mMarkers.find(id);
		return (it != mMarkers.end()) ? it->second : nullptr;
	}

	PlayerPtr Instance::GetPlayer(int64_t id) const {
		auto it = mPlayers.find(id);
		return (it != mPlayers.end()) ? it->second : nullptr;
	}

	PlayerPtr Instance::GetPlayerByIndex(uint8_t index) const {
		for (const auto& [_, player] : mPlayers) {
			if (player->GetId() == index) {
				return player;
			}
		}
		return nullptr;
	}

	PlayerPtr Instance::AddPlayer(const SporeNet::UserPtr& user, uint8_t index) {
		if (!user) {
			return nullptr;
		}

		auto it = mPlayers.try_emplace(user->get_id());
		if (it.second) {
			it.first->second = std::make_shared<Player>(*this, user, index);
			if (mArena) {
				const auto team = mArena->GetTeams().GetTeam(user->get_id()).value_or(ArenaScore::Team::First);
				mArena->GetTally().Introduce(index, static_cast<uint64_t>(user->get_id()), user->get_account().avatarId, static_cast<uint8_t>(team));
			}
			if (Config::GetBool(ConfigKey::CONFIG_TEST_FULL_OVERDRIVE)) {
				it.first->second->UnlockOverdrive();
			}
		}

		return it.first->second;
	}

	void Instance::RemovePlayer(int64_t id) {
		mPlayers.erase(id);
	}

	void Instance::SetBot(const PlayerPtr& player, std::optional<BotBrain::Skill> skill) {
		const auto userId = player->GetUser()->get_id();
		mBots.erase(userId);
		if (skill) {
			mBots.emplace(userId, Bot(*this, player, *skill));
		}
	}

	const std::map<int64_t, PlayerPtr>& Instance::GetPlayers() const {
		return mPlayers;
	}

	uint32_t Instance::GetId() const {
		return mData.id;
	}

	uint64_t Instance::GetTime() const {
		return mGameTime;
	}

	uint64_t Instance::GetTimeElapsed() const {
		return mArena ? mArena->GetClock(utils::get_milliseconds()) : GetCompletionTime();
	}

	uint64_t Instance::GetCompletionTime() const {
		return mLevelStartTime == 0 ? 0 : mLevelEndTime.value_or(utils::get_milliseconds()) - mLevelStartTime;
	}

	void Instance::StopLevelClock() {
		mLevelEndTime = utils::get_milliseconds();
	}

	uint64_t Instance::GetLevelTime() const {
		return utils::get_milliseconds() - mLevelStartTime;
	}

	ChainRun& Instance::GetRun() {
		return mRun;
	}

	ObjectManager& Instance::GetObjectManager() {
		return *mObjectManager;
	}

	const ObjectManager& Instance::GetObjectManager() const {
		return *mObjectManager;
	}

	ModifierSystem& Instance::GetModifiers() {
		return *mModifiers;
	}

	const ModifierSystem& Instance::GetModifiers() const {
		return *mModifiers;
	}

	SquadOverdrive& Instance::GetSquadOverdrive() {
		return *mSquadOverdrive;
	}

	bool Instance::IsHordeActive() const {
		return mEncounters->IsHordeActive();
	}

	ScriptTriggerVolumes* Instance::GetTriggerVolumes() {
		return mTriggerVolumes.get();
	}

	void Instance::ReportDamage(const DamageReport& hit) {
		mRecentDamage.Record(hit.victim, hit.amount, mGameTime);
		AngerVictim(hit.victim, hit.attacker, hit.amount);
		ShowHitReaction(hit);
		if (const auto victim = mObjectManager->Get(hit.victim)) {
			const auto attacker = mObjectManager->Get(hit.attacker);
			mMissionStats.Damaged(attacker.get(), *victim, hit.amount);
			if (mArena) {
				mArena->GetTally().Damaged(MissionStats::PlayerOf(attacker.get()), HeroOf(*victim), attacker && attacker->GetTeam() != victim->GetTeam(), hit.amount);
			}
		}
		mObjectives.Send({ ObjectiveEventType::Damage, { 0, double(hit.victim), double(hit.attacker), hit.amount, double(hit.descriptors) } });
		if (mDamageEvents) {
			mDamageEvents->Report(hit);
		}
		ReportNearbyDamage(hit);
	}

	void Instance::ReportNearbyDamage(const DamageReport& hit) {
		const auto victim = mObjectManager->Get(hit.victim);
		if (!mActionEvents || !victim || hit.attacker == 0 || hit.amount <= 0.f) {
			return;
		}

		std::vector<uint32_t> witnesses;
		for (const auto& nearby : mObjectManager->GetObjectsInRadius(BoundingSphere(victim->GetPosition(), nearbyEventRadius), {})) {
			witnesses.push_back(nearby->GetId());
		}
		mActionEvents->NearbyDamage(hit.victim, hit.attacker, witnesses);
	}

	void Instance::ReportHeal(uint32_t target, uint32_t healer, float amount) {
		if (const auto healed = mObjectManager->Get(target)) {
			const auto source = mObjectManager->Get(healer);
			mMissionStats.Healed(source.get(), *healed, amount);
			if (mArena) {
				mArena->GetTally().Healed(MissionStats::PlayerOf(source.get()), HeroOf(*healed), amount);
			}
		}
	}

	void Instance::ReportFoundDNA(const Player& player, uint32_t amount) {
		mMissionStats.FoundDNA(player.GetId(), amount);
	}

	void Instance::KeepPlayerStats() {
		mStatsKeptAt = mGameTime;
		if (mArena) {
			return; // These are the campaign's. What a PvP match adds to a profile is not counted yet
		}
		const auto seconds = static_cast<uint32_t>(GetLevelTime() / 1000);
		for (const auto& [_, player] : mPlayers) {
			const auto deeds = mMissionStats.Take(player->GetId(), seconds);
			const auto lock = player->GetUser()->Lock();
			player->GetUser()->get_stats().Add(deeds);
		}
	}

	void Instance::ReportObjectiveDeath(const Object& victim) {
		const auto killer = mObjectManager->Get(victim.GetLastHit().attacker);
		if (mArena) {
			mArena->GetTally().Killed(MissionStats::PlayerOf(killer.get()), HeroOf(victim));
		}
		mObjectives.Send({ ObjectiveEventType::Death,
			{ 0, double(victim.GetId()), killer ? double(killer->GetId()) : 0, double(MissionStats::PlayerOf(killer.get())) } });
		if (!mArena && !mIsLevelCleared && mEnemySpawner->GetKillShare() >= 1.f) {
			mIsLevelCleared = true;
			mObjectives.Send({ ObjectiveEventType::FullClear });
		}
	}

	void Instance::AngerVictim(uint32_t victimId, uint32_t attackerId, float amount) const {
		const auto victim = mObjectManager->Get(victimId);
		auto attacker = mObjectManager->Get(attackerId);
		if (attacker && attacker->GetAggroDelegate()) {
			attacker = mObjectManager->Get(attacker->GetAggroDelegate());
		}
		if (victim && attacker && victim->GetAI()) {
			victim->GetAI()->TookDamageFrom(*attacker, amount);
		}
	}

	void Instance::ReportDodge(uint32_t victim, uint32_t attacker) {
		AngerVictim(victim, attacker, 0);
		if (mDamageEvents) {
			mDamageEvents->ReportDodge(victim, attacker);
		}
	}

	void Instance::ReportUsedAbility(uint32_t agent, uint32_t descriptors) {
		if (mActionEvents) {
			mActionEvents->UsedAbility(agent, descriptors);
		}
	}

	void Instance::ReportCastStarted(uint32_t agent, const Ability& ability) {
		ReportUsedAbility(agent, static_cast<uint32_t>(ability.GetDescriptors()));

		// The client raises StartedNewAction right after UsedAbility, for an ability that needs its
		// agent (0x9e1540: byte +0x5a, raise at 0x9e15e6). It goes out before the script runs, so the
		// new cast never hears its own: Sleeping Cloud's channel answers false to every one, and
		// would end at once (the game's channel works, so the client's new cast does not hear it).
		if (ability.RequiresAgent() && mActionEvents) {
			mActionEvents->StartedNewAction(agent);
		}
	}

	void Instance::ShowBotsAttack(const Object& attacker, const ObjectPtr& target, const glm::vec3& place, const Ability& ability, int32_t rank) {
		if (mBots.empty()) {
			return;
		}
		const auto hold = ability.GetHoldTime(attacker.GetId(), rank);
		if (!hold) {
			return; // Nobody can tell when it lands
		}
		for (auto& [_, bot] : mBots) {
			bot.Warn(attacker, target, place, mGameTime + *hold);
		}
	}

	ActionEvents* Instance::GetActionEvents() {
		return mActionEvents.get();
	}

	void Instance::SendAbilityEvent(uint32_t agent, const AbilityEvent& event) {
		if (mEventDelivery && agent != 0) {
			mEventDelivery->SendEvent(agent, event);
		}
	}

	float Instance::GetRecentDamage(uint32_t victim, float cap, float seconds) const {
		const auto window = static_cast<uint64_t>(std::max(seconds, 0.f) * 1000.f);
		return mRecentDamage.Total(victim, mGameTime > window ? mGameTime - window : 0, cap);
	}

	Lua& Instance::GetLua() {
		return *mLua;
	}

	const Lua& Instance::GetLua() const {
		return *mLua;
	}
	
	void Instance::AddServerTask(std::function<void(void)> task) {
		mServer->add_task(std::move(task));
	}

	void Instance::AddClientTask(uint8_t id, RakNet::PacketID packet) {
		mServer->add_client_task(id, packet);
	}

	void Instance::OnObjectCreate(const ObjectPtr& object) {
		//
	}

	void Instance::OnObjectDestroy(const ObjectPtr& object) {
		//
	}

	void Instance::OnObjectDeath(const ObjectPtr& object) {
		if (!object) {
			return;
		}

		// Before the dead one's modifiers end, since they hear it too (modifier_gravityorb_passive).
		if (mActionEvents) {
			std::vector<DeathWitness> witnesses;
			for (const auto& nearby : mObjectManager->GetObjectsInRadius(BoundingSphere(object->GetPosition(), nearbyEventRadius), {})) {
				witnesses.push_back({ nearby->GetId(), glm::distance(nearby->GetPosition(), object->GetPosition()) });
			}
			mActionEvents->NearbyDeath(object->GetId(), witnesses);
		}

		mLua->Trace(std::format("DEATH object={}", object->GetId()));
		mMissionStats.Killed(mObjectManager->Get(object->GetLastHit().attacker).get(), *object); // Before the level can end by it
		mModifiers->OnAgentDeath(object->GetId());
		if (object->IsPlayerControlled()) {
			mSquadOverdrive->HeroGone(object->GetPlayer());
			mOrbDrops->HeroDied();
			if (const auto& player = object->GetPlayer()) {
				player->EndSwapWait();
			}
			if (!IsAnyHeroAlive()) {
				FailMission();
			}
		} else {
			mSquadOverdrive->EnemyDied(*object);
			mOrbDrops->EnemyDied(*object);
			mEnemyDrops->EnemyDied(object);
			mExperience->EnemyDied(*object);
		}
		ReportObjectiveDeath(*object);
		mEncounters->ObjectDied(*object);

		SendObjectGfxState(object, utils::hash_id("dead"));

		const auto& noun = object->GetNoun();
		if (noun) {
			// What else is destroyed says so in its own death script (nPhysics.RemovePhysicsForObject).
			if (noun->IsCreature()) {
				object->SetHasCollision(false);
			}

			// The behavior of a dead creature shows its death itself (AI::LieDead).
			if (!object->GetAI() || !noun->IsCreature()) {
				ShowDeath(object);
			}
		}
	}

	std::vector<LevelTrigger::Visitor> Instance::GetHeroVisitors() const {
		std::vector<LevelTrigger::Visitor> visitors;
		for (const auto& [_, player] : mPlayers) {
			if (const auto hero = player->GetDeployedCharacterObject(); hero && !hero->IsDead()) {
				visitors.push_back({ player->GetId(), hero->GetId(), hero->GetPosition(), hero->GetBodyRadius() });
			}
		}
		return visitors;
	}

	LevelEncounters& Instance::GetEncounters() {
		return *mEncounters;
	}

	EnemySpawner& Instance::GetEnemySpawner() {
		return *mEnemySpawner;
	}

	const EnemySpawner& Instance::GetEnemySpawner() const {
		return *mEnemySpawner;
	}

	OrbDrops& Instance::GetOrbDrops() {
		return *mOrbDrops;
	}

	bool Instance::IsAnyHeroAlive() const {
		return std::ranges::any_of(mPlayers, [](const auto& entry) { return !entry.second->IsBot() && entry.second->HasLivingHero(); });
	}

	// The client shows its game over screen, whose button goes back to the ship.
	void Instance::FailMission() {
		if (mArena || mMissionEnd->IsWon()) { // A PvP round has its own end
			return;
		}
		if (mEncounters->IsBossDead()) {
			mMissionEnd->ReturnFallen();
			return;
		}
		mLua->Trace("MISSION failed");
		KeepPlayerStats();
		for (const auto& [_, player] : mPlayers) {
			player->GetUser()->Save();
		}
		mIsFailed = true;
		ForgetAbsentPlayers();
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendChainGame(client, 1);
		}
	}

	void Instance::ShowDeath(const ObjectPtr& object) {
		const auto& animation = object->GetNoun() ? object->GetNoun()->GetCharacterAnimation() : nullptr;
		if (!animation) {
			return;
		}

		auto [state, _] = animation->GetAnimationData(DeathAnimationFor(object->GetLastHit()));
		if (state == 0) {
			std::tie(state, std::ignore) = animation->GetAnimationData(CharacterAnimationType::Death);
		}
		if (state != 0) {
			SendAnimationState(object, state);
		}
	}

	void Instance::ShowHitReaction(const DamageReport& hit) {
		const auto victim = mObjectManager->Get(hit.victim);
		if (hit.amount <= 0 || (hit.descriptors & static_cast<uint32_t>(Descriptors::HitReactNone))) {
			return;
		}
		if (!victim || victim->GetHealth() <= 0 || victim->GetMaxHealth() <= 0 || !victim->IsCreature()) {
			return;
		}

		auto direction = victim->GetLastHit().direction;
		const auto attacker = mObjectManager->Get(hit.attacker);
		if (attacker && glm::dot(direction, direction) <= 0.f) {
			direction = victim->GetPosition() - attacker->GetPosition();
		}

		mLua->Trace(std::format("HIT object={} by={} took={:.1f} of={:.0f}", hit.victim, hit.attacker, hit.amount, victim->GetMaxHealth()));
		if (victim->GetAttributeValue(AttributeType::GetHitAnimDisabled) > 0) {
			return;
		}
		const auto facing = victim->GetOrientation() * glm::vec3(0, 1, 0);
		SendAnimationState(victim, HitReaction(facing, direction, hit.amount / victim->GetMaxHealth()), true);
	}

	void Instance::OnPartyStart() {
		std::cout << "Party start, players: " << mPlayers.size() << std::endl;

		// Done here rather than at start, because this blocks the thread that talks to the
		// client and should not happen while the client is loading the level.
		if (!mScriptsReady) {
			const auto setupStart = utils::get_milliseconds();
			mLua->Initialize();
			const auto preloadStart = utils::get_milliseconds();
			mLua->PreloadAbilities();
			std::cout << "Script setup took " << (preloadStart - setupStart) << " ms, loading abilities took "
				<< (utils::get_milliseconds() - preloadStart) << " ms." << std::endl;
			mScriptsReady = true;
		}

		mGameStarted = LoadLevel();
		mLevelStartTime = utils::get_milliseconds();

		if (mGameStarted) {
			std::string levelName = mChainData.GetName().data();

			CreateLevelObjects();
			mOrbDrops->Place(mLevel);
			if (mArena) {
				mArena->BeginRound(utils::get_milliseconds());
			} else {
				mEnemySpawner->SpawnPlaced(mLevel);
				mEncounters->Load(mLevel);
				StartObjectives();
				for (const auto& [_, player] : mPlayers) {
					SpawnTestEnemies(player);
				}
			}
		}

		// mLua->LoadFile("data/serverdata/lua/player_start.lua");

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectivesInitForLevel(client);
		}

		for (const auto& [_, player] : mPlayers) {
			// Before they are created, which starts the passive of a hero in the world: a parked Sage grew
			// saplings that followed it, and a parked Char's passive kept hitting the mob beside the spawn.
			for (uint32_t i = 0; i < 3; ++i) {
				if (const auto& hero = player->GetCharacterObject(i)) {
					hero->SetInSquadReserve(!mArena || i != player->GetCurrentDeckIndex());
				}
			}
			PlaceAtStart(*player);
		}

		// Create all existing objects, oldest first. From a copy: creating one starts its passive, which
		// may spawn more (a drone), and those are sent on their own.
		const auto& active = mObjectManager->GetActiveObjects();
		std::vector<ObjectPtr> existing(active.begin(), active.end());
		std::ranges::sort(existing, {}, &Object::GetId);
		for (const auto& object : existing) {
			SendObjectCreate(object);
			const auto& at = object->GetPosition();
			mLua->Trace(std::format("SPAWN object={} noun={} at={:.1f},{:.1f},{:.1f}", object->GetId(),
				object->GetNoun() ? object->GetNoun()->GetName() : "-", at.x, at.y, at.z));
			TraceFootprint(object);
		}

		// Force send character objects so the client can find them when swapping.
		for (const auto& [_, player] : mPlayers) {
			for (uint32_t i = 0; i < 3; ++i) {
				const auto& characterObject = player->GetCharacterObject(i);
				if (!characterObject) {
					continue;
				}

				// Only the deployed hero is in the world; the others wait hidden until a swap brings them
				// in (Darkspin does the same). Shown, they stood at the spawn with name labels and could
				// be clicked as a cast's target.
				characterObject->SetInSquadReserve(!mArena || i != player->GetCurrentDeckIndex());

				characterObject->SetAttributeValue(AttributeType::InvisibleToSecurityTeleporters, 1);

				SendObjectUpdate(characterObject);
			}
		}

		if (!mArena) {
			// In films of the original the level is seen for a moment before the heroes beam in.
			constexpr uint64_t beforeHeroes = 2000;
			mHeroesArriveAt = utils::get_milliseconds() + beforeHeroes; // Loading took a while, so not from mGameTime
		}
	}

	void Instance::BringInHeroes() {
		mHeroesArriveAt.reset();
		for (const auto& [_, player] : mPlayers) {
			if (const auto hero = player->GetDeployedCharacterObject(); hero && hero->IsInSquadReserve()) {
				SwapCharacter(player, 0); // The films begin each level with the squad's first hero
			}
		}
	}

	void Instance::OnPlayerLeft(int64_t id) {
		const auto player = GetPlayer(id);
		if (!player) {
			// One who was away, and does not want to come back.
			if (const auto absent = GetAbsentPlayer(id); absent && !mRoster.Has(id)) {
				absent->GetUser()->SetKeptGame(0);
				mAbsentPlayers.Forget(id);
				mServer->Dismiss(id);
			}
			if (mArena) {
				GiveUpWithout(id); // Gone before they came
			}
			return;
		}
		mLua->Trace(std::format("LEFT player={}", player->GetId()));

		mSquadOverdrive->HeroGone(player);
		for (uint32_t i = 0; i < 3; ++i) {
			const auto hero = player->GetCharacterObject(i);
			if (!hero) {
				continue;
			}
			CancelAction(player, hero);
			EndSummons(*hero);
			GetModifiers().EndAll(hero->GetId());
			hero->MarkForDeletion();
		}
		player->LeaveWorld();
		mBots.erase(id);
		mPlayers.erase(id);
		if (mArena) {
			GiveUpWithout(id);
		}
		mServer->OnPlayerLeft(player);

		if (mGameStarted && !mPlayers.empty() && !IsAnyHeroAlive()) {
			FailMission();
		}
	}

	void Instance::GiveUpWithout(int64_t id) {
		const auto team = mArena->GetTeams().GetTeam(id);
		// Those on their way to the match count too.
		const auto isMate = [&](int64_t other) { return other != id && mArena->GetTeams().GetTeam(other) == team; };
		if (team && std::ranges::none_of(mRoster.GetUsers(), isMate)) {
			mArena->GiveUp(*team);
			mLua->Trace(std::format("ARENA given up by team={}", static_cast<int>(*team)));
		}
	}

	void Instance::OnConnectionLost(int64_t id) {
		const auto player = GetPlayer(id);
		// Nobody's place is kept in a PvP match: the others would fight on against fewer.
		const bool isLevelRunning = mGameStarted && !mArena && !mIsFailed && !mMissionEnd->IsWon();
		if (player && isLevelRunning && mPlayers.size() > 1 && player->HasLivingHero()) {
			mAbsentPlayers.Keep(player);
			mRoster.SetAway(id, true);
			player->GetUser()->SetKeptGame(GetId());
			mLua->Trace(std::format("AWAY player={}", player->GetId()));
		} else if (!GetAbsentPlayer(id)) {
			mRoster.Leave(id);
		}
		OnPlayerLeft(id);
		if (player && mGameStarted) {
			TellOthers(id, ClientEventID::AllyDisconnected);
		}
	}

	void Instance::TellOthers(int64_t id, ClientEventID message) {
		ClientEvent event;
		event.SetEventId(message);
		for (const auto& [userId, player] : mPlayers) {
			if (userId != id) {
				SendServerEvent(player, event);
			}
		}
	}

	PlayerPtr Instance::GetAbsentPlayer(int64_t id) const {
		return mAbsentPlayers.Get(id);
	}

	void Instance::BringBack(const RakNet::ClientPtr& client) {
		const auto player = client->GetPlayer();
		const auto userId = client->GetUser()->get_id();
		mPlayers.insert_or_assign(userId, player);
		const auto deployed = mAbsentPlayers.Restore(userId);
		mAbsentPlayers.Forget(userId);
		mRoster.SetAway(userId, false);
		client->GetUser()->SetKeptGame(0);
		mLua->Trace(std::format("BACK player={}", player->GetId()));

		// The others forgot this player when the connection broke.
		player->Describe();
		SendLabsPlayerUpdate(player);
		for (const auto& [_, other] : mPlayers) {
			if (other != player) {
				mServer->DescribePlayer(client, other);
			}
		}
		ShowWorld(client);

		for (uint32_t i = 0; i < 3; ++i) {
			if (const auto& hero = player->GetCharacterObject(i)) {
				hero->SetInSquadReserve(i != deployed);
				hero->SetAttributeValue(AttributeType::InvisibleToSecurityTeleporters, 1);
			}
		}
		PlaceBesideFriend(*player);
		player->SwapCharacter(deployed);
		for (uint32_t i = 0; i < 3; ++i) {
			SendObjectUpdate(player->GetCharacterObject(i));
		}
		SwapCharacter(player, deployed);
		TellOthers(userId, ClientEventID::AllyReconnected);
		Blaze::PlaygroupsComponent::ComeBack(userId, GetId());
	}

	// What the others have been told bit by bit, for one client at once.
	void Instance::ShowWorld(const RakNet::ClientPtr& client) {
		mServer->SendObjectivesInitForLevel(client);

		std::vector<ObjectPtr> objects;
		for (const auto& object : mObjectManager->GetActiveObjects()) {
			// Not a shot in the air: the client ends a flight that it did not see begin at 0,0,0 (see SendFlight).
			if ((object->GetFlags() & Object::Created) && !object->IsMarkedForDeletion() && !object->IsProjectile()) {
				objects.push_back(object);
			}
		}
		std::ranges::sort(objects, {}, &Object::GetId);
		for (const auto& object : objects) {
			mServer->SendObjectCreate(client, object, Extent::Everything);
			if (object->HasCombatantData()) {
				mServer->SendCombatantDataUpdate(client, object, *object->GetCombatantData());
			}
			if (object->HasAttributeData()) {
				mServer->SendAttributeDataUpdate(client, object, *object->GetAttributeData(), Extent::Everything);
			}
			if (object->HasLootData()) {
				mServer->SendLootDataUpdate(client, object, *object->GetLootData());
			}
			if (object->HasInteractableData()) {
				mServer->SendInteractableDataUpdate(client, object, *object->GetInteractableData());
			}
			if (object->HasAgentBlackboardData()) {
				mServer->SendAgentBlackboardUpdate(client, object, *object->GetAgentBlackboardData());
			}
			if (object->HasLocomotionData() && !object->FliesByItself()) {
				mServer->SendLocomotionMove(client, object, *object->GetLocomotionData());
			}
		}
		// After all objects, since a modifier can name another than its own.
		for (const auto& object : objects) {
			for (const auto id : GetModifiers().GetManager().GetAll(object->GetId())) {
				if (const auto* modifier = GetModifiers().GetManager().Get(id); modifier && !modifier->markedForDelete) {
					mServer->SendModifierCreated(client, object, *modifier);
				}
			}
		}
		std::erase_if(mLastingEffects, [this](const auto& entry) { return !mObjectManager->Get(entry.first.first); });
		for (const auto& [_, effect] : mLastingEffects) {
			mServer->SendServerEvent(client, effect);
		}
		for (const auto& [_, player] : mPlayers) {
			if (player != client->GetPlayer()) {
				mServer->SendPlayerCharacterDeploy(client, player, player->GetCurrentDeckIndex());
			}
		}
		mServer->SendDirectorState(client, mDirectorState);
	}

	void Instance::PlaceBesideFriend(const Player& player) {
		constexpr float besideFriend = 3.f;
		for (const auto& [_, other] : mPlayers) {
			const auto friendly = other->GetDeployedCharacterObject();
			if (other.get() == &player || !friendly || friendly->IsDead()) {
				continue;
			}
			for (uint32_t i = 0; i < 3; ++i) {
				if (const auto& hero = player.GetCharacterObject(i)) {
					hero->SetPosition(mNavigation.ClosestReachable({ friendly->GetPosition(), hero->GetWalkingRadius() },
						friendly->GetPosition() + friendly->GetOrientation() * glm::vec3(besideFriend, 0, 0)));
				}
			}
			return;
		}
		PlaceAtStart(player);
	}

	void Instance::ForgetAbsentPlayers() {
		for (const auto userId : mAbsentPlayers.GetUsers()) {
			mAbsentPlayers.Forget(userId);
			mRoster.Leave(userId);
			mServer->Dismiss(userId);
			Blaze::GameManagerComponent::SendHome(userId, GetId());
		}
	}

	void Instance::PlaceAtStart(const Player& player) {
		if (mArena) {
			const auto start = mArena->GetStart(ArenaStarts::Part::Waiting, player.GetUser()->get_id());
			for (uint32_t i = 0; start && i < 3; ++i) {
				if (const auto& hero = player.GetCharacterObject(i)) {
					hero->SetPosition(start->position);
				}
			}
			return;
		}
		if (mPlayerSpawnpoints.empty()) {
			return;
		}
		// The tutorial has one for everybody. Without one a hero stood at 0, 0, 0, and its first step led
		// to the nearest ground, halfway through the level.
		const auto& start = mPlayerSpawnpoints[player.GetId() % mPlayerSpawnpoints.size()];
		for (uint32_t i = 0; i < 3; ++i) {
			if (const auto& hero = player.GetCharacterObject(i)) {
				hero->SetPosition(start);
			}
		}
	}

	void Instance::StartObjectives() {
		auto names = mLevel.GetObjectives();
		std::erase_if(names, [this](const std::string& name) { return !HasWhatItNeeds(name); });
		names = Objectives::Choose(std::move(names), [](size_t count) { return utils::random::get<size_t>(0, count - 1); });
		const auto time = mLua->GetObjectiveScripts().Get({ Objectives::timeObjective });
		mObjectives.Start(mLua->GetObjectiveScripts().Get(names), std::bit_width(mRoster.GetPlaces()), time.empty() ? std::nullopt : std::optional(time.front()));
		for (const auto& name : names) {
			mLua->Trace("OBJECTIVE " + name);
		}
	}

	// Darkspin's rule: no goal about obelisks where there are none. Nor about things to break.
	bool Instance::HasWhatItNeeds(const std::string& objective) const {
		if (objective == "TouchAllObelisks") {
			return mObjectManager->CountInteractables(utils::hash_id("InteractWithObelisk")) > 0;
		}
		if (objective == "DontUseHealthObelisks") {
			return mObjectManager->CountInteractables(utils::hash_id("InteractHealthObelisk")) > 0;
		}
		return objective != "DestroyAllDestructables" || mObjectManager->CountOfType(NpcType::Destructible) > 0;
	}

	void Instance::SendObjectiveAdd(const ObjectiveRecord& added) const {
		mLua->Trace(std::format("OBJECTIVE added id={:#010x} at={}", added.id, GetCompletionTime() / 1000));
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectiveAdd(client, added);
		}
	}

	void Instance::SendObjectiveUpdate(const ObjectiveUpdate& update) const {
		mLua->Trace(std::format("OBJECTIVE id={:#010x} player={} medal={} numbers={},{},{}", update.id, update.player,
			static_cast<int>(update.medal), update.numbers[0], update.numbers[1], update.numbers[2]));
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectiveUpdate(client, update);
		}
	}

	uint32_t Instance::AddTask(uint32_t delay, std::function<void(uint32_t)> task) {
		auto id = GetApp().GetScheduler().AddTask(delay, std::move(task));
		mEvents.insert(id);
		return id;
	}

	void Instance::CancelTask(uint32_t id) {
		GetApp().GetScheduler().CancelTask(id);
		mEvents.erase(id);
	}

	bool Instance::ServerUpdate() const {
		return (utils::get_milliseconds() - mGameTime) >= 10;
	}

	bool Instance::Update() {
		// It is safe to send packets in this function.
		auto newGameTime = utils::get_milliseconds();

		if (auto delta = (newGameTime - mGameTimeLua); delta >= 1) {
			mGameTimeLua = newGameTime;
			mLua->Update();
			SendPendingCreates();
		}

		if (auto delta = (newGameTime - mGameTime); delta >= 50) {
			mGameTime = newGameTime;
			mModifiers->Update();
			mHeroRecall->Update();
			SendPendingCreates();
			if (mGameStarted && mArena) {
				UpdateArena();
			}
			if (mHeroesArriveAt && mGameTime >= *mHeroesArriveAt) {
				BringInHeroes();
			}
			if (mGameStarted && !mMissionEnd->HasEnded()) {
				mEncounters->Update();
				mObjectives.Update();
				mEnemySpawner->Update();
				mEnemyDrops->Update();
				mOrbDrops->Update();
				mRewardDrops->Update();
				SendPendingCreates();
				if (mGameTime - mStatsKeptAt >= statsInterval) {
					KeepPlayerStats();
				}
			}
			mGravityFields->Update();
			mNewcomers->Update();
			if (mGameStarted) {
				for (auto& [_, bot] : mBots) {
					bot.Update(mGameTime);
				}
			}
			UpdateInteractionWalks();
			mObjectManager->Update(delta / 1000.f); // Maybe send update time so we can compensate for lag?
			mFightWatch->Update(mPlayers);
			for (const auto& [_, player] : mPlayers) {
				mSquadOverdrive->Update(player, delta / 1000.f);
				SendLabsPlayerUpdate(player);
			}

			mMissionEnd->Update();
			if (mSelfCheck && mGameStarted) {
				mSelfCheck->Update();
			}

			return true;
		}

		return false;
	}

	void Instance::CreateLevelObjects() {
		const auto& nouns = NounDatabase::Instance();
		for (const auto& marker : mLevel.GetMarkers()) {
			mMarkers[marker->GetId()] = marker;

			const auto noun = nouns.Get(marker->GetNoun());
			if (!noun) {
				continue;
			}
			switch (noun->GetType()) {
				case NounType::DestructibleOrnament:
				case NounType::Door:
				case NounType::Interactable:
				case NounType::BossPortal: // Where 6-4's boss builds its portals: its script asks for these by type
					mObjectManager->Create(marker);
					break;

				case NounType::Trigger:
					// The teleporters between the islands work by their own passive.
					if (PassiveModifiers::NamedBy(*noun) != 0) {
						mObjectManager->Create(marker);
					}
					break;

				default:
					break;
			}
		}
	}

	void Instance::UpdateObstacle(const Object& object) {
		const auto& noun = object.GetNoun();
		if (!noun || !noun->BlocksWalking()) {
			return;
		}
		if (!object.HasCollision()) {
			mNavigation.RemoveObstacle(object.GetId());
			return;
		}
		const auto& box = noun->GetBoundingBox();
		const auto forward = object.GetOrientation() * glm::vec3(1, 0, 0);
		mNavigation.SetObstacle(object.GetId(), {
			object.GetPosition(), box.GetMin() * object.GetScale(), box.GetMax() * object.GetScale(), std::atan2(forward.y, forward.x)
		});
		// Walks under way were planned without it: enemies went on through a horde's fence that had just shut.
		for (const auto& walker : mObjectManager->GetActiveObjects()) {
			if (walker->HasLocomotionData()) {
				walker->GetLocomotionData()->RerouteWalk();
			}
		}
	}

	void Instance::SpawnTestEnemies(const PlayerPtr& player) {
		// A typo such as 1000 would flood the island, so it stays a handful.
		constexpr uint32_t mostTestEnemies = 12;

		const auto count = std::min(Config::GetU32(ConfigKey::CONFIG_TEST_ENEMIES_AT_SPAWN), mostTestEnemies);
		if (count == 0 || !player || player->GetId() >= mPlayerSpawnpoints.size()) {
			return;
		}

		std::vector<uint32_t> enemyNouns;
		const auto& nouns = NounDatabase::Instance();
		for (uint32_t slot = 0; slot < 6; ++slot) {
			if (const auto noun = mChainData.GetEnemyNoun(slot); nouns.Get(noun)) {
				enemyNouns.push_back(noun);
			}
		}
		if (enemyNouns.empty()) {
			return;
		}

		const auto positions = TestEnemyRing::Positions(mPlayerSpawnpoints[player->GetId()], count);
		for (size_t i = 0; i < positions.size(); ++i) {
			if (const auto& object = mObjectManager->Create(enemyNouns[i % enemyNouns.size()])) {
				object->SetPosition(mNavigation.ClosestReachable({ mPlayerSpawnpoints[player->GetId()], object->GetWalkingRadius() }, positions[i]));
			}
		}
	}

	// The client shows an object at a new place only when told so (0xa20110). An update alone carries a
	// hero's stop and turn but not its place, so Blitz's strike and other blinks stayed where they were.
	void Instance::TeleportObject(const ObjectPtr& object, const glm::vec3& position) {
		// The client breaks the object's roots before it moves (0xa09a90 raises BreakRoot at 0xa09b2c).
		if (mActionEvents) {
			mActionEvents->BreakRoot(object->GetId());
		}

		object->SetInputSyncStamp(object->GetInputSyncStamp() + 1);
		if (object->HasLocomotionData()) {
			object->GetLocomotionData()->Stop();
		}
		object->SetPosition(position);
		if (mTriggerVolumes) {
			mTriggerVolumes->OnObjectTeleported(object->GetId(), position);
		}
		SendTeleport(object);
	}

	void Instance::SendMissionResults() {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectivesComplete(client);
			mServer->ShowMissionResults(client);
		}
	}

	void Instance::SendTutorialEnd() {
		for (const auto& [_, client] : mServer->GetClients()) {
			if (const auto& user = client->GetUser()) {
				mServer->SendTutorialComplete(client, user->get_account().xp);
				Blaze::GameManagerComponent::NotifyGameStateChange(user->get_id(), GetId(), Blaze::GameState::PostGame);
			}
		}
	}

	void Instance::SendDirectorState(const RakNet::cAIDirector& director) {
		if (director == mDirectorState) {
			return;
		}
		mLua->Trace(std::format("DIRECTOR horde={} wave={} boss={} captain={} complete={} id={}", director.mbHordeSpawned,
			director.mActiveHordeWaves, director.mbBossSpawned, director.mbCaptainSpawned, director.mbBossComplete, director.mBossId));
		mDirectorState = director;
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendDirectorState(client, director);
		}
	}

	void Instance::SendTeleport(const ObjectPtr& object) {
		if (mLua) {
			const auto& position = object->GetPosition();
			mLua->Trace(std::format("TELEPORT object={} at={:.1f},{:.1f},{:.1f}", object->GetId(), position.x, position.y, position.z));
		}
		SendPlace(object);
	}

	void Instance::SendPlace(const ObjectPtr& object) {
		if (!object || !mServer) {
			return;
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectTeleport(client, object, object->GetPosition(), object->GetOrientation());
		}
	}

	void Instance::MoveObject(const ObjectPtr& object, const Locomotion& locomotionData, MoveOrigin origin) {
		if (!object) {
			return;
		}

		// The client sends an order given during a knockback or a stun, but does not walk either.
		if (origin == MoveOrigin::Player && GetModifiers().GetManager().GetController(object->GetId()) != 0) {
			return;
		}

		// The client drops ObjectPlayerMove for the player's own hero (0x5393d0), so a move the server
		// gives a hero, such as a charge, goes as a locomotion update, which every object takes (0x539900).
		const bool serverMovesHero = object->IsPlayerControlled() && origin == MoveOrigin::Server;

		const bool held = std::find(mHeldMoves.begin(), mHeldMoves.end(), object->GetId()) != mHeldMoves.end();
		if (mLua && !held) {
			// MOVE is a player's walk; GOAL is one the server gives a pet or a mob (for tools/ingame/probe.py).
			const auto& goal = locomotionData.GetGoalPosition();
			mLua->Trace(std::format("{} object={} goal={:.1f},{:.1f},{:.1f}", object->IsPlayerControlled() ? "MOVE" : "GOAL",
				object->GetId(), goal.x, goal.y, goal.z));
		}

		const auto goalFlags = locomotionData.GetGoalFlags();
		if (goalFlags & 0x002) {
			// The facing is a direction. With no length across the ground the object keeps its turn.
			if (const auto orientation = OrientationFromDirection(locomotionData.GetFacing())) {
				object->SetOrientation(*orientation);
			}
		}

		bool teleport = goalFlags & 0x020;
		if (teleport) {
			// A walk under way would drag a tracked hero back onto its old line on the next update.
			if (const auto& locomotion = object->GetLocomotionData()) {
				locomotion->EndWalk();
			}
			object->SetPosition(locomotionData.GetGoalPosition());
			if (held) {
				// Nor may the update send it.
				object->SetFlags(object->GetFlags() & ~Object::UpdateLocomotion);
				return;
			}
			for (const auto& [_, client] : mServer->GetClients()) {
				mServer->SendObjectTeleport(client, object, object->GetPosition(), object->GetOrientation());
				if (serverMovesHero) {
					// Also ends a walk the hero was given: the update clears its target.
					mServer->SendLocomotionMove(client, object, locomotionData);
				}
			}
		} else {
			const auto& walk = object->GetLocomotionData();
			const Navigation::Walker walker { object->GetPosition(), object->GetWalkingRadius() };
			if (origin == MoveOrigin::Player) {
				walk->StartPlayerWalk(mNavigation.Route(walker, locomotionData.GetGoalPosition()));
			} else {
				// The client takes how far the partial goal lies from the goal off the stop distance (0x9ea1a0).
				walk->StartWalk(StopShort(walker.position, mNavigation.Route(walker, locomotionData.GetPartialGoalPosition()),
					locomotionData.GetGoalPosition(), locomotionData.GetDesiredStopDistance()));
			}
			for (const auto& [_, client] : mServer->GetClients()) {
				if (held) {
					break;
				}
				if (serverMovesHero) {
					mServer->SendLocomotionMove(client, object, locomotionData);
					continue;
				}
				mServer->SendObjectPlayerMove(client, object, locomotionData);
			}
			// Anything a player doesn't steer walks to the corners it is given (SendWalkCorner), the first
			// now. Without it the client walked a pet to the goal it had never been given (0,0,0).
			// That goes for another player's hero, too.
			if (!held && !serverMovesHero) {
				SendWalkCorner(object);
			}
			// Sent; the update must not send the whole locomotion block on top of it.
			object->SetFlags(object->GetFlags() & ~Object::UpdateLocomotion);
		}
	}

	void Instance::SendWalkCorner(const ObjectPtr& object) {
		// The client walks every creature but the player's own hero to its partial goal each tick
		// (0x9ea4e5). This update sets it apart from the goal, which ObjectPlayerMove does not.
		const auto& locomotion = *object->GetLocomotionData();
		if (object->IsPlayerControlled()) {
			for (const auto& [_, client] : mServer->GetClients()) {
				if (!IsOwnHero(client, *object)) {
					mServer->SendLocomotionMove(client, object, locomotion);
				}
			}
			return;
		}
		const auto& corner = locomotion.GetPartialGoalPosition();
		mLua->Trace(std::format("CORNER object={} at={:.1f},{:.1f},{:.1f}", object->GetId(), corner.x, corner.y, corner.z));
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendLocomotionMove(client, object, locomotion);
		}
	}

	void Instance::SendHeroPlace(const ObjectPtr& hero) {
		for (const auto& [_, client] : mServer->GetClients()) {
			if (!IsOwnHero(client, *hero)) {
				mServer->SendLocomotionDataUnreliableUpdate(client, hero, hero->GetPosition());
			}
		}
	}

	bool Instance::IsOwnHero(const RakNet::ClientPtr& client, const Object& object) {
		return object.IsPlayerControlled() && client->GetPlayer() && client->GetPlayer() == object.GetPlayer();
	}

	const Navigation& Instance::GetNavigation() const {
		return mNavigation;
	}

	const LevelGeometry& Instance::GetGeometry() const {
		return mGeometry;
	}

	void Instance::HoldMoves(uint32_t objectId) {
		mHeldMoves.push_back(objectId);
	}

	void Instance::ReleaseMoves(uint32_t objectId) {
		if (const auto it = std::find(mHeldMoves.begin(), mHeldMoves.end(), objectId); it != mHeldMoves.end()) {
			mHeldMoves.erase(it);
		}
	}

	void Instance::SendObjectJump(const ObjectPtr& object, const JumpArc& arc, const glm::vec3& facing, float speed, float minHeight, float maxHeight, float rangeToHitMaxHeight) {
		if (!object || !mServer) {
			return;
		}

		if (mLua) {
			const auto& from = arc.GetStart();
			const auto& to = arc.GetDestination();
			mLua->Trace(std::format("JUMP object={} from={:.1f},{:.1f},{:.1f} to={:.1f},{:.1f},{:.1f} seconds={:.2f} height={:.1f}",
				object->GetId(), from.x, from.y, from.z, to.x, to.y, to.z, arc.GetDuration(), arc.GetHeight()));
		}

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectJump(client, object, arc.GetDestination(), facing, speed, minHeight, maxHeight, rangeToHitMaxHeight);
			if (!IsOwnHero(client, *object)) {
				// A jump leaves the client's partial goal alone (0xa15240), so on landing it would walk
				// the creature back to where it last stood.
				mServer->SendLocomotionDataUnreliableUpdate(client, object, arc.GetDestination());
			}
		}
	}

	Instance::CastAnswer Instance::PayForCast(const ObjectPtr& object, uint32_t abilityId, int32_t rank, uint32_t unscriptedCooldownMs) {
		const auto& ability = mLua->GetAbility(abilityId);
		if (!object || !ability) {
			return { .allowed = object != nullptr, .cooldownMs = unscriptedCooldownMs };
		}

		// One at a time, each until its script lets the hero go: the last strike of Blitz' five takes twice as long as the first.
		if (const auto left = GetHoldLeft(*object); left > 0) {
			mLua->Trace(std::format("REFUSED ability={} object={} busy for {} ms", abilityId, object->GetId(), left));
			return { .readyInMs = left };
		}

		CastPayment payment(*object, *ability, abilityId, rank);
		const auto& cost = payment.GetCost();
		if (!payment.CanPay()) {
			mLua->Trace(std::format("REFUSED ability={} object={} mana={:.0f}/{:.0f} cooling={}",
				abilityId, object->GetId(), object->GetMana(), cost.mana, payment.GetCooldownLeft() > 0));
			const auto left = payment.GetCooldownLeft();
			const bool waits = left > 0 && object->GetMana() >= cost.mana;
			return { .readyInMs = waits ? std::optional(left) : std::nullopt };
		}

		// A manual ability pays when its script calls PayCooldownAndMana, at its hit. The reply still
		// carries its cooldown: the client takes the reply's end as the end of the action and asks
		// again from then on while the button is held. Sent as now, a held basic attack (BeastSmash,
		// paid at 0.33 s) was asked for again 0.19 s in, and the second swing cut the first short.
		if (cost.manual) {
			// Its cooldown starts only at that hit, so until then a held button's next request found
			// none running and started a second swing over the first. One swing at a time.
			if (mLua->HasUnpaidCast(object->GetId(), abilityId)) {
				mLua->Trace(std::format("REFUSED ability={} object={} busy=unpaid cast", abilityId, object->GetId()));
				return { .readyInMs = 0 };
			}
			object->HoldFor(cost.holdMs);
			return { .allowed = true, .cooldownMs = cost.cooldownMs, .holdMs = cost.holdMs };
		}

		const auto duration = payment.Pay().Duration();
		object->HoldFor(cost.holdMs);
		return { .allowed = true, .cooldownMs = duration, .holdMs = cost.holdMs };
	}

	uint32_t Instance::GetHoldLeft(const Object& hero) const {
		const auto left = hero.IsPlayerControlled() ? hero.GetHoldLeft() : 0; // Creatures wait for their casts by themselves (AI)
		// Its script may be over before its time: a stun, a swap or the hero's death ends it.
		return left > 0 && mLua->HasCastHoldingAgent(hero.GetId()) ? left : 0;
	}

	bool Instance::IsCastReady(const ObjectPtr& object, uint32_t abilityId, int32_t rank) const {
		const auto& ability = mLua->GetAbility(abilityId);
		if (!object || !ability) {
			return object != nullptr;
		}

		CastPayment payment(*object, *ability, abilityId, rank);
		if (GetHoldLeft(*object) > 0 || !payment.CanPay()) {
			return false;
		}
		return !(payment.GetCost().manual && mLua->HasUnpaidCast(object->GetId(), abilityId));
	}

	bool Instance::PursueBeforeCast(const ObjectPtr& object, RakNet::CombatData& combatData) {
		const auto& ability = mLua->GetAbility(combatData.abilityId);
		if (!object || !ability) {
			return false;
		}

		// The client's order (0x9e0660): first whether the hero is free, then whether the target is in range. It
		// sends a click up to 250 ms before the swing ends (0x4df1f0) and ignores "walk there first" until it has
		// ended. It then swung at an enemy that had come near and waited 3 s for the answer it had missed.
		if (!IsCastReady(object, combatData.abilityId, combatData.abilityRank)) {
			return false;
		}

		CastPursuit::Cast cast;
		cast.casterId = object->GetId();
		cast.abilityId = combatData.abilityId;
		cast.targetId = combatData.targetId;
		cast.shouldPursue = ability->ShouldPursue();
		if (cast.shouldPursue && cast.targetId != 0) {
			if (const auto& target = mObjectManager->Get(cast.targetId)) {
				cast.range = ability->GetRange(combatData.abilityRank);
				cast.gap = glm::distance(object->GetPosition(), target->GetPosition()) -
					object->GetFootprintRadius() - target->GetFootprintRadius();
				TraceReach(object, target, cast.abilityId, cast.range);
			}
		}

		const auto answer = mCastPursuit.Decide(cast, GetTime());
		const bool pursue = answer.decision == CastPursuit::Decision::Pursue;
		if (!pursue && answer.targetId != combatData.targetId) {
			mLua->Trace(std::format("ARRIVED ability={} object={} target={} (the retry came with {})",
				cast.abilityId, cast.casterId, answer.targetId, combatData.targetId));
			combatData.targetId = answer.targetId;
		}
		if (pursue) {
			mLua->Trace(std::format("PURSUE ability={} object={} target={} gap={:.1f} range={:.1f}",
				cast.abilityId, cast.casterId, cast.targetId, cast.gap, cast.range));
		}
		return pursue;
	}

	void Instance::TraceReach(const ObjectPtr& caster, const ObjectPtr& target, uint32_t abilityId, float range) const {
		if (mLua && caster && target) {
			const float gap = glm::distance(caster->GetPosition(), target->GetPosition()) -
				caster->GetFootprintRadius() - target->GetFootprintRadius();
			// The footprints too: not every creature gets a SPAWN and FOOTPRINT line (a level's mobs).
			mLua->Trace(std::format("REACH ability={} object={} target={} range={:.2f} gap={:.2f} radius={:.2f} target_radius={:.2f}",
				abilityId, caster->GetId(), target->GetId(), range, gap, caster->GetFootprintRadius(), target->GetFootprintRadius()));
		}
	}

	void Instance::TraceNotice(const ObjectPtr& object, const ObjectPtr& target, uint32_t abilityId, bool alerted) const {
		if (mLua && object && target) {
			mLua->Trace(std::format("NOTICE object={} target={} ability={}{}", object->GetId(), target->GetId(), abilityId, alerted ? " alerted" : ""));
		}
	}

	void Instance::TraceFootprint(const ObjectPtr& object) const {
		if (mLua && object) {
			mLua->Trace(std::format("FOOTPRINT object={} radius={:.2f}", object->GetId(), object->GetFootprintRadius()));
		}
	}

	ObjectPtr Instance::SpawnCreature(uint32_t nounId, const glm::vec3& position, const glm::quat& orientation) {
		const auto& object = mObjectManager->Create(nounId);
		if (!object) {
			mLua->Trace(std::format("SPAWN failed noun={:#010x}", nounId));
			return nullptr;
		}

		object->SetPosition(position);
		object->SetOrientation(orientation);
		// The client is told once the script that made it has set its owner and team (SendPendingCreates):
		// sent at once, Sage's saplings came to the client on team 0 and the hero could hit them.
		mPendingCreates.push_back(object);
		mLua->Trace(std::format("SPAWN object={} noun={} at={:.1f},{:.1f},{:.1f} by script", object->GetId(),
			object->GetNoun() ? object->GetNoun()->GetName() : "-", position.x, position.y, position.z));
		TraceFootprint(object);
		return object;
	}

	bool Instance::IsAwaitingCreate(uint32_t objectId) const {
		if (objectId == 0) {
			return false;
		}
		return std::any_of(mPendingCreates.begin(), mPendingCreates.end(), [objectId](const ObjectPtr& object) {
			return object && object->GetId() == objectId;
		});
	}

	void Instance::SendPendingCreates() {
		auto pending = std::move(mPendingCreates);
		mPendingCreates.clear();
		auto events = std::move(mEventsAwaitingCreate);
		mEventsAwaitingCreate.clear();
		const auto animations = std::exchange(mAnimationsAwaitingCreate, {});
		for (const auto& object : pending) {
			// Its passive is older than its create, and so is what the script that made it put on it.
			const auto modifiers = object ? mModifiers->GetManager().GetAll(object->GetId()) : std::vector<uint32_t>();
			if (!object || object->IsMarkedForDeletion() || !SendObjectCreate(object)) {
				continue;
			}
			for (const auto id : modifiers) {
				if (const auto modifier = mModifiers->GetManager().Get(id)) {
					SendModifierCreated(object, *modifier);
				}
			}
			// The create sets no movement goal on the client. Darkspin follows a pet's create with a
			// stop at its spot (zone/companion/raknet103/create.go).
			if (object->HasLocomotionData()) {
				const auto& locomotion = object->GetLocomotionData();
				locomotion->Stop();
				for (const auto& [_, client] : mServer->GetClients()) {
					mServer->SendObjectPlayerMove(client, object, *locomotion);
				}
			}
		}

		for (const auto& animation : animations) {
			if (!(animation.object->GetFlags() & Object::Created) || animation.object->IsMarkedForDeletion()) {
				continue;
			}
			for (const auto& [_, client] : mServer->GetClients()) {
				mServer->SendAnimationState(client, animation.object, animation.state, animation.timestamp, animation.overlay, animation.scale);
			}
		}

		// Then their effects, in the order the scripts added them. One whose object was deleted
		// before its create is dropped with it.
		for (const auto& serverEvent : events) {
			const auto created = [this](uint32_t id) {
				const auto object = id ? mObjectManager->Get(id) : nullptr;
				return id == 0 || (object && (object->GetFlags() & Object::Created));
			};
			if (created(serverEvent.mObjectId) && created(serverEvent.mSecondaryObjectId)) {
				SendServerEvent(static_cast<const ServerEventBase&>(serverEvent));
			}
		}
		for (const auto& object : pending) {
			SendFlight(object);
		}
	}

	bool Instance::UseAbility(const ObjectPtr& object, const RakNet::CombatData& combatData) {
		if (!object) {
			return false;
		}

		const auto& ability = mLua->GetAbility(combatData.abilityId);
		if (!ability) {
			return false;
		}

		// Raised before the script runs, so a cast that stealths its caster is not broken by its own
		// event (modifier_stealth leaves stealth on the first UsedAbility it hears).
		ReportCastStarted(object->GetId(), *ability);

		const auto target = mObjectManager->Get(combatData.targetId);
		if (ability->FacesTarget()) {
			FaceCast(object, target, combatData.cursorPosition);
		}

		// ability:tick(object, target, cursorPosition, rank)
		const bool isScripted = ability->Tick(object, target, combatData.cursorPosition, combatData.abilityRank);
		ShowBotsAttack(*object, target, combatData.cursorPosition, *ability, combatData.abilityRank);
		return isScripted;
	}

	bool Instance::UseOverdrive(const PlayerPtr& player) {
		const auto hero = player ? player->GetDeployedCharacterObject() : nullptr;
		if (!hero || hero->GetHealth() <= 0 || !player->GetOverdrive().CanStart()) {
			return false;
		}
		const auto& ability = mLua->GetAbility(utils::hash_id("Overdrive"));
		if (!ability) {
			return false;
		}
		ReportCastStarted(hero->GetId(), *ability);
		return ability->Tick(hero, nullptr, hero->GetPosition(), 1);
	}

	void Instance::FaceCast(const ObjectPtr& caster, const ObjectPtr& target, const glm::vec3& cursor) {
		// The game's basic attacks never turn their caster (no TurnToFace), so the engine did: a hero
		// shooting while it faced away sent the shot off at an angle. Turned as Darkspin's attack pose
		// does, toward the target, else the cursor; a cast that moves the hero replaces it at once.
		if (!caster->IsPlayerControlled() || !caster->HasLocomotionData()) {
			return;
		}

		const auto point = target ? target->GetPosition() : cursor;
		const auto offset = point - caster->GetPosition();
		if (glm::length(glm::vec2(offset)) < 0.5f) {
			return;
		}
		caster->GetLocomotionData()->SetFacing(point);
	}

	void Instance::WeaponAttack(const ObjectPtr& attacker, uint32_t targetId, uint32_t abilityId, const std::tuple<float, float>& damageRange) {
		// For abilities with no script: apply weapon damage directly.
		const auto target = mObjectManager->Get(targetId);
		if (!attacker || !target || target == attacker || target->IsMarkedForDeletion() || target->IsInSquadReserve() || !target->HasCombatantData() || target->GetHealth() <= 0) {
			return;
		}

		CombatEvent combatEvent;
		combatEvent.mTargetId = target->GetId();
		combatEvent.mSourceId = CombatSourceFor(attacker.get());
		combatEvent.mAbilityId = abilityId;

		const auto offset = target->GetPosition() - attacker->GetPosition();
		if (glm::length(offset) > 0.f) {
			combatEvent.mDirection = glm::normalize(offset);
		}

		const auto range = ScaleForAttacker(attacker.get(), nullptr, damageRange, DamageType::Life, DamageSource::Physical, 0.f, Descriptors::IsBasic);
		const auto result = target->TakeDamage(
			nullptr, range, DamageType::Life, DamageSource::Physical, 0.f, Descriptors::IsBasic, 1.f, combatEvent.mDirection
		);
		const float damage = result.damage;

		combatEvent.mDeltaHealth = damage;
		combatEvent.mAbsorbedAmount = result.absorbed;
		combatEvent.mIntegerHpChange = static_cast<int32_t>(damage);
		combatEvent.mFlags = CombatFlagsFor(result, Descriptors::IsBasic);
		SendCombatEvent(combatEvent);

		DamageReport hit;
		hit.victim = target->GetId();
		hit.attacker = attacker->GetId();
		hit.amount = damage;
		hit.absorbed = result.absorbed;
		hit.isCritical = result.critical;
		hit.descriptors = static_cast<uint32_t>(Descriptors::IsBasic);
		hit.damageType = static_cast<uint32_t>(DamageType::Life);
		hit.damageSource = static_cast<uint32_t>(DamageSource::Physical);
		hit.ability = abilityId;
		ReportDamage(hit);
	}

	void Instance::EndSummons(const Object& hero) {
		for (const auto& summon : mObjectManager->GetObjectsOfOwner(hero.GetId())) {
			const auto modifier = summon->GetSpawnModifier();
			if (modifier && GetModifiers().IsRunning(modifier)) {
				GetModifiers().MarkForDelete(modifier);
			} else {
				summon->MarkForDeletion();
			}
		}
	}

	void Instance::SwitchHero(const PlayerPtr& player, uint32_t creatureIndex) {
		const auto outgoing = player ? player->GetDeployedCharacterObject() : nullptr;
		CancelAction(player, outgoing); // It strikes no more on its way out
		if (mHeroRecall->Start(player, creatureIndex)) {
			return;
		}
		if (outgoing) {
			SendServerEvent(HeroDeploy::BeamOut(*outgoing));
		}
		SwapCharacter(player, creatureIndex);
	}

	void Instance::SwapCharacter(const PlayerPtr& player, uint32_t creatureIndex) {
		if (!player) {
			return;
		}

		// TODO: proper functions for these things
		const auto outgoing = player->GetDeployedCharacterObject();
		// At the start of a level nobody is in the world yet.
		const bool isEntry = outgoing && outgoing->IsInSquadReserve();
		if (!player->SwapCharacter(creatureIndex)) {
			return;
		}

		// A hero that leaves the field hears PlayerSwap (the Field Medic buff ends on it; no client or
		// script code raises it, so it was the server's), then stops what it was casting, so a
		// channel's changes come off.
		const auto incoming = player->GetDeployedCharacterObject();
		if (isEntry && incoming) {
			incoming->SetInSquadReserve(false);
			StartPassive(incoming);
			SendObjectUpdate(incoming);
		} else if (outgoing && outgoing != incoming) {
			if (mActionEvents) {
				mActionEvents->PlayerSwap(outgoing->GetId());
			}
			CancelAction(player, outgoing);

			// Its summons leave with it. No script keeps or hands them on (the beast's BeastPetTracker
			// does not listen for PlayerSwap), and Darkspin's hero switch stops the beast pet, the hero
			// summons, Fire Tempest and the Field Medic drone. Left, Savage's ally stood there with
			// its owner gone from the field and stopped doing anything.
			// A pet made by a modifier (Char's Elemental Guardian) ends with that modifier instead, as
			// Darkspin's stopFireTempestActive does: its Deactivate plays PlasmaTempestPetBeamOut, which
			// deletes the pet. Deleting only the pet left the 300 s modifier on the hero, so the next
			// cast stacked onto it and summoned nothing.
			EndSummons(*outgoing);

			// Everything on it ends now, its passive too, while the client still shows it: ended on the
			// next update, the Deactivates' effect removals reached a hidden hero, and on its return
			// its passive's fire rocks and the Plasma Wreath's bubble stayed for good. Darkspin's
			// hero switch also ends the hero's buffs, Plasma Wreath and the enemies' statuses on it.
			GetModifiers().EndAll(outgoing->GetId());
			mSquadOverdrive->HeroGone(player);

			// The incoming hero takes the outgoing one's place, and the outgoing one leaves the world,
			// before the deploy (Darkspin's hero switch: hide, teleport, show, deploy). Left out, every
			// hero swapped away stayed standing where it was.
			if (incoming) {
				incoming->SetPosition(outgoing->GetPosition());
				incoming->SetOrientation(outgoing->GetOrientation());
				outgoing->SetInSquadReserve(true);
				incoming->SetInSquadReserve(false);
				// Who fought the one now fights the other.
				for (const auto& object : mObjectManager->GetActiveObjects()) {
					if (auto* ai = object->GetAI()) {
						ai->ReplaceTarget(outgoing->GetId(), incoming->GetId());
					}
				}
				StartPassive(incoming);

				SendObjectUpdate(outgoing);
				for (const auto& [_, client] : mServer->GetClients()) {
					mServer->SendObjectTeleport(client, incoming, incoming->GetPosition(), incoming->GetOrientation());
				}
				SendObjectUpdate(incoming);
			}
		}

		// set player current creature
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendPlayerCharacterDeploy(client, player, creatureIndex);
		}

		// The incoming hero then beams in through the game's own deploy script.
		if (incoming && (isEntry || outgoing != incoming) && mLua && mScriptsReady) {
			HeroDeploy(*mLua).Start(incoming, isEntry ? HeroDeploy::Arrival::Entry : HeroDeploy::Arrival::Swap);
		}

		SendLabsPlayerUpdate(player);
	}

	std::optional<RakNet::CombatData> Instance::MakeInteraction(const PlayerPtr& player, uint32_t objectId) const {
		const auto hero = player ? player->GetDeployedCharacterObject() : nullptr;
		const auto object = mObjectManager->Get(objectId);
		if (!hero || hero->IsDead() || !object || object->IsMarkedForDeletion()) {
			return std::nullopt;
		}

		// The object's own ability, cast by the hero; its script counts the use.
		const auto& interactable = object->GetInteractableData();
		if (!interactable || !object->HasInteractableUsesLeft()) {
			return std::nullopt;
		}
		RakNet::CombatData cast {};
		cast.abilityId = interactable->GetAbility();
		cast.abilityRank = 1;
		cast.targetId = objectId;
		cast.cursorPosition = object->GetPosition();
		cast.targetPosition = object->GetPosition();
		return cast;
	}

	Interaction Instance::InteractWithObject(const PlayerPtr& player, uint32_t objectId) {
		const auto cast = MakeInteraction(player, objectId);
		const auto& ability = cast ? mLua->GetAbility(cast->abilityId) : nullptr;
		if (!ability) {
			return {};
		}
		const auto hero = player->GetDeployedCharacterObject();
		if (const auto timeLeft = mInteractionUse.GetTimeLeft(hero->GetId(), objectId, GetTime())) {
			return { Interaction::State::Using, cast->abilityId, *timeLeft }; // Clicked twice
		}
		const auto holdMs = ability->GetReleaseTime(cast->abilityRank);
		mInteractionUse.Start(hero->GetId(), objectId, GetTime(), holdMs);
		if (!UseAbility(hero, *cast)) {
			return {};
		}
		return { Interaction::State::Using, cast->abilityId, holdMs };
	}

	float Instance::GetWayToRange(const Object& caster, const Object& target, const RakNet::CombatData& cast) const {
		const auto& ability = mLua->GetAbility(cast.abilityId);
		if (!ability || !ability->ShouldPursue()) {
			return 0;
		}
		return glm::distance(caster.GetPosition(), target.GetPosition()) - caster.GetFootprintRadius() - target.GetFootprintRadius() -
			ability->GetRange(cast.abilityRank);
	}

	Interaction Instance::WalkToInteract(const PlayerPtr& player, uint32_t objectId) {
		const auto cast = MakeInteraction(player, objectId);
		if (!cast) {
			return {};
		}
		const auto hero = player->GetDeployedCharacterObject();
		const auto object = mObjectManager->Get(objectId);
		const auto& locomotion = hero->GetLocomotionData();
		if (!locomotion || GetWayToRange(*hero, *object, *cast) <= CastPursuit::slack) {
			return InteractWithObject(player, objectId);
		}

		mInteractionWalk.Start(hero->GetId(), objectId, GetTime());
		locomotion->SetGoalObject(object, hero->GetFootprintRadius() + object->GetFootprintRadius() + mLua->GetAbility(cast->abilityId)->GetRange(cast->abilityRank), false, false);
		MoveObject(hero, *locomotion);
		mActionEvents->StartedNewAction(hero->GetId());
		return { .state = Interaction::State::Walking };
	}

	void Instance::ForgetInteraction(uint32_t heroId) {
		mInteractionWalk.Forget(heroId);
	}

	void Instance::UpdateInteractionWalks() {
		for (const auto& [_, player] : mPlayers) {
			const auto hero = player->GetDeployedCharacterObject();
			const auto objectId = hero ? mInteractionWalk.GetTargetId(hero->GetId()) : std::nullopt;
			if (!objectId) {
				continue;
			}

			// The client asks again on arrival only for the hero's own abilities (0x4d5f50). For this it waits up to
			// 3 s for the answer to its first order, so that comes at the end of the walk, whichever way it ends.
			const auto cast = MakeInteraction(player, *objectId);
			if (!cast) {
				mInteractionWalk.Forget(hero->GetId()); // Used up, gone, or the hero fell
				mServer->EndInteractionWalk(*player, hero->GetId(), {});
				continue;
			}
			const bool isInRange = GetWayToRange(*hero, *mObjectManager->Get(*objectId), *cast) <= CastPursuit::slack;
			if (mInteractionWalk.Arrive(hero->GetId(), isInRange, GetTime())) {
				mServer->EndInteractionWalk(*player, hero->GetId(), InteractWithObject(player, *objectId));
			} else if (!mInteractionWalk.GetTargetId(hero->GetId())) {
				mServer->EndInteractionWalk(*player, hero->GetId(), {}); // It took too long
			}
		}
	}

	void Instance::CancelAction(const PlayerPtr& player, const ObjectPtr& object) {
		// TODO: Change this to not force lua updates
		if (!player || !object) {
			return;
		}

		// A cancelled chase: the same cast later is a new one, not the arrival.
		mCastPursuit.Forget(object->GetId());

		auto luaThread = object->GetLuaThread();
		if (!luaThread) {
			// No active action
			return;
		}
		if (luaThread->has_released_agent()) {
			// Its script let the hero go already: an obelisk drops its loot a second later, wherever the hero is by then.
			return;
		}

		mLua->CancelThread(luaThread);
		/*
		sol::table privateTable = mLua->GetPrivateTable(object->GetId());
		if (privateTable == sol::nil) {
			return;
		}

		if (sol::object action = privateTable["CURRENT_ACTION"]; action.is<uint32_t>()) {
			CancelTask(action.as<uint32_t>());
			privateTable["CURRENT_ACTION"] = sol::nil;
		}
		*/
	}

	void Instance::LetGoOfAttack(const PlayerPtr& player, const ObjectPtr& object) {
		if (object && mLua->HasChannelledCast(object->GetId())) {
			CancelAction(player, object);
		}
	}

	void Instance::DropLoot(const ObjectPtr& source, const ObjectPtr& finder, uint32_t types) {
		if (!source) {
			return;
		}
		if ((types & std::to_underlying(DropType::Orbs)) != 0) {
			mOrbDrops->Drop(*source);
		}
		mRewardDrops->Drop(*source, finder.get(), types);
	}

	RewardDrops& Instance::GetRewardDrops() {
		return *mRewardDrops;
	}

	Experience& Instance::GetExperience() {
		return *mExperience;
	}

	CrystalEffects& Instance::GetCrystalEffects() {
		return *mCrystalEffects;
	}

	void Instance::SendClientEvent(const ClientEvent& event) const {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendServerEvent(client, event);
		}
	}

	void Instance::SendCatalystPickup(const Player& player, uint32_t slot, const Catalyst& catalyst) const {
		if (const auto& client = mServer->GetClient(player.GetId())) {
			mServer->SendCrystalMessage(client, 0, 0, slot, catalyst);
		}
	}

	GravityFields& Instance::GetGravityFields() {
		return *mGravityFields;
	}

	void Instance::SendGravityField(uint32_t object, const GravityField& field) const {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendGravityForce(client, object, { field.radius, field.force, field.forceForMover });
		}
	}

	void Instance::SendExternalForce(const ObjectPtr& object) const {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendExternalForce(client, object);
		}
	}

	void Instance::StartCinematic(float seconds, const glm::vec3& focus, float radius) const {
		mLua->Trace(std::format("CINEMATIC seconds={:.1f} at={:.1f},{:.1f},{:.1f} radius={:.1f}", seconds, focus.x, focus.y, focus.z, radius));
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendCinematic(client, seconds, focus, radius);
		}
	}

	void Instance::Say(int64_t userId, const std::string& text) const {
		Blaze::MessagingComponent::Say(userId, GetId(), text);
	}

	void Instance::LeaveMission(const PlayerPtr& player) {
		mMissionEnd->Leave(player);
	}

	void Instance::CollectRewards(const PlayerPtr& player) {
		mMissionEnd->Collect(player);
	}

	MissionEnd& Instance::GetMissionEnd() {
		return *mMissionEnd;
	}

	/*
		HealthOrb.noun - Orb_Pickup
		HealthOrbPlaced.noun - Orb_Pickup
		JuggernautOrb.noun - Juggernaut_Pickup
		Loot_drop.noun - PickupLoot
		loot_questCrystal.noun - PickupQuestCrystal
		ManaOrb.noun - Orb_Pickup
		ManaOrbPlaced.noun - Orb_Pickup
		ResurrectOrb.noun - PickupResurrectOrb
		DNA.noun - DNA_Pickup
	*/

	bool Instance::SendObjectCreate(const ObjectPtr& object) {
		if (!object) {
			return false;
		}
#if 0
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectCreate(client, object);
		}
#else
		if (!mGameStarted) {
			return false;
		}

		auto flags = object->GetFlags();
		if (flags & Object::Created) {
			return true;
		}

		if (object->IsCreature()) {
			mNewcomers->Add(object);
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectCreate(client, object);
			// What it is goes right behind: an item that the client has shown once without knowing that
			// never got its model.
			if (flags & Object::UpdateLootData) {
				mServer->SendLootDataUpdate(client, object, *object->GetLootData());
			}
		}

		object->SetFlags((flags & ~Object::UpdateLootData) | Object::Created);
		object->ResetUpdateBits();

		// Once the client knows the object and where it is: a passive's packets name it, and
		// some passives place things around it when they start.
		StartPassive(object);
#endif
		return true;
	}

	// A create that says "thrown" must have its flight right behind it. The client ends a flight it has no data for
	// at once, at 0,0,0 (0xa30d60): what an obelisk's script dropped between two ticks was never seen.
	void Instance::SendFlight(const ObjectPtr& object) {
		if (!object || object->IsMarkedForDeletion() || !object->FliesByItself() || !object->HasLocomotionData()) {
			return;
		}
		constexpr uint16_t needed = Object::Created | Object::UpdateLocomotion;
		const auto flags = object->GetFlags();
		const auto& locomotion = object->GetLocomotionData();
		if ((flags & needed) != needed || !locomotion->HasMarkedChanges()) {
			return;
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendLocomotionDataUpdate(client, object, *locomotion);
		}
		object->SetFlags(flags & ~Object::UpdateLocomotion);
	}

	void Instance::StartPassive(const ObjectPtr& object) {
		if (mLua && mScriptsReady && !object->IsInSquadReserve()) {
			PassiveModifiers passives(*mLua);
			passives.Start(object);
			if (const auto player = object->GetPlayer(); player && object == player->GetDeployedCharacterObject()) {
				for (const auto modifier : player->GetDeployedGear().GetModifiers()) {
					passives.Start(*object, modifier);
				}
				mCrystalEffects->Refresh(*player);
			}
		}
	}

	void Instance::SendObjectDelete(const ObjectPtr& object) {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectDelete(client, object);
		}
	}

	void Instance::SendObjectDelete(const std::vector<ObjectPtr>& objects) {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectDelete(client, objects);
		}
	}

	void Instance::SendObjectUpdate(const ObjectPtr& object) {
		if (!SendObjectCreate(object)) {
			return;
		}

		auto flags = object->GetFlags();
		auto newFlags = flags;

		for (const auto& [_, client] : mServer->GetClients()) {
			// A client has no player until its hello has been handled.
			const auto& player = client->GetPlayer();
			if (!player) {
				std::cout << "Object update for a client with no player." << std::endl;
				continue;
			}

			if (object == player->GetDeployedCharacterObject()) {
				player->SyncCharacterData();
			}

			if (object->mDataBits.any()) {
				mServer->SendObjectUpdate(client, object);
			}

			if (flags & Object::UpdateCombatant) {
				mServer->SendCombatantDataUpdate(client, object, *object->GetCombatantData());
				newFlags &= ~Object::UpdateCombatant;
			}

			if (flags & Object::UpdateAttributes) {
				mServer->SendAttributeDataUpdate(client, object, *object->GetAttributeData());
				newFlags &= ~Object::UpdateAttributes;
			}

			if (flags & Object::UpdateLootData) {
				mServer->SendLootDataUpdate(client, object, *object->GetLootData());
				newFlags &= ~Object::UpdateLootData;
			}

			if (flags & Object::UpdateAgentBlackboardData) {
				mServer->SendAgentBlackboardUpdate(client, object, *object->GetAgentBlackboardData());
				newFlags &= ~Object::UpdateAgentBlackboardData;
			}

			if (flags & Object::UpdateInteractableData) {
				mServer->SendInteractableDataUpdate(client, object, *object->GetInteractableData());
				newFlags &= ~Object::UpdateInteractableData;
			}

			if (flags & Object::UpdateLocomotion) {
				const auto& locomotion = object->GetLocomotionData();
				if (object->IsPlayerControlled()) {
					// Only the server marks a hero's locomotion (a player's walk is sent in MoveObject): a
					// script's stop or turn, which the hero's own client takes only this way (see MoveObject).
					mServer->SendLocomotionMove(client, object, *locomotion);
				} else {
					// The client flies a projectile, or anything thrown, itself from its parameters.
					const bool isFlying = object->FliesByItself();
					if (!isFlying && (locomotion->GetGoalFlags() & 0x20)) {
						mServer->SendObjectTeleport(client, object, object->GetPosition(),
							OrientationFromDirection(locomotion->GetFacing()).value_or(object->GetOrientation()));
					} else {
						if (!isFlying) {
							// A turn on the spot. The update below holds only what is marked as changed, which
							// a turn is not: standing enemies attacked over their shoulder.
							mServer->SendLocomotionMove(client, object, *locomotion);
						}
						if (isFlying || locomotion->HasMarkedChanges()) {
							mServer->SendLocomotionDataUpdate(client, object, *locomotion);
						}
					}
				}
				newFlags &= ~Object::UpdateLocomotion;
			}
		}

		object->SetFlags(newFlags);
		object->ResetUpdateBits();
	}

	void Instance::SendAnimationState(const ObjectPtr& object, uint32_t state, bool overlay, float scale) {
		if (!object) {
			return;
		}

		// Heroes and their summons; every enemy's would drown the rest.
		const auto owner = object->GetOwnerObject();
		if (object->IsPlayerControlled() || (owner && owner->IsPlayerControlled())) {
			mLua->Trace("ANIM object=" + std::to_string(object->GetId()) + " state=" + std::to_string(state) +
				" overlay=" + std::to_string(overlay) + " scale=" + std::to_string(scale));
		}

		const auto timestamp = GetTime();
		if (!overlay) {
			object->mLastAnimationState = state;
			object->mLastAnimationPlayTime = timestamp;
		}

		// A summon's entrance is started by the script that makes it, before its create goes out.
		if (IsAwaitingCreate(object->GetId())) {
			mAnimationsAwaitingCreate.push_back({ object, state, timestamp, overlay, scale });
			return;
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendAnimationState(client, object, state, timestamp, overlay, scale);
		}
	}

	void Instance::SendObjectGfxState(const ObjectPtr& object, uint32_t state) {
		if (!object) {
			return;
		}

		const auto timestamp = GetTime();
		object->mGraphicsState = state;
		object->mGraphicsStateStartTime = timestamp;

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendObjectGfxState(client, object, state, timestamp);
		}
	}

	void Instance::SendServerEvent(const ServerEventBase& serverEvent) {
		if (!serverEvent) {
			return;
		}

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendServerEvent(client, serverEvent);
		}
	}

	void Instance::RememberEffect(const ServerEvent& serverEvent) {
		if (serverEvent.mEffectIndex == 0) {
			return; // Plays once
		}
		const std::pair place(serverEvent.mObjectId, static_cast<uint8_t>(serverEvent.mEffectIndex));
		if (serverEvent.mRemove) {
			mLastingEffects.erase(place);
		} else {
			mLastingEffects.insert_or_assign(place, serverEvent);
		}
	}

	void Instance::SendServerEvent(const ServerEvent& serverEvent) {
		RememberEffect(serverEvent);
		// A projectile's trail is added right after CreateObject, but the create goes out with the
		// next batch (SendPendingCreates), so the client got the trail for an object it did not
		// have yet and dropped it: Twinblaze's fireballs flew without their fire. Darkspin sends a
		// shot's create first and its trail after (sim/burst.go).
		if (IsAwaitingCreate(serverEvent.mObjectId) || IsAwaitingCreate(serverEvent.mSecondaryObjectId)) {
			mEventsAwaitingCreate.push_back(serverEvent);
			return;
		}
		SendServerEvent(static_cast<const ServerEventBase&>(serverEvent));
	}

	void Instance::SendServerEvent(const PlayerPtr& player, const ServerEventBase& serverEvent) {
		if (!serverEvent || !player) {
			return;
		}

		const auto& client = mServer->GetClient(player->GetId());
		if (client) {
			mServer->SendServerEvent(client, serverEvent);
		}
	}

	void Instance::SendCombatEvent(const CombatEvent& combatEvent) {
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendCombatEvent(client, combatEvent);
		}
	}

	void Instance::SendCooldownUpdate(const ObjectPtr& object, uint32_t id, uint64_t start, uint32_t duration) {
		if (!object) {
			return;
		}

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendCooldownUpdate(client, object, id, start, duration);
		}
	}

	// The client cannot place a modifier on a creature it was not told of yet. SendPendingCreates tells of both.
	void Instance::SendModifierCreated(const ObjectPtr& object, const ModifierInstance& modifier) {
		if (IsAwaitingCreate(object->GetId())) {
			return;
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendModifierCreated(client, object, modifier);
		}
	}

	void Instance::SendModifierUpdated(const ObjectPtr& object, const ModifierInstance& modifier, bool restarted) {
		if (IsAwaitingCreate(object->GetId())) {
			return;
		}

		// This start time tells the client to keep the one it has.
		constexpr uint64_t keepStart = 0xFFFFFFFFFFFFFFFFULL;

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendModifierUpdated(client, object, modifier.id, restarted ? modifier.startMs : keepStart, modifier.stackCount, modifier.spec.bound);
		}
	}

	void Instance::SendModifierDeleted(const ObjectPtr& object, uint32_t id) {
		if (IsAwaitingCreate(object->GetId())) {
			return;
		}
		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendModifierDeleted(client, object, id);
		}
	}

	void Instance::SendLabsPlayerUpdate(const PlayerPtr& player) {
		if (!player || !player->NeedUpdate()) {
			return;
		}

		for (const auto& [_, client] : mServer->GetClients()) {
			mServer->SendLabsPlayerUpdate(client, player);
		}

		player->ResetUpdateBits();
	}
}
