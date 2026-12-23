// Include
#include "levelencounters.h"
#include "directortuning.h"
#include "enemyspawner.h"
#include "instance.h"
#include "level.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"
#include "player.h"

#include "utils/functions.h"

#include <algorithm>
#include <format>

// Game
namespace Game {
	LevelEncounters::LevelEncounters(Instance& game, EnemySpawner& spawner) : mGame(game), mSpawner(spawner) {}

	void LevelEncounters::Load(const Level& level) {
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (const auto& noun = object->GetNoun(); noun && noun->GetType() == NounType::Door) {
				mDoors[object->GetMarkerId()] = object->GetId();
			}
		}
		for (const auto& marker : level.GetMarkers()) {
			AddSpawnTrigger(*marker);
			for (const auto& listener : marker->GetEventListeners()) {
				AddListener(*marker, listener);
			}
		}
	}

	void LevelEncounters::Update() {
		const auto now = utils::get_milliseconds();
		const auto visitors = mGame.GetHeroVisitors();

		// First who came in where, and only then what it does, since that may add and remove triggers.
		std::vector<std::function<void()>> entries;
		for (auto& [_, placed] : mTriggers) {
			for (const auto hero : placed.trigger.Update(visitors, now).entered) {
				entries.push_back([hero, onEnter = placed.onEnter] { onEnter(hero); });
			}
		}
		for (const auto& enter : entries) {
			enter();
		}

		// By index: the end of one horde may start another.
		for (size_t i = 0; i < mHordes.size(); ++i) {
			UpdateHorde(mHordes[i], now);
		}
		UpdateBossFight();
	}

	bool LevelEncounters::IsHordeActive() const {
		return !mHordes.empty();
	}

	void LevelEncounters::AddSpawnTrigger(const Marker& marker) {
		const auto& data = marker.GetSpawnTriggerData();
		if (!data || (!data->IsHorde() && !data->IsBoss())) {
			return;
		}
		mTriggers.insert_or_assign(marker.GetId(), PlacedTrigger {
			LevelTrigger(data->trigger, marker.GetPosition(), marker.GetRotation().z),
			[this, position = marker.GetPosition(), spawn = *data](uint32_t) {
				if (spawn.IsBoss()) {
					StartBossFight(position, spawn);
				} else {
					StartHorde(spawn);
				}
			}
		});
	}

	void LevelEncounters::AddListener(const Marker& marker, const EventListenerData& listener) {
		const auto id = marker.GetId();
		if (listener.callback == "HordeSpawner_Register") {
			mEvents.Listen(listener.event, [this, position = marker.GetPosition()] {
				if (!mHordes.empty()) {
					mHordes.back().points.push_back(position);
				}
			});
		} else if (listener.callback == "OpenDoor" || listener.callback == "CloseDoor") {
			mEvents.Listen(listener.event, [this, id, isOpen = listener.callback == "OpenDoor"] { MoveDoor(id, isOpen); });
		} else if (listener.callback == "ActivateHordeGateTeleporter") {
			// The level keeps its markers as long as this lives.
			mEvents.Listen(listener.event, [this, &marker] { OpenGate(marker); });
		} else if (listener.callback == "DeactivateHordeGateTeleporter") {
			mEvents.Listen(listener.event, [this, id] { mTriggers.erase(id); });
		} else {
			mGame.GetLua().Trace("LEVEL no function " + listener.callback + " for " + listener.event);
		}
	}

	void LevelEncounters::StartHorde(const SpawnTriggerData& data) {
		const auto difficulty = mGame.GetChainData().GetLevelIndex();
		const auto waves = data.waveOverride > 0 ? data.waveOverride : DirectorTuning::HordeWaveCount(difficulty);
		mHordes.push_back({
			.waves = HordeWaves(waves),
			.budget = data.challengeOverride > 0 ? static_cast<float>(data.challengeOverride) : DirectorTuning::HordeWaveChallenge,
			.deathEvent = data.deathEvent
		});
		mGame.GetLua().Trace("HORDE started waves=" + std::to_string(waves));
		// Its spawn points register themselves with the newest horde.
		mEvents.Announce(data.trigger.onEnterEvent);
	}

	void LevelEncounters::UpdateHorde(Horde& horde, uint64_t now) {
		const bool isAnyoneAlive = std::ranges::any_of(horde.enemies, [this](uint32_t enemy) { return IsAlive(enemy); });
		switch (horde.waves.Next(isAnyoneAlive, now)) {
			case HordeWaves::Step::Spawn:
				horde.enemies = mSpawner.SpawnHordeWave(horde.points, horde.budget);
				mGame.GetLua().Trace("HORDE wave of " + std::to_string(horde.enemies.size()));
				break;

			case HordeWaves::Step::Complete: {
				const auto deathEvent = horde.deathEvent;
				mHordes.erase(mHordes.begin() + (&horde - mHordes.data()));
				mGame.GetLua().Trace("HORDE complete");
				mEvents.Announce(deathEvent);
				break;
			}

			case HordeWaves::Step::Wait:
				break;
		}
	}

	// The client's side of it is empty (0x9facf0), so this follows the level: horde points around the boss
	// listen to the same event, and a captain brings one wave from them.
	void LevelEncounters::StartBossFight(const glm::vec3& position, const SpawnTriggerData& data) {
		const auto& leader = mSpawner.GetLeader();
		const auto boss = mSpawner.SpawnLeader(position);
		if (boss == 0) {
			mGame.GetLua().Trace("BOSS none for this level");
			return;
		}

		if (leader.isCaptain) {
			mHordes.push_back({ .waves = HordeWaves(1), .budget = DirectorTuning::HordeWaveChallenge, .deathEvent = {} });
		}
		mEvents.Announce(data.trigger.onEnterEvent);

		mBossFight = BossFight { boss, leader.isCaptain, data.deathEvent };
		mGame.GetLua().Trace(std::format("BOSS object={} captain={}", boss, leader.isCaptain));

		RakNet::cAIDirector state;
		state.mBossId = boss;
		state.mbBossSpawned = true;
		state.mbCaptainSpawned = leader.isCaptain;
		mGame.SendDirectorState(state);
	}

	void LevelEncounters::SetBoss(uint32_t boss) {
		if (!mBossFight) {
			return;
		}
		mBossFight->boss = boss;
		mGame.GetLua().Trace(std::format("BOSS now={}", boss));

		RakNet::cAIDirector state;
		state.mBossId = boss;
		state.mbBossSpawned = true;
		state.mbCaptainSpawned = mBossFight->isCaptain;
		mGame.SendDirectorState(state);
	}

	void LevelEncounters::UpdateBossFight() {
		if (!mBossFight || mBossFight->boss == 0 || IsAlive(mBossFight->boss)) {
			return;
		}
		const auto fight = *mBossFight;
		mBossFight.reset();
		mIsBossDead = true;
		mGame.GetLua().Trace(std::format("BOSS complete object={}", fight.boss));

		RakNet::cAIDirector state;
		state.mBossId = fight.boss;
		state.mbBossSpawned = true;
		state.mbCaptainSpawned = fight.isCaptain;
		state.mbBossComplete = true;
		mGame.SendDirectorState(state);
		mEvents.Announce(fight.deathEvent);
	}

	void LevelEncounters::MoveDoor(uint32_t markerId, bool isOpen) {
		const auto door = mDoors.find(markerId);
		const auto object = door != mDoors.end() ? mGame.GetObjectManager().Get(door->second) : nullptr;
		if (!object) {
			return;
		}
		// 0xa648d0, 0xa64930
		object->SetHasCollision(!isOpen);
		mGame.SendObjectGfxState(object, utils::hash_id(isOpen ? "door opened" : "door closed"));
	}

	void LevelEncounters::OpenGate(const Marker& marker) {
		const auto& data = marker.GetTeleporterData();
		if (!data || data->trigger.onEnter != "HordeGateTeleporter_OnEnter") {
			return;
		}
		mTriggers.insert_or_assign(marker.GetId(), PlacedTrigger {
			LevelTrigger(data->trigger, marker.GetPosition(), marker.GetRotation().z),
			[this, destination = data->destinationMarkerId](uint32_t hero) { ThrowBack(hero, destination); }
		});
	}

	// The game's own modifier slides the hero back; it takes the destination as its properties (0xa1c670).
	void LevelEncounters::ThrowBack(uint32_t hero, uint32_t destinationMarkerId) {
		if (const auto destination = mGame.GetMarker(destinationMarkerId)) {
			const auto& position = destination->GetPosition();
			mGame.GetModifiers().RequestByGuid(utils::hash_id("HordeGateTeleporter"), hero, { position.x, position.y, position.z });
		}
	}

	bool LevelEncounters::IsAlive(uint32_t enemy) const {
		const auto object = mGame.GetObjectManager().Get(enemy);
		return object && !object->IsDead();
	}
}
