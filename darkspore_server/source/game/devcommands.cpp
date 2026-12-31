
// Include
#include "devcommands.h"

#include "config.h"
#include "damageevents.h"
#include "gamefile.h"
#include "instance.h"
#include "lua.h"
#include "modifiersystem.h"
#include "objectmanager.h"
#include "testenemyring.h"

#include "sporenet/user.h"

#include "utils/functions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <future>
#include <limits>

// Game
namespace Game {
	namespace {
		constexpr uint32_t squadSize = 3;
		// Listing or spawning more would flood the chat or the level.
		constexpr size_t mostListed = 8;
		constexpr float mostSpawned = 12;
		constexpr float usualToughness = 10;
		constexpr float mostToughness = 100;
		constexpr std::chrono::seconds answerTimeout { 2 };

		std::string Name(const Object& object) {
			return object.GetNoun() ? object.GetNoun()->GetName() : "?";
		}

		std::string Describe(const Object& object) {
			const auto& at = object.GetPosition();
			return std::format("{} {} at {:.1f} {:.1f} {:.1f}", object.GetId(), Name(object), at.x, at.y, at.z);
		}

		std::string OnOrOff(bool isOn) {
			return isOn ? "on" : "off";
		}

		// By its count alone: Object::HasInteractableUsesLeft never calls a switch used up.
		bool IsUnused(const Object& object) {
			const auto& interactable = object.GetInteractableData();
			return interactable && interactable->GetTimesUsed() < interactable->GetUsesAllowed();
		}

		bool HasIgnoringCase(std::string_view text, std::string_view part) {
			return !std::ranges::search(text, part, [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }).empty();
		}
	}

	struct DevCommands::Command {
		std::string_view name;
		std::string_view usage;
		std::string (DevCommands::*run)(const DevCommandLine&);
	};

	const std::vector<DevCommands::Command>& DevCommands::GetAll() {
		static const std::vector<Command> commands {
			{ "god", "god [on|off]: hits land on heroes, but take no health", &DevCommands::God },
			{ "tough", "tough [TIMES]: the squad has that many times its health (10), and can still die; 1 ends it", &DevCommands::Tough },
			{ "bot", "bot easy|normal|hard|off: a bot plays this player's heroes", &DevCommands::LetBotPlay },
			{ "round", "round SECONDS: so much is left of a PvP round", &DevCommands::ShortenRound },
			{ "free", "free [on|off]: no power cost and no cooldown", &DevCommands::Free },
			{ "freeze", "freeze [on|off]: enemies stop thinking", &DevCommands::Freeze },
			{ "heal", "heal: the whole squad to full, the dead too", &DevCommands::Heal },
			{ "tp", "tp X Y Z, or tp NAME [N]: to a place, or to the Nth object of that name", &DevCommands::Teleport },
			{ "kill", "kill [RADIUS]: every enemy, or those that near", &DevCommands::Kill },
			{ "hurt", "hurt PERCENT [RADIUS]: takes that much of their health from every enemy, or those that near", &DevCommands::Hurt },
			{ "spawn", "spawn NOUN [COUNT]: creatures around the hero", &DevCommands::Spawn },
			{ "modify", "modify MODIFIER: puts it on the nearest enemy, such as EliteCreateModifier", &DevCommands::Modify },
			{ "effect", "effect NAME: shows it on the hero, such as status_enraged", &DevCommands::ShowEffect },
			{ "drop", "drop item|crystal|dna|revival [COUNT]: as an enemy of this level would", &DevCommands::Drop },
			{ "unlock", "unlock: all abilities, crystals and Overdrive, which a new player gets on the first levels", &DevCommands::Unlock },
			{ "use", "use: goes to the nearest obelisk, switch or item that is not used up, and uses it", &DevCommands::Use },
			{ "where", "where [OBJECT]: the hero's place and the nearest enemies, or that object's place", &DevCommands::Where },
			{ "find", "find NAME: objects of that name", &DevCommands::Find },
			{ "help", "help: this list", &DevCommands::Help }
		};
		return commands;
	}

	bool DevCommands::AreEnabled() {
		return Config::GetBool(CONFIG_DEV_COMMANDS);
	}

	std::string DevCommands::Run(const std::shared_ptr<Instance>& game, std::string_view text) {
		if (!AreEnabled()) {
			return "development commands are off";
		}
		if (!game) {
			return "no game is running";
		}

		// Shared, because the game may answer after the wait is over.
		const auto answer = std::make_shared<std::promise<std::string>>();
		auto result = answer->get_future();
		game->AddServerTask([answer, line = DevCommandLine(text), weak = std::weak_ptr(game)] {
			if (const auto running = weak.lock()) {
				answer->set_value(DevCommands(*running).Execute(line));
			}
		});
		return result.wait_for(answerTimeout) == std::future_status::ready ? result.get() : "the game did not answer in time";
	}

	DevCommands::DevCommands(Instance& game) : mGame(game) {}

	std::string DevCommands::Execute(const DevCommandLine& line) {
		mPlayer = line.GetPlayer();
		const auto command = std::ranges::find(GetAll(), line.GetName(), &Command::name);
		if (command == GetAll().end()) {
			return std::format("no command \"{}\", try help", line.GetName());
		}
		if (!GetHero()) {
			return mPlayer.empty() ? "no hero is in the level yet" : std::format("no hero of {} is in the level", mPlayer);
		}
		const auto answer = (this->*command->run)(line);
		mGame.GetLua().Trace(std::format("DEV {}: {}", line.GetName(), answer.substr(0, answer.find('\n'))));
		return answer;
	}

	std::string DevCommands::God(const DevCommandLine& line) {
		auto& isOn = mGame.GetCheats().heroesKeepHealth;
		isOn = line.GetSwitch(isOn);
		return "god " + OnOrOff(isOn);
	}

	std::string DevCommands::LetBotPlay(const DevCommandLine& line) {
		using Skill = BotBrain::Skill;
		static const std::map<std::string_view, std::optional<Skill>> choices {
			{ "off", std::nullopt }, { "easy", Skill::Easy }, { "normal", Skill::Normal }, { "hard", Skill::Hard }
		};
		const auto choice = choices.find(line.GetArgument(0));
		if (choice == choices.end()) {
			return "easy, normal, hard or off?";
		}
		mGame.SetBot(GetHero()->GetPlayer(), choice->second);
		return std::format("bot {}", choice->first);
	}

	std::string DevCommands::ShortenRound(const DevCommandLine& line) {
		const auto seconds = line.GetNumber(0);
		if (!mGame.GetArena() || !seconds || *seconds < 0) {
			return "round SECONDS, in a PvP match";
		}
		mGame.GetArena()->EndFightIn(mGame.GetTime(), static_cast<uint64_t>(*seconds * 1000));
		return std::format("{:g} s left", *seconds);
	}

	std::string DevCommands::Tough(const DevCommandLine& line) {
		const auto times = std::clamp(line.GetNumber(0).value_or(usualToughness), 1.f, mostToughness);
		auto& toughness = mGame.GetCheats().toughness;
		for (const auto& [_, player] : mGame.GetPlayers()) {
			for (uint32_t index = 0; index < squadSize; ++index) {
				const auto hero = player->GetCharacterObject(index);
				if (!hero) {
					continue;
				}
				if (const auto earlier = toughness.find(hero->GetId()); earlier != toughness.end()) {
					hero->RemoveAttributeChange(earlier->second);
					toughness.erase(earlier);
				}
				if (times > 1) {
					toughness[hero->GetId()] = hero->AddAttributeChange(static_cast<uint8_t>(AttributeType::MaxHealth), times - 1, AttributeOp::PercentChange);
				}
				player->SyncCharacterData(index);
			}
		}
		return std::format("the squad has {:g} times its health", times);
	}

	std::string DevCommands::Free(const DevCommandLine& line) {
		auto& isOn = mGame.GetCheats().castsAreFree;
		isOn = line.GetSwitch(isOn);
		return "free " + OnOrOff(isOn);
	}

	std::string DevCommands::Freeze(const DevCommandLine& line) {
		auto& isOn = mGame.GetCheats().enemiesAreFrozen;
		isOn = line.GetSwitch(isOn);
		return "freeze " + OnOrOff(isOn);
	}

	std::string DevCommands::Heal(const DevCommandLine&) {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			for (uint32_t index = 0; index < squadSize; ++index) {
				const auto hero = player->GetCharacterObject(index);
				if (!hero) {
					continue;
				}
				const bool wasDead = hero->IsDead();
				hero->SetHealth(hero->GetMaxHealth());
				hero->SetMana(hero->GetMaxMana());
				if (wasDead) {
					hero->OnResurrect();
				}
				player->SyncCharacterData(index);
			}
		}
		return "the squad is at full health and power";
	}

	std::string DevCommands::Teleport(const DevCommandLine& line) {
		auto place = line.GetPosition();
		if (!place) {
			const auto found = FindByName(line.GetArgument(0));
			const auto number = static_cast<size_t>(std::max(line.GetNumber(1).value_or(1.f), 1.f));
			if (number > found.size()) {
				return std::format("{} objects are named like \"{}\"", found.size(), line.GetArgument(0));
			}
			place = found[number - 1]->GetPosition();
		}

		const auto hero = GetHero();
		mGame.TeleportObject(hero, mGame.GetNavigation().Closest(*place));
		return Describe(*hero);
	}

	std::string DevCommands::Kill(const DevCommandLine& line) {
		const auto enemies = GetEnemies(line.GetNumber(0).value_or(std::numeric_limits<float>::max()));
		for (const auto& enemy : enemies) {
			const auto health = enemy->GetHealth();
			enemy->Kill();
			// As a hit is told: the last boss's second form changes only when one brings it to nothing.
			mGame.ReportDamage({ .victim = enemy->GetId(), .attacker = GetHero()->GetId(), .amount = health });
		}
		return std::format("killed {}", enemies.size());
	}

	std::string DevCommands::Hurt(const DevCommandLine& line) {
		const auto share = std::clamp(line.GetNumber(0).value_or(0.f), 0.f, 100.f) / 100.f;
		const auto enemies = GetEnemies(line.GetNumber(1).value_or(std::numeric_limits<float>::max()));
		for (const auto& enemy : enemies) {
			// Never to death, which is what kill is for.
			const auto amount = std::min(share * enemy->GetMaxHealth(), enemy->GetHealth() - 1.f);
			enemy->SetHealth(enemy->GetHealth() - amount);
			mGame.ReportDamage({ .victim = enemy->GetId(), .attacker = GetHero()->GetId(), .amount = amount });
		}
		return std::format("hurt {}", enemies.size());
	}

	std::string DevCommands::Spawn(const DevCommandLine& line) {
		const auto noun = GameFile::GetAssetId(std::string(line.GetArgument(0)) + ".Noun"); // Some are known by a number only
		if (!NounDatabase::Instance().Get(noun)) {
			return std::format("no noun \"{}\"", line.GetArgument(0));
		}

		const auto hero = GetHero();
		const auto count = static_cast<uint32_t>(std::clamp(line.GetNumber(1).value_or(1.f), 1.f, mostSpawned));
		std::string answer = "spawned";
		for (const auto& position : TestEnemyRing::Positions(hero->GetPosition(), count)) {
			const auto place = mGame.GetNavigation().ClosestReachable({ hero->GetPosition(), hero->GetWalkingRadius() }, position);
			if (const auto creature = mGame.SpawnCreature(noun, place, hero->GetOrientation())) {
				answer += std::format(" {}", creature->GetId());
			}
		}
		return answer;
	}

	std::string DevCommands::Modify(const DevCommandLine& line) {
		const auto enemies = GetEnemies(std::numeric_limits<float>::max());
		if (enemies.empty()) {
			return "no enemy is there";
		}
		const auto& at = GetHero()->GetPosition();
		const auto nearest = *std::ranges::min_element(enemies, {}, [&](const ObjectPtr& enemy) { return glm::distance(enemy->GetPosition(), at); });
		const bool isOn = mGame.GetModifiers().RequestByGuid(utils::hash_id(std::string(line.GetArgument(0))), nearest->GetId(), {}) != 0;
		return std::format("{} {} on {}", isOn ? "put" : "could not put", line.GetArgument(0), Describe(*nearest));
	}

	std::string DevCommands::ShowEffect(const DevCommandLine& line) {
		const std::string name(line.GetArgument(0));
		sol::state_view state(mGame.GetLua().GetState());
		const sol::protected_function notify = state["nEvent"]["Notify"];
		const auto event = state.create_table_with("asset", utils::hash_id(name + ".ServerEventDef"), "objectId", GetHero()->GetId());
		return std::format("{} {}", notify(event).valid() ? "sent" : "could not send", name);
	}

	std::string DevCommands::Drop(const DevCommandLine& line) {
		const auto what = line.GetArgument(0);
		const auto count = static_cast<uint32_t>(std::clamp(line.GetNumber(1).value_or(1.f), 1.f, mostSpawned));
		if (what == "revival") {
			for (uint32_t i = 0; i < count; ++i) {
				mGame.GetOrbDrops().DropObject(utils::hash_id("ResurrectOrb.Noun"), *GetHero());
			}
			return std::format("dropped {}", count);
		}
		const auto type = what == "item" ? DropType::Loot : what == "crystal" ? DropType::Catalysts : what == "dna" ? DropType::DNA : DropType::None;
		if (type == DropType::None) {
			return "drop what: item, crystal, dna or revival";
		}
		for (uint32_t i = 0; i < count; ++i) {
			mGame.GetRewardDrops().DropOne(*GetHero(), type);
		}
		return std::format("dropped {}", count);
	}

	std::string DevCommands::Unlock(const DevCommandLine&) {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			player->UnlockEverything();
			mGame.SendLabsPlayerUpdate(player);
		}
		return "unlocked";
	}

	std::string DevCommands::Use(const DevCommandLine&) {
		const auto hero = GetHero();
		const auto distance = [&](const ObjectPtr& object) { return glm::distance(object->GetPosition(), hero->GetPosition()); };
		ObjectPtr nearest;
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (IsUnused(*object) && !object->IsMarkedForDeletion() && (!nearest || distance(object) < distance(nearest))) {
				nearest = object;
			}
		}
		if (!nearest) {
			return "nothing left to use";
		}
		mGame.TeleportObject(hero, mGame.GetNavigation().Closest(nearest->GetPosition()));
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (player->GetDeployedCharacterObject() == hero) {
				mGame.InteractWithObject(player, nearest->GetId());
			}
		}
		return "uses " + Describe(*nearest);
	}

	std::string DevCommands::Where(const DevCommandLine& line) {
		if (const auto id = static_cast<uint32_t>(line.GetNumber(0).value_or(0.f)); id != 0) {
			const auto object = mGame.GetObjectManager().Get(id);
			return object ? Describe(*object) : "no such object";
		}
		const auto hero = GetHero();
		const auto enemies = GetEnemies(std::numeric_limits<float>::max());
		std::string answer = std::format("{}, health {:.0f} of {:.0f}, {} enemies", Describe(*hero), hero->GetHealth(), hero->GetMaxHealth(), enemies.size());
		for (size_t i = 0; i < std::min(enemies.size(), mostListed); ++i) {
			answer += std::format("\n{}, {:.0f} away, health {:.0f}{}{}{}", Describe(*enemies[i]),
				glm::distance(enemies[i]->GetPosition(), hero->GetPosition()), enemies[i]->GetHealth(),
				enemies[i]->IsTargetable() ? "" : ", no target",
				enemies[i]->GetAttributeValue(AttributeType::Intangible) > 0 ? ", untouchable" : "",
				enemies[i]->GetAttributeValue(AttributeType::InvisibleToSecurityTeleporters) > 0 ? ", unseen by teleporters" : "");
		}
		return answer;
	}

	std::string DevCommands::Find(const DevCommandLine& line) {
		const auto found = FindByName(line.GetArgument(0));
		std::string answer = std::format("{} found", found.size());
		for (size_t i = 0; i < std::min(found.size(), mostListed); ++i) {
			answer += "\n" + Describe(*found[i]);
		}
		return answer;
	}

	std::string DevCommands::Help(const DevCommandLine&) {
		std::string answer = "commands:";
		for (const auto& command : GetAll()) {
			answer += std::format("\n{}", command.usage);
		}
		answer += "\nas NAME COMMAND: the same for the hero of that player";
		return answer;
	}

	ObjectPtr DevCommands::GetHero() const {
		for (const auto& [_, player] : mGame.GetPlayers()) {
			if (mPlayer.empty() || (player->GetUser() && player->GetUser()->get_name() == mPlayer)) {
				return player->GetDeployedCharacterObject();
			}
		}
		return nullptr;
	}

	std::vector<ObjectPtr> DevCommands::GetEnemies(float radius) const {
		const auto hero = GetHero();
		const auto distance = [&hero](const ObjectPtr& object) { return glm::distance(object->GetPosition(), hero->GetPosition()); };

		std::vector<ObjectPtr> enemies;
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			// A boss's portals are no creatures either, but unlike barrels they do not come with the level.
			const bool canFight = object->IsCreature() || (object->HasCombatantData() && object->GetMarkerId() == 0);
			if (canFight && object->GetTeam() != hero->GetTeam() &&
				!object->IsDead() && !object->IsMarkedForDeletion() && distance(object) <= radius) {
				enemies.push_back(object);
			}
		}
		std::ranges::sort(enemies, {}, distance);
		return enemies;
	}

	std::vector<ObjectPtr> DevCommands::FindByName(std::string_view name) const {
		std::vector<ObjectPtr> found;
		if (name.empty()) {
			return found;
		}
		for (const auto& object : mGame.GetObjectManager().GetActiveObjects()) {
			if (!object->IsMarkedForDeletion() && HasIgnoringCase(Name(*object), name)) {
				found.push_back(object);
			}
		}
		std::ranges::sort(found, {}, &Object::GetId);
		return found;
	}
}
