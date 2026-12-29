// Include
#include "orbdrops.h"
#include "directortuning.h"
#include "dropsource.h"
#include "dropthrower.h"
#include "gamerules.h"
#include "instance.h"
#include "level.h"
#include "lua.h"
#include "objectmanager.h"
#include "player.h"
#include "serverevent.h"

#include "utils/functions.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace {
	using Game::OrbKind;

	// The start of the names of its noun and events, by kind.
	const char* NounName(OrbKind kind) {
		switch (kind) {
			case OrbKind::Mana: return "ManaOrb.Noun";
			case OrbKind::Resurrect: return "ResurrectOrb.Noun";
			default: return "HealthOrb.Noun";
		}
	}

	uint32_t EventId(OrbKind kind, const char* moment) {
		const char* name = kind == OrbKind::Mana ? "mana" : kind == OrbKind::Resurrect ? "resurrect" : "health";
		return utils::hash_id(std::format("{}_orb_{}.ServerEventDef", name, moment));
	}

	// What an orb gives the squad of this hero, as a share of the most it can have.
	float ShareFor(const Game::Object& hero, float base) {
		return base * (1.f + hero.GetAttributeValue(Game::AttributeType::OrbEffectiveness));
	}

	constexpr uint32_t squadSize = 3;
}

// Game
namespace Game {
	OrbDrops::OrbDrops(Instance& game) : mGame(game), mResurrectOrbs({
		.most = GameRules::Get().revivals, .delayMs = static_cast<uint64_t>(GameRules::Get().revivalDelay * 1000.f), .kills = GameRules::Get().revivalKills
	}) {}

	void OrbDrops::Drop(const Object& source) {
		const float scale = DirectorTuning::OrbDifficultyScale(mGame.GetChainData().GetLevelIndex()) * GameRules::Get().orbs;
		const auto worth = static_cast<int32_t>(static_cast<float>(DropSource::WorthOf(mGame, source)) * scale);
		const auto count = CountOrbs(worth, [] { return utils::random::get(0.f, 100.f); });
		if (count == 0) {
			return;
		}

		DropThrower thrower(mGame, source);
		for (uint32_t i = 0; i < count; ++i) {
			Throw(ChooseKind(), source.GetPosition(), thrower);
		}
	}

	void OrbDrops::EnemyDied(const Object& enemy) {
		if (const auto& noun = enemy.GetNoun(); noun && noun->IsCreature()) {
			mResurrectOrbs.EnemyDied();
		}
	}

	void OrbDrops::DropObject(uint32_t noun, const Object& source) {
		const auto object = mGame.GetObjectManager().Create(noun);
		if (!object || !object->GetNoun()) {
			return;
		}
		if (const auto& interaction = object->GetNoun()->GetInteraction()) {
			const auto& interactable = object->CreateInteractableData();
			interactable->SetAbility(interaction->ability);
			interactable->SetUsesAllowed(interaction->usesAllowed);
		}
		const auto to = DropThrower(mGame, source).Throw(object);
		mGame.GetLua().Trace(std::format("DROP object={} noun={} at={:.1f},{:.1f},{:.1f}", object->GetId(), object->GetNoun()->GetName(), to.x, to.y, to.z));
	}

	void OrbDrops::HeroDied() {
		mResurrectOrbs.HeroDied(mGame.GetTime());
	}

	void OrbDrops::Place(const Level& level) {
		for (const auto& marker : level.GetMarkers()) {
			const bool isHealth = marker->GetNoun() == utils::hash_id("HealthOrbPlaced.Noun");
			if (!isHealth && marker->GetNoun() != utils::hash_id("ManaOrbPlaced.Noun")) {
				continue;
			}
			if (const auto orb = mGame.GetObjectManager().Create(marker)) {
				mOrbs.push_back({ orb->GetId(), isHealth ? OrbKind::Health : OrbKind::Mana, 0,
					LevelTrigger(DropSource::TouchArea(*orb), marker->GetPosition(), 0.f) });
			}
		}
	}

	void OrbDrops::Update() {
		const auto now = mGame.GetTime();
		const auto& objects = mGame.GetObjectManager();

		if (mOrbs.empty()) {
			return;
		}
		const auto visitors = mGame.GetHeroVisitors();
		std::erase_if(mOrbs, [&](LyingOrb& orb) {
			const auto object = objects.Get(orb.object);
			if (!object || object->IsMarkedForDeletion()) {
				return true;
			}
			// One that nobody needed stays, and is asked about again when a hero comes back to it.
			if (now < orb.landsAt || orb.trigger.Update(visitors, now).entered.empty() || !Give(orb.kind, object->GetPosition())) {
				return false;
			}
			object->MarkForDeletion();
			return true;
		});
	}

	OrbKind OrbDrops::ChooseKind() {
		std::vector<HeroReserves> heroes;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto deployed = player->GetDeployedCharacterObject();
			for (uint32_t index = 0; index < squadSize; ++index) {
				const auto hero = player->GetCharacterObject(index);
				// A dead one on the field does not count; one in reserve does (0x9faae0).
				if (!hero || (hero == deployed && hero->IsDead())) {
					continue;
				}
				heroes.push_back({
					hero->GetMaxHealth() > 0 ? hero->GetHealth() / hero->GetMaxHealth() : 0.f,
					hero->GetMaxMana() > 0 ? hero->GetMana() / hero->GetMaxMana() : 0.f
				});
			}
		}
		if (utils::random::get(0.f, 1.f) >= HealthOrbChance(heroes)) {
			return OrbKind::Mana;
		}
		return mResurrectOrbs.Take(mGame.GetTime()) ? OrbKind::Resurrect : OrbKind::Health;
	}

	void OrbDrops::Throw(OrbKind kind, const glm::vec3& from, DropThrower& thrower) {
		const auto orb = mGame.GetObjectManager().Create(utils::hash_id(NounName(kind)));
		if (!orb || !orb->GetNoun()) {
			return;
		}
		if (kind == OrbKind::Resurrect) {
			// Taken by a click (PickUpResurrectOrb), not by touch.
			const auto& interactable = orb->CreateInteractableData();
			interactable->SetAbility(utils::hash_id("PickUpResurrectOrb"));
			interactable->SetUsesAllowed(1);
		}

		const auto to = thrower.Throw(orb);
		if (kind != OrbKind::Resurrect) {
			mOrbs.push_back({ orb->GetId(), kind, mGame.GetTime() + DropThrower::flightMs, LevelTrigger(DropSource::TouchArea(*orb), to, 0.f) });
		}
		mGame.GetLua().Trace(std::format("ORB object={} noun={} at={:.1f},{:.1f},{:.1f}", orb->GetId(), NounName(kind), to.x, to.y, to.z));

		ServerEvent event;
		event.mServerEventDef = EventId(kind, "drop");
		event.mPosition = from;
		mGame.SendServerEvent(event);
	}

	bool OrbDrops::Give(OrbKind kind, const glm::vec3& position) {
		// "Health and Power capsules will affect all Heroes in your squad and nearby allies" (the game's
		// tip #27). How near is Darkspin's.
		constexpr float allyRadius = 20.f;

		bool isUsed = false;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto deployed = player->GetDeployedCharacterObject();
			if (!deployed || deployed->IsDead() || glm::distance(deployed->GetPosition(), position) > allyRadius) {
				continue;
			}

			float restored = 0.f; // The most any hero gets, which is the number shown
			for (uint32_t index = 0; index < squadSize; ++index) {
				const auto hero = player->GetCharacterObject(index);
				if (!hero || hero->IsDead()) {
					continue;
				}
				const bool isHealth = kind == OrbKind::Health;
				const float now = isHealth ? hero->GetHealth() : hero->GetMana();
				const float most = isHealth ? hero->GetMaxHealth() : hero->GetMaxMana();
				const float share = ShareFor(*deployed, isHealth ? DirectorTuning::HealthOrbPercentage : DirectorTuning::ManaOrbPercentage) * GameRules::Get().orbHealing;
				const float gained = std::clamp(most - now, 0.f, most * share);
				if (gained <= 0.f) {
					continue;
				}
				if (isHealth) {
					hero->SetHealth(now + gained);
				} else {
					hero->SetMana(now + gained);
				}
				player->SyncCharacterData(index);
				restored = std::max(restored, gained);
			}

			ServerEvent event;
			event.mServerEventDef = EventId(kind, restored > 0.f ? "pickup" : "full");
			event.mObjectId = deployed->GetId();
			event.mTextValue = static_cast<int32_t>(std::ceil(restored));
			mGame.SendServerEvent(event);
			mGame.GetLua().Trace(std::format("ORB taken kind={} by={} gives={:.1f}", static_cast<int>(kind), deployed->GetId(), restored));
			isUsed |= restored > 0.f;
		}
		return isUsed;
	}

	void OrbDrops::Resurrect(const Object& orb) {
		bool isUsed = false;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			const auto deployed = player->GetDeployedCharacterObject();
			for (uint32_t index = 0; deployed && index < squadSize; ++index) {
				const auto hero = player->GetCharacterObject(index);
				if (!hero || !hero->IsDead()) {
					continue;
				}
				const float health = std::min(hero->GetMaxHealth() * ShareFor(*deployed, DirectorTuning::ResurrectOrbPercentage), hero->GetMaxHealth());
				hero->SetHealth(health);
				hero->OnResurrect();
				player->SyncCharacterData(index);
				mGame.GetLua().Trace(std::format("ORB revives object={} health={:.1f}", hero->GetId(), health));

				ServerEvent event;
				event.mServerEventDef = EventId(OrbKind::Resurrect, "pickup");
				event.mObjectId = deployed->GetId();
				event.mTextValue = static_cast<int32_t>(std::ceil(health));
				mGame.SendServerEvent(event);
				isUsed = true;
				break;
			}
		}
		if (!isUsed) {
			ServerEvent event;
			event.mServerEventDef = EventId(OrbKind::Resurrect, "full");
			event.mObjectId = orb.GetId();
			mGame.SendServerEvent(event);
		}
	}
}
