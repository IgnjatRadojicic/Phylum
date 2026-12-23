// Include
#include "enemyspawner.h"
#include "directortuning.h"
#include "instance.h"
#include "level.h"
#include "noun.h"
#include "object.h"
#include "player.h"

#include "utils/functions.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <format>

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

	float ChallengeOf(uint32_t nounId) {
		const auto noun = NounDatabase::Instance().Get(nounId);
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		return data ? static_cast<float>(data->GetChallengeValue()) : 0.f;
	}
}

namespace Game {
	EnemySpawner::EnemySpawner(Instance& game) : mGame(game) {}

	void EnemySpawner::Load(const Level& level, uint32_t difficulty, bool isFirstTime, uint32_t seed) {
		mRandom.seed(seed);

		const auto firstTime = PoolAt(level.GetFirstTimeConfig(), difficulty);
		if (isFirstTime && !firstTime.minions.empty()) {
			mRoster = EnemyRoster::Split(firstTime.minions, firstTime.specials, mRandom);
		} else {
			mRoster = EnemyRoster::Draw({
				PoolAt(level.GetConfig(), difficulty), PoolAt(level.GetPlanetConfig(), difficulty),
				PoolOfType(level.GetPrimaryType(), difficulty), PoolOfType(level.GetSecondaryType(), difficulty)
			}, difficulty, mRandom);
		}
		mDirector = EnemyDirector(mRoster, ChallengeOf, static_cast<uint32_t>(mRandom()));

		mPoints = {};
		level.ForEachMarker([this](const std::string& markerSet, const MarkerPtr& marker) {
			switch (marker->GetNoun()) {
				case utils::hash_id("SpawnPoint_DirectorWanderer.Noun"):
					mPoints.Add(markerSet, SpawnPoints::Kind::Wanderer, marker->GetPosition());
					break;
				case utils::hash_id("SpawnPoint_DirectorSpike.Noun"):
					mPoints.Add(markerSet, SpawnPoints::Kind::Spike, marker->GetPosition());
					break;
				default:
					break;
			}
		});
		mPoints.FillSections();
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

	const EnemyRoster& EnemySpawner::GetRoster() const {
		return mRoster;
	}

	void EnemySpawner::Spawn(const std::vector<uint32_t>& nouns, const glm::vec3& point) {
		std::vector<glm::vec4> taken; // Each one's place and radius
		for (const auto noun : nouns) {
			const auto orientation = glm::angleAxis(Roll() * glm::two_pi<float>(), glm::vec3(0, 0, 1));
			const auto enemy = mGame.SpawnCreature(noun, point, orientation);
			if (!enemy) {
				continue;
			}
			const auto radius = enemy->GetFootprintRadius();
			const auto spot = FindSpot(point, radius, taken);
			enemy->SetPosition(spot);
			taken.emplace_back(spot, radius);
		}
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
