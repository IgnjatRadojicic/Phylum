// Include
#include "levelencounters.h"
#include "directorstate.h"
#include "directortuning.h"
#include "enemyspawner.h"
#include "gamerules.h"
#include "instance.h"
#include "level.h"
#include "lua.h"
#include "modifiersystem.h"
#include "object.h"
#include "objectmanager.h"
#include "player.h"
#include "teleporterroute.h"

#include "utils/functions.h"

#include <algorithm>
#include <format>

// Game
namespace Game {
	namespace {
		uint64_t PauseOf(const GameRules& rules) {
			return static_cast<uint64_t>(rules.hordePause * 1000.f);
		}
	}

	LevelEncounters::LevelEncounters(Instance& game, EnemySpawner& spawner) : mGame(game), mSpawner(spawner) {}

	void LevelEncounters::Load(const Level& level) {
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (object->GetMarkerId() != 0) {
				mObjects[object->GetMarkerId()] = object->GetId();
			}
		}
		for (const auto& marker : level.GetMarkers()) {
			AddSpawnTrigger(*marker);
			AddScriptTrigger(*marker);
			if (const auto& teleporter = marker->GetTeleporterData(); teleporter && !teleporter->isDeferred) {
				AddTeleporter(*marker);
			}
			if (!marker->GetDeathEvent().empty()) {
				mDeathEvents[marker->GetId()] = marker->GetDeathEvent();
			}
			for (const auto& listener : marker->GetEventListeners()) {
				AddListener(*marker, listener);
			}
		}
	}

	void LevelEncounters::ObjectDied(const Object& object) {
		if (const auto event = mDeathEvents.find(object.GetMarkerId()); event != mDeathEvents.end()) {
			mGame.GetLua().Trace("LEVEL event " + event->second);
			mEvents.Announce(event->second);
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
		TellDirectorState();
	}

	bool LevelEncounters::IsHordeActive() const {
		return !mHordes.empty();
	}

	void LevelEncounters::AddSpawnTrigger(const Marker& marker) {
		const auto& data = marker.GetSpawnTriggerData();
		if (!data || (!data->IsHorde() && !data->IsBoss())) {
			return;
		}
		const auto id = marker.GetId();
		mSpawns[id] = [this, position = marker.GetPosition(), spawn = *data] {
			if (spawn.IsBoss()) {
				StartBossFight(position, spawn);
			} else {
				StartHorde(spawn);
			}
		};
		mTriggers.insert_or_assign(id, PlacedTrigger {
			LevelTrigger(data->trigger, marker.GetPosition(), marker.GetRotation().z),
			[this, id, script = data->trigger.onEnterScript](uint32_t hero) {
				if (!mGame.GetLua().GetLevelScripts().Run(script, id, hero)) {
					StartSpawn(id);
				}
			}
		});
	}

	void LevelEncounters::StartSpawn(uint32_t markerId) {
		// Once for each place: not every horde's trigger is marked so, and heroes thrown out and back in brought one
		// horde after the other. That rule ran on EA's servers; films show each horde once.
		if (const auto spawn = mSpawns.extract(markerId)) {
			spawn.mapped()();
		}
	}

	void LevelEncounters::AddScriptTrigger(const Marker& marker) {
		const auto& data = marker.GetTriggerVolumeData();
		if (!data || !mGame.GetLua().GetLevelScripts().Has(data->onEnterScript)) {
			return; // Most are sounds and messages, which the client does by itself
		}
		mTriggers.insert_or_assign(marker.GetId(), PlacedTrigger {
			LevelTrigger(*data, marker.GetPosition(), marker.GetRotation().z),
			[this, id = marker.GetId(), script = data->onEnterScript](uint32_t hero) {
				mGame.GetLua().GetLevelScripts().Run(script, id, hero);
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
			mEvents.Listen(listener.event, [this, &marker] { AddTeleporter(marker); });
		} else if (listener.callback == "DeactivateHordeGateTeleporter") {
			mEvents.Listen(listener.event, [this, id] { mTriggers.erase(id); });
		} else if (mGame.GetLua().GetLevelScripts().Has(listener.script)) {
			mEvents.Listen(listener.event, [this, id, script = listener.script] {
				// The script uses only the second, the object that listens. What the client gives first is not known.
				if (const auto object = mObjects.find(id); object != mObjects.end()) {
					mGame.GetLua().GetLevelScripts().Run(script, id, object->second);
				}
			});
		} else {
			mGame.GetLua().Trace("LEVEL no function " + listener.callback + listener.script + " for " + listener.event);
		}
	}

	void LevelEncounters::StartHorde(const SpawnTriggerData& data) {
		const auto& rules = GameRules::Get();
		const auto difficulty = mGame.GetChainData().GetLevelIndex();
		const auto fewer = utils::random::get<uint32_t>(DirectorTuning::HordeWavesFewerLeast, DirectorTuning::HordeWavesFewerMost);
		const auto waves = data.waveOverride > 0 ? data.waveOverride : rules.WavesOf(DirectorTuning::HordeWaveCount(difficulty) - fewer, false);
		const float challenge = data.challengeOverride > 0 ? static_cast<float>(data.challengeOverride) : DirectorTuning::HordeOnTheWayChallenge * rules.hordeStrength;
		mHordes.push_back({ .waves = HordeWaves(waves, challenge, 0.f, PauseOf(rules)), .hasMutationAgent = true, .deathEvent = data.deathEvent });
		mGame.GetLua().Trace("HORDE started waves=" + std::to_string(waves));
		// Its spawn points register themselves with the newest horde.
		mEvents.Announce(data.trigger.onEnterEvent);
	}

	void LevelEncounters::UpdateHorde(Horde& horde, uint64_t now) {
		const bool isAnyoneAlive = std::ranges::any_of(horde.enemies, [this](uint32_t enemy) { return IsAlive(enemy); });
		switch (horde.waves.Next(isAnyoneAlive, now)) {
			case HordeWaves::Step::Spawn:
				horde.enemies = mSpawner.SpawnHordeWave(horde.points, horde.waves.GetChallenge());
				mGame.GetLua().Trace("HORDE wave of " + std::to_string(horde.enemies.size()));
				Tell(ClientEventID::HordeIncoming);
				if (horde.captainAt && horde.waves.IsCaptains()) {
					BringBoss(*horde.captainAt, horde.deathEvent);
				}
				if (horde.hasMutationAgent && horde.waves.IsLast()) {
					BringMutationAgent(horde);
				}
				break;

			case HordeWaves::Step::Complete:
				// A captain belongs to the horde: he does not hold up its last wave, but it is over only without him.
				if (!horde.captainAt || !IsBossUp()) {
					EndHorde(horde);
				}
				break;

			case HordeWaves::Step::Wait:
				break;
		}
	}

	void LevelEncounters::BringMutationAgent(Horde& horde) {
		if (horde.points.empty()) {
			return;
		}
		const auto at = horde.points[utils::random::get<size_t>(0, horde.points.size() - 1)];
		if (const auto agent = mSpawner.SpawnMutationAgent(at)) {
			horde.enemies.push_back(agent); // In the films the horde is over only when it is dead, too
			mGame.GetLua().Trace(std::format("HORDE mutation agent object={}", agent));
		}
	}

	void LevelEncounters::EndHorde(const Horde& horde) {
		const auto ended = horde;
		mHordes.erase(mHordes.begin() + (&horde - mHordes.data()));
		mGame.GetLua().Trace("HORDE complete");
		Tell(ClientEventID::HordeDefeated);
		if (ended.isFinale) {
			const auto fight = mBossFight.value_or(BossFight { 0, false, ended.deathEvent });
			mBossFight.reset();
			WinLevel(fight);
		} else {
			mEvents.Announce(ended.deathEvent);
		}
	}

	// The client's side of it is empty (0x9facf0), so this follows the level and films of the original: horde
	// points around the boss listen to the same event, and a captain comes with the last wave but one from them.
	void LevelEncounters::StartBossFight(const glm::vec3& position, const SpawnTriggerData& data) {
		const auto& leader = mSpawner.GetLeader();
		if (leader.noun != 0 && !leader.isCaptain) {
			BringBoss(position, data.deathEvent);
			mEvents.Announce(data.trigger.onEnterEvent);
			return;
		}
		const auto& rules = GameRules::Get();
		const auto waves = rules.WavesOf(DirectorTuning::HordeWaveCount(mGame.GetChainData().GetLevelIndex()), true);
		const auto captainAt = leader.noun != 0 ? std::optional(position) : std::nullopt;
		mHordes.push_back({
			.waves = HordeWaves(waves, DirectorTuning::HordeBossChallenge * rules.hordeStrength, DirectorTuning::HordeBossChallengeRamp * rules.hordeStrength, PauseOf(rules)),
			.captainAt = captainAt,
			.isFinale = true, .deathEvent = data.deathEvent
		});
		mGame.GetLua().Trace(std::format("HORDE started waves={} captain={}", waves, captainAt.has_value()));
		mEvents.Announce(data.trigger.onEnterEvent);
	}

	void LevelEncounters::BringBoss(const glm::vec3& position, const std::string& deathEvent) {
		const auto& leader = mSpawner.GetLeader();
		const auto boss = mSpawner.SpawnLeader(position);
		if (boss == 0) {
			mGame.GetLua().Trace("BOSS none for this level");
			return;
		}
		mBossFight = BossFight { boss, leader.isCaptain, deathEvent };
		mGame.GetLua().Trace(std::format("BOSS object={} captain={}", boss, leader.isCaptain));
	}

	void LevelEncounters::Tell(ClientEventID message) {
		ClientEvent event;
		event.SetEventId(message);
		mGame.SendClientEvent(event);
	}

	void LevelEncounters::SetBoss(uint32_t boss) {
		if (!mBossFight) {
			return;
		}
		mBossFight->boss = boss;
		mGame.GetLua().Trace(std::format("BOSS now={}", boss));
	}

	void LevelEncounters::UpdateBossFight() {
		if (!mBossFight || mBossFight->isCaptain || IsBossUp()) {
			return; // A captain's fight ends with his horde
		}
		const auto fight = *mBossFight;
		mBossFight.reset();
		WinLevel(fight);
	}

	void LevelEncounters::TellDirectorState() {
		EncounterSituation situation { .wave = mHordes.empty() ? 0 : mHordes.back().waves.GetNumber(), .isWon = mIsBossDead };
		if (const auto& fight = mWonFight ? mWonFight : mBossFight; fight && (fight->boss != 0 || !mWonFight)) {
			situation.leader = EncounterSituation::Leader { fight->boss, fight->isCaptain, !mWonFight && IsBossUp() };
		}
		mGame.SendDirectorState(DirectorState::Of(situation));
	}

	bool LevelEncounters::IsBossUp() const {
		return mBossFight && (mBossFight->boss == 0 || IsAlive(mBossFight->boss));
	}

	void LevelEncounters::WinLevel(const BossFight& fight) {
		mIsBossDead = true;
		mGame.StopLevelClock();
		mGame.GetLua().Trace(std::format("BOSS complete object={}", fight.boss));
		mWonFight = fight;
		TellDirectorState(); // Before the event, which may bring the players home
		mEvents.Announce(fight.deathEvent);
	}

	void LevelEncounters::MoveDoor(uint32_t markerId, bool isOpen) {
		const auto door = mObjects.find(markerId);
		const auto object = door != mObjects.end() ? mGame.GetObjectManager().Get(door->second) : nullptr;
		if (!object) {
			return;
		}
		// 0xa648d0, 0xa64930
		object->SetHasCollision(!isOpen);
		mGame.SendObjectGfxState(object, utils::hash_id(isOpen ? "door opened" : "door closed"));
	}

	void LevelEncounters::AddTeleporter(const Marker& marker) {
		const auto& data = marker.GetTeleporterData();
		const auto destination = data ? mGame.GetMarker(data->destinationMarkerId) : nullptr;
		if (!destination) {
			return;
		}
		const auto route = TeleporterRoute::Through(data->trigger.onEnter,
			{ marker.GetPosition(), marker.GetRotation().z }, { destination->GetPosition(), destination->GetRotation().z });
		if (!route) {
			return;
		}
		mTriggers.insert_or_assign(marker.GetId(), PlacedTrigger {
			LevelTrigger(data->trigger, marker.GetPosition(), marker.GetRotation().z),
			[this, id = marker.GetId(), route = *route](uint32_t hero) {
				mGame.GetLua().Trace(std::format("TELEPORTER marker={} hero={} by={}", id, hero, route.modifier));
				mGame.GetModifiers().RequestByGuid(utils::hash_id(route.modifier), hero, route.properties);
			}
		});
	}

	bool LevelEncounters::IsAlive(uint32_t enemy) const {
		const auto object = mGame.GetObjectManager().Get(enemy);
		return object && !object->IsDead();
	}
}
