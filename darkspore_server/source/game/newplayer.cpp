
// Include
#include "newplayer.h"

#include "config.h"
#include "gamerules.h"
#include "playerlevels.h"
#include "shiplessons.h"

#include "sporenet/instance.h"
#include "sporenet/part.h"
#include "sporenet/user.h"
#include "utils/functions.h"
#include "utils/json.h"

#include <algorithm>
#include <filesystem>

// Game
namespace Game {
	namespace {
		// The client's steps: the tutorial below 3000, which only the server ends, then the lessons on the ship,
		// which it counts itself up to 9000 (0x5187e0).
		constexpr uint32_t tutorialDone = ShipLessons::activateHero;
		constexpr uint32_t lessonsDone = 9500;
	}

	void NewPlayer::SetUp(SporeNet::User& user) {
		auto& account = user.get_account();
		account.tutorialCompleted = false;
		account.chainProgression = 0;
		account.defaultDeckPveId = 1;
		account.newPlayerInventory = 1;
		account.grantAllAccess = true; // The full game, not the trial
		account.grantOnlineAccess = true;

		user.ResetSquads();
		if ((Config::GetBool(CONFIG_TEST_EVERYTHING_UNLOCKED) || GameRules::Get().everythingUnlocked)) {
			account.newPlayerProgress = lessonsDone;
			GiveEverything(user);
		} else {
			GiveStart(user);
			account.dna = GameRules::Get().startDna;
			if (GameRules::Get().skipTutorial) {
				FinishTutorial(user); // With what it is worth, or they would begin poorer than the others
			}
		}
	}

	std::shared_ptr<SporeNet::User> NewPlayer::Register(const std::string& name, const std::string& username, const std::string& password) {
		const auto user = SporeNet::Get().GetUserManager().SignUp(name, username, password);
		SetUp(*user);
		user->Save();
		return user;
	}

	void NewPlayer::GiveStart(SporeNet::User& user) {
		auto& account = user.get_account();
		account.newPlayerProgress = 0;
		account.level = PlayerLevels::Of(account.xp);
		account.unlockCatalysts = 3;
		account.unlockFuelTanks = 2;
		account.unlockPveDecks = 1;
		account.unlockInventory = 180;
		account.unlockInventoryIdentify = 180;
		account.unlockEditorFlairSlots = 3;

		// Two heroes are given. The third is the player's choice, after the tutorial.
		const auto& templates = SporeNet::Get().GetTemplateDatabase();
		account.creatureRewards = 3;
		uint8_t place = 0;
		for (const auto name : { "Blitz Alpha", "Sage Alpha" }) {
			if (const auto hero = templates.Get(std::string(name))) {
				user.get_squads().front()->SetCreatureId(place++, user.UnlockCreature(hero->GetNoun()));
			}
		}
	}

	bool NewPlayer::IsInTutorial(const SporeNet::User& user) {
		return user.get_account().newPlayerProgress < tutorialDone;
	}

	void NewPlayer::FinishTutorial(SporeNet::User& user) {
		// As Darkspin has it, from recordings of the original.
		constexpr uint32_t tutorialExperience = 335;
		constexpr uint32_t tutorialDNA = 100;
		constexpr uint32_t electroClaws = 268;
		constexpr uint16_t electroClawsLevel = 5;

		if (!IsInTutorial(user)) {
			return;
		}
		auto& account = user.get_account();
		account.tutorialCompleted = true;
		account.newPlayerProgress = tutorialDone;
		account.xp = std::max(account.xp, tutorialExperience);
		account.level = PlayerLevels::Of(account.xp);
		account.dna = std::max(account.dna, tutorialDNA);

		SporeNet::Part claws(electroClaws);
		claws.SetLevel(electroClawsLevel);
		claws.SetRarity(SporeNet::PartRarity::Basic);
		claws.SetCreationDate(utils::get_unix_time());
		user.AddPart(claws);
	}

	void NewPlayer::ResumeLessons(SporeNet::User& user) {
		const auto lock = user.Lock();
		auto& account = user.get_account();
		const auto squad = user.GetSquadById(account.defaultDeckPveId);
		const bool isSquadFull = squad && !std::ranges::contains(squad->GetCreatureIds(), 0u);
		account.newPlayerProgress = ShipLessons::StepAtLogin(account.newPlayerProgress, account.creatureRewards > 0, isSquadFull);
	}

	void NewPlayer::GiveEverything(SporeNet::User& user) {
		auto& account = user.get_account();
		account.xp = PlayerLevels::MostExperience();
		account.level = PlayerLevels::highest;
		account.dna = 10000000;
		account.cashoutBonusTime = 1;
		account.starLevel = 10;
		account.unlockCatalysts = 9;
		account.unlockDiagonalCatalysts = 1;
		account.unlockFuelTanks = 5;
		account.unlockInventory = 2500;
		account.unlockPveDecks = 2;
		account.unlockPvpDecks = 1;
		account.unlockStats = 1;
		account.unlockInventoryIdentify = 2500;
		account.unlockEditorFlairSlots = 1;
		account.upsell = 1;

		if (const auto& parts = Config::Get(CONFIG_TEMPLATE_CREATURE_PARTS_PATH); std::filesystem::exists(parts)) {
			auto list = utils::json::FromFile(parts);
			for (auto& part : list.GetArray()) {
				user.AddPart(SporeNet::Part(part));
			}
		}

		const auto templates = SporeNet::Get().GetTemplateDatabase().List();
		account.creatureRewards = static_cast<uint32_t>(templates.size());
		std::vector<uint32_t> heroIds;
		for (const auto& hero : templates) {
			heroIds.push_back(user.UnlockCreature(hero->GetNoun()));
		}
		account.creatureRewards = 100;

		size_t next = 0;
		for (const auto& squad : user.get_squads()) {
			squad->SetCreatureId(0, heroIds[next++]);
		}
	}
}
