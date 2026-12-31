// Include
#include "difficultytuning.h"
#include "enemyspawner.h"
#include "campaign.h"
#include "directortuning.h"
#include "gamerules.h"
#include "instance.h"
#include "level.h"
#include "lua.h"
#include "modifiersystem.h"
#include "noun.h"
#include "object.h"
#include "objectmanager.h"
#include "player.h"

#include "utils/functions.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>

// Game
namespace {
	using namespace Game;

	constexpr uint64_t updateInterval = 250;

	// The level config of each creature type, by a level's primaryType and secondaryType (0x9fa7f0).
	constexpr std::array<const char*, 6> typeConfigs { "Cyber", "Chrono", "Bio", "Plasma", "Necro", "Generic" };

	std::vector<EnemyKind> KindsAt(const std::vector<DirectorClass>& entries, uint32_t difficulty) {
		std::vector<EnemyKind> kinds;
		const auto level = static_cast<int32_t>(difficulty);
		for (const auto& entry : entries) {
			const auto noun = utils::hash_id(entry.GetNounName());
			if (entry.GetMinLevel() <= level && level <= entry.GetMaxLevel() && NounDatabase::Instance().Get(noun)) {
				kinds.push_back({ noun, entry.IsHordeLegal() });
			}
		}
		return kinds;
	}

	EnemyRoster::Pool PoolAt(const LevelConfig& config, uint32_t difficulty) {
		return { KindsAt(config.GetMinions(), difficulty), KindsAt(config.GetSpecials(), difficulty) };
	}

	EnemyRoster::Pool PoolOfType(uint32_t type, uint32_t difficulty) {
		return type < typeConfigs.size() ? PoolAt(LevelConfig::Load(std::string(typeConfigs[type]) + ".LevelConfig"), difficulty) : EnemyRoster::Pool {};
	}

	// The levels are played in fours, and the last of each has the planet's boss. That is Darkspin's
	// reading; the pools of captains (the level's) and bosses (the planet's) are the game's.
	EnemySpawner::Leader LeaderOf(const Level& level, uint32_t difficulty, bool isCaptain) {
		if (difficulty == Campaign::tutorial) {
			return {}; // Its arena ends with a horde (footage)
		}
		const auto kinds = KindsAt(isCaptain ? level.GetConfig().GetCaptains() : level.GetPlanetConfig().GetBosses(), difficulty);
		return { kinds.empty() ? 0 : kinds.front().noun, isCaptain };
	}

	std::shared_ptr<NonPlayerClass> ClassOf(uint32_t nounId) {
		const auto noun = NounDatabase::Instance().Get(nounId);
		return noun ? noun->GetNonPlayerClassData() : nullptr;
	}

	// Trees and plants have a class as well, but come with the rest of the map.
	bool IsPlacedEnemy(uint32_t nounId) {
		const auto noun = NounDatabase::Instance().Get(nounId);
		return noun && noun->IsCreature() && noun->GetNonPlayerClassData();
	}

	// A class with affixes of its own is a captain already (0x9fe7d0).
	bool MayBeElite(const NonPlayerClass& npcClass) {
		const auto type = npcClass.GetType();
		return (type == NpcType::Minion || type == NpcType::Special) && npcClass.GetEliteAffixes().empty();
	}

	std::optional<SpawnPoints::Kind> SpawnPointKind(uint32_t nounId) {
		switch (nounId) {
			case utils::hash_id("SpawnPoint_DirectorWanderer.Noun"): return SpawnPoints::Kind::Wanderer;
			case utils::hash_id("SpawnPoint_DirectorSpike.Noun"): return SpawnPoints::Kind::Spike;
			default: return {};
		}
	}

	EnemyRoster::Section SectionOf(const Marker& marker) {
		constexpr auto any = static_cast<uint32_t>(EnemyRoster::Section::Any);
		return static_cast<EnemyRoster::Section>(std::min(marker.GetSpawnSection().value_or(any), any));
	}

	// Of the sphere around the noun's origin that holds its box.
	float SphereRadius(uint32_t nounId) {
		const auto noun = NounDatabase::Instance().Get(nounId);
		if (!noun) {
			return 0.f;
		}
		const auto& box = noun->GetBoundingBox();
		return glm::length(glm::abs(box.center) + box.extent);
	}

	float ChallengeOf(uint32_t nounId) {
		const auto data = ClassOf(nounId);
		return data ? static_cast<float>(data->GetChallengeValue()) : 0.f;
	}
}

namespace Game {
	EnemySpawner::EnemySpawner(Instance& game) : mGame(game) {}

	void EnemySpawner::Load(const Level& level, const RakNet::ChainVoteData& planet) {
		mRandom.seed(planet.GetLayoutSeed());
		mLeader = LeaderOf(level, planet.GetLevelIndex(), !Campaign::Instance().HasPlanetBoss(planet.GetLevelIndex(), planet.GetName()));
		// The game's lists begin with the first level, the tutorial's own too.
		const auto difficulty = std::max(planet.GetLevelIndex(), Campaign::tutorial + 1);
		mDifficulty = difficulty;
		mStars = planet.GetStarLevel();

		const auto firstTime = PoolAt(level.GetFirstTimeConfig(), difficulty);
		if (!planet.IsReplay() && !firstTime.minions.empty()) {
			mRoster = EnemyRoster::Split(firstTime.minions, firstTime.specials, mRandom);
		} else {
			mRoster = EnemyRoster::Draw({
				PoolAt(level.GetConfig(), difficulty), PoolAt(level.GetPlanetConfig(), difficulty),
				PoolOfType(level.GetPrimaryType(), difficulty), PoolOfType(level.GetSecondaryType(), difficulty)
			}, difficulty, mRandom);
		}
		mDirector = EnemyDirector(mRoster, ChallengeOf, static_cast<uint32_t>(mRandom()),
			{ .groupSize = GameRules::Get().groupSize, .wanderers = GameRules::Get().wanderers });

		mEliteAffixes = NounDatabase::Instance().GetEliteAffixModifiers(difficulty);

		mPoints = {};
		mSpawned.clear();
		mListPools.clear();
		level.ForEachMarker([this](const std::string& markerSet, const MarkerPtr& marker) {
			if (const auto kind = SpawnPointKind(marker->GetNoun())) {
				mPoints.Add({
					.position = marker->GetPosition(), .kind = *kind, .section = SectionOf(*marker),
					.radius = SphereRadius(marker->GetNoun()) * marker->GetScale(), .markerSet = markerSet
				});
			}
		});
		for (const auto& marker : level.GetMarkers()) {
			if (const auto& spawn = marker->GetSpawnTriggerData(); spawn && (spawn->IsHorde() || spawn->IsBoss())) {
				mPoints.RemoveSetsTouching(marker->GetPosition(), spawn->trigger.GetClearedRadius());
			}
		}
	}

	void EnemySpawner::Update() {
		const auto now = utils::get_milliseconds();
		if (now < mNextUpdate) {
			return;
		}
		mNextUpdate = now + updateInterval;

		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto hero = player->GetDeployedCharacterObject();
			if (!hero || hero->IsDead()) {
				continue;
			}
			for (const auto& point : mPoints.Take(hero->GetPosition(), DirectorTuning::DirectorSpawnRadius)) {
				const bool isSpike = point.kind == SpawnPoints::Kind::Spike;
				Spawn(isSpike ? mDirector.Spike(point.section, IsSquadDoingWell()) : mDirector.Wanderers(point.section), point.position);
			}
		}
	}

	void EnemySpawner::SpawnPlaced(const Level& level) {
		for (const auto& marker : level.GetMarkers()) {
			if (!IsPlacedEnemy(marker->GetNoun())) {
				continue;
			}
			const auto facing = glm::angleAxis(glm::radians(marker->GetRotation().z), glm::vec3(0, 0, 1));
			if (const auto enemy = mGame.SpawnCreature(marker->GetNoun(), marker->GetPosition(), facing)) {
				mSpawned.push_back(enemy->GetId());
			}
		}
	}

	std::vector<uint32_t> EnemySpawner::SpawnHordeWave(const std::vector<glm::vec3>& points, float budget) {
		if (points.empty()) {
			return {};
		}
		const auto wave = mDirector.HordeWave(mPoints.SectionAt(points.front()), budget, mDifficulty);

		std::vector<uint32_t> enemies;
		for (size_t point = 0; point < points.size(); ++point) {
			std::vector<uint32_t> share;
			for (size_t i = point; i < wave.size(); i += points.size()) {
				share.push_back(wave[i]);
			}
			const auto spawned = Spawn(share, points[point]);
			enemies.insert(enemies.end(), spawned.begin(), spawned.end());
		}
		std::ranges::for_each(enemies, [this](uint32_t enemy) { SendAfterSquad(enemy); });
		return enemies;
	}

	uint32_t EnemySpawner::SpawnMutationAgent(const glm::vec3& point) {
		const auto spawned = Spawn({ utils::hash_id("MutationAgent.Noun") }, point);
		if (spawned.empty()) {
			return 0;
		}
		SendAfterSquad(spawned.front());
		return spawned.front();
	}

	const EnemyRoster& EnemySpawner::GetRoster() const {
		return mRoster;
	}

	void EnemySpawner::Describe(RakNet::ChainVoteData& planet) const {
		constexpr uint32_t shownOfEach = 3;
		const auto nounAt = [](const std::vector<EnemyKind>& kinds, size_t index) { return index < kinds.size() ? kinds[index].noun : 0; };
		for (uint32_t i = 0; i < shownOfEach; ++i) {
			planet.SetEnemyNoun(nounAt(mRoster.GetMinions(EnemyRoster::Section::Any), i), i);
			planet.SetEnemyNoun(nounAt(mRoster.GetSpecials(EnemyRoster::Section::Any), i), i + shownOfEach);
		}
		planet.SetLeaderNoun(mLeader.noun);
	}

	float EnemySpawner::GetKillShare() const {
		const auto unvisited = mPoints.Count();
		const auto total = mSpawned.size() + unvisited;
		if (total == 0) {
			return 0.f;
		}
		const auto living = std::ranges::count_if(mSpawned, [this](uint32_t id) {
			const auto enemy = mGame.GetObjectManager().Get(id);
			return enemy && !enemy->IsDead();
		});
		return 1.f - static_cast<float>(static_cast<size_t>(living) + unvisited) / static_cast<float>(total);
	}

	const EnemySpawner::Leader& EnemySpawner::GetLeader() const {
		return mLeader;
	}

	uint32_t EnemySpawner::SpawnFromList(uint32_t list, Rank rank, const glm::vec3& position, bool isAngry) {
		auto found = mListPools.find(list);
		if (found == mListPools.end()) {
			found = mListPools.emplace(list, PoolAt(LevelConfig::Load(list), mDifficulty)).first;
		}
		const auto& pool = found->second;
		const auto& kinds = rank == Rank::Minion ? pool.minions : pool.specials;
		if (kinds.empty()) {
			return 0;
		}
		const auto index = std::uniform_int_distribution<size_t>(0, kinds.size() - 1)(mRandom);
		const auto spawned = Spawn({ kinds[index].noun }, position);
		if (spawned.empty()) {
			return 0;
		}
		if (isAngry) {
			SendAfterSquad(spawned.front());
		}
		return spawned.front();
	}

	uint32_t EnemySpawner::SpawnLeader(const glm::vec3& position) {
		const auto leader = mLeader.noun ? mGame.SpawnCreature(mLeader.noun, position, glm::quat(1, 0, 0, 0)) : nullptr;
		if (!leader) {
			return 0;
		}
		mSpawned.push_back(leader->GetId());
		// A captain comes with its horde. A planet's boss waits unseen until a hero is close: its entrance begins then.
		if (mLeader.isCaptain) {
			mGame.GetModifiers().RequestByGuid(utils::hash_id("CaptainCreateModifier"), leader->GetId(), {});
			SendAfterSquad(leader->GetId());
		}
		return leader->GetId();
	}

	void EnemySpawner::SendAfterSquad(uint32_t enemy) const {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (const auto hero = player->GetDeployedCharacterObject(); hero && !hero->IsDead()) {
				mGame.AngerVictim(enemy, hero->GetId(), 0.f);
			}
		}
	}

	std::vector<uint32_t> EnemySpawner::Spawn(const std::vector<uint32_t>& nouns, const glm::vec3& point) {
		std::vector<uint32_t> enemies;
		std::vector<glm::vec4> taken; // Each one's place and radius
		auto elites = DrawElites();
		for (auto noun : nouns) {
			const auto npcClass = ClassOf(noun);
			bool isSpecial = npcClass && npcClass->GetType() == NpcType::Special;
			auto outcome = npcClass && MayBeElite(*npcClass) ? elites.Draw(isSpecial) : EliteDraw::Outcome::Common;
			if (outcome == EliteDraw::Outcome::EliteMinionInstead) {
				if (const auto& minions = mRoster.GetMinions(EnemyRoster::Section::Any); !minions.empty()) {
					noun = minions[std::uniform_int_distribution<size_t>(0, minions.size() - 1)(mRandom)].noun;
					isSpecial = false;
				} else {
					outcome = EliteDraw::Outcome::Common;
				}
			}

			const auto orientation = glm::angleAxis(Roll() * glm::two_pi<float>(), glm::vec3(0, 0, 1));
			const auto enemy = mGame.SpawnCreature(noun, point, orientation);
			if (!enemy) {
				continue;
			}
			const auto radius = enemy->GetFootprintRadius();
			const auto spot = FindSpot(point, radius, taken);
			enemy->SetPosition(spot);
			taken.emplace_back(spot, radius);
			enemies.push_back(enemy->GetId());
			mSpawned.push_back(enemy->GetId());
			if (outcome != EliteDraw::Outcome::Common) {
				MakeElite(enemy->GetId(), isSpecial, elites);
			}
		}
		return enemies;
	}

	void EnemySpawner::MakeElite(uint32_t enemy, bool isSpecial, EliteDraw& elites) {
		auto& modifiers = mGame.GetModifiers();
		modifiers.RequestByGuid(utils::hash_id("EliteCreateModifier"), enemy, {});
		GiveEliteTraits(enemy, isSpecial, elites);
	}

	void EnemySpawner::GiveEliteTraits(uint32_t enemy) {
		if (const auto object = mGame.GetObjectManager().Get(enemy)) {
			const auto npcClass = object->GetNoun() ? object->GetNoun()->GetNonPlayerClassData() : nullptr;
			auto elites = DrawElites();
			GiveEliteTraits(enemy, npcClass && npcClass->GetType() == NpcType::Special, elites);
		}
	}

	EliteDraw EnemySpawner::DrawElites() {
		const auto& rules = GameRules::Get();
		return EliteDraw(EliteTuning::Game(), mDifficulty, mRandom, DifficultyTuning::Game().GetExtraEliteChance(mStars),
			{ .factor = rules.elites, .firstLevel = rules.eliteFirstLevel, .moreTraits = rules.eliteTraits });
	}

	void EnemySpawner::GiveEliteTraits(uint32_t enemy, bool isSpecial, EliteDraw& elites) {
		auto& modifiers = mGame.GetModifiers();
		const auto affixes = elites.DrawAffixes(isSpecial, mEliteAffixes);
		for (const auto affix : affixes) {
			modifiers.RequestByGuid(affix, enemy, {});
		}
		mGame.GetLua().Trace(std::format("ELITE object={} special={} affixes={}", enemy, isSpecial, affixes.size()));
	}

	// Up to 8 tries beside the point for a free spot it can walk to, and otherwise the point itself (0x9fb180).
	glm::vec3 EnemySpawner::FindSpot(const glm::vec3& point, float radius, const std::vector<glm::vec4>& taken) {
		constexpr int tries = 8;
		constexpr float reach = 10.f;

		const auto& navigation = mGame.GetNavigation();
		const auto origin = navigation.Closest(point, radius);
		for (int attempt = 0; attempt < tries; ++attempt) {
			const auto spot = navigation.Closest(origin + glm::vec3(Roll() * reach, Roll() * reach, 0.f), radius);
			const bool isFree = std::ranges::none_of(taken, [&](const glm::vec4& other) {
				return glm::distance(glm::vec3(other), spot) < other.w + radius;
			});
			if (isFree && navigation.IsReachable({ origin, radius }, spot)) {
				return spot;
			}
		}
		return origin;
	}

	bool EnemySpawner::IsSquadDoingWell() const {
		float health = 0.f;
		int heroes = 0;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			for (uint32_t i = 0; i < 3; ++i) {
				if (const auto hero = player->GetCharacterObject(i); hero && hero->GetMaxHealth() > 0) {
					health += hero->GetHealth() / hero->GetMaxHealth();
					++heroes;
				}
			}
		}
		return heroes == 0 || health / static_cast<float>(heroes) >= DirectorTuning::DirectorDoingWellPercent;
	}

	float EnemySpawner::Roll() {
		return std::uniform_real_distribution<float>()(mRandom);
	}
}
