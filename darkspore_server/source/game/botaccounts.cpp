
// Include
#include "botaccounts.h"
#include "botgear.h"
#include "botsquad.h"
#include "noun.h"

#include "sporenet/instance.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <utility>

// Game
namespace Game {
	namespace {
		constexpr std::array names {
			std::pair("EasyBot", BotBrain::Skill::Easy), std::pair("NormalBot", BotBrain::Skill::Normal), std::pair("HardBot", BotBrain::Skill::Hard)
		};

		constexpr uint32_t missionSquad = 1;

		size_t PickBelow(size_t count) {
			return utils::random::get<size_t>(0, count - 1);
		}

		// The type comes from the noun, as it does when damage is dealt.
		BotSquad::Hero Describe(const SporeNet::Creature& hero) {
			constexpr uint32_t none = 5;
			const auto noun = NounDatabase::Instance().Get(hero.GetNoun());
			const auto player = noun ? noun->GetPlayerClassData() : nullptr;
			return { player ? player->GetCreatureType() : none, static_cast<uint32_t>(hero.GetClass()) };
		}

		std::array<uint32_t, SporeNet::Squad::places> PickSquad(const SporeNet::User& bot, std::span<const uint32_t> enemyTypes) {
			const auto& heroes = bot.get_creatures().data();
			std::vector<BotSquad::Hero> choice;
			std::ranges::transform(heroes, std::back_inserter(choice), [](const auto& hero) { return Describe(*hero); });

			std::array<uint32_t, SporeNet::Squad::places> squad {};
			const auto picked = BotSquad::Pick(choice, enemyTypes, squad.size(), PickBelow);
			std::ranges::transform(picked, squad.begin(), [&](size_t index) { return heroes[index]->GetId(); });
			return squad;
		}

		// With all the owner's heroes, without gear and with empty squads.
		void CopyAccount(SporeNet::User& bot, const SporeNet::User& owner) {
			const std::scoped_lock lock(bot.GetMutex(), owner.GetMutex());
			auto copy = owner.get_account();
			copy.id = bot.get_account().id; // Before it is the bot's: others look accounts up by it
			copy.dna = 0;
			copy.currentGameId = 0;
			copy.avatarId = utils::random::get<uint32_t>(1, 16);
			auto& account = bot.get_account();
			account = std::move(copy);

			bot.get_creatures().data().clear();
			for (const auto& hero : owner.get_creatures().data()) {
				bot.get_creatures().data().push_back(std::make_shared<SporeNet::Creature>(*hero));
			}
			bot.get_parts() = {};
			bot.ResetSquads();
			account.defaultDeckPveId = missionSquad;
		}
	}

	BotAccounts& BotAccounts::Instance() {
		static BotAccounts bots;
		return bots;
	}

	std::optional<BotBrain::Skill> BotAccounts::ReadName(std::string_view name) {
		const auto found = std::ranges::find_if(names, [&](const auto& entry) { return utils::string_iequals(name, std::string_view(entry.first)); });
		return found != names.end() ? std::optional(found->second) : std::nullopt;
	}

	SporeNet::UserPtr BotAccounts::Take(BotBrain::Skill skill, const IsFree& isFree) {
		const std::scoped_lock lock(mMutex);
		size_t count = 0;
		for (const auto& [_, bot] : mBots) {
			if (bot.skill != skill) {
				continue;
			}
			if (isFree(*bot.user)) {
				return bot.user;
			}
			++count;
		}
		const std::string name = std::ranges::find(names, skill, &std::pair<const char*, BotBrain::Skill>::second)->first;
		const auto user = SporeNet::Get().GetUserManager().AddBot(count == 0 ? name : std::format("{}{}", name, count + 1));
		mBots.emplace(user->get_id(), Entry { skill, user });
		return user;
	}

	std::optional<BotBrain::Skill> BotAccounts::GetSkill(int64_t userId) const {
		const std::scoped_lock lock(mMutex);
		const auto found = mBots.find(userId);
		return found != mBots.end() ? std::optional(found->second.skill) : std::nullopt;
	}

	void BotAccounts::Dress(SporeNet::User& bot, const SporeNet::User& owner) {
		CopyAccount(bot, owner);
		{
			auto lock = owner.Lock();
			auto lent = std::make_shared<const SporeNet::Parts>(owner.get_parts());
			lock.unlock();
			const std::scoped_lock own(mMutex);
			if (const auto found = mBots.find(bot.get_id()); found != mBots.end()) {
				found->second.lent = std::move(lent);
			}
		}
		for (const auto squadId : { missionSquad, SporeNet::Squad::pvpId }) {
			FillSquad(bot, squadId, {});
		}
	}

	void BotAccounts::ChooseHeroes(SporeNet::User& bot, std::span<const uint32_t> enemyNouns) {
		std::vector<uint32_t> enemyTypes;
		for (const auto id : enemyNouns) {
			const auto noun = NounDatabase::Instance().Get(id);
			if (const auto npc = noun ? noun->GetNonPlayerClassData() : nullptr) {
				enemyTypes.push_back(npc->GetCreatureType());
			}
		}
		FillSquad(bot, missionSquad, enemyTypes);
	}

	void BotAccounts::FillSquad(SporeNet::User& bot, uint32_t squadId, std::span<const uint32_t> enemyTypes) const {
		std::shared_ptr<const SporeNet::Parts> lent;
		{
			const std::scoped_lock lock(mMutex);
			if (const auto found = mBots.find(bot.get_id()); found != mBots.end()) {
				lent = found->second.lent;
			}
		}
		const auto lock = bot.Lock();
		const auto squad = bot.GetSquadById(squadId);
		if (!squad || !lent) {
			return;
		}
		const auto picked = PickSquad(bot, enemyTypes);
		squad->SetCreatureIds(picked);

		const BotGear lender(ItemTables::Instance(), PickBelow);
		for (const auto& hero : bot.get_creatures().data()) {
			const auto isWorn = [&](const SporeNet::Part& part) { return part.GetEquippedToCreatureId() == hero->GetId(); };
			if (!std::ranges::contains(picked, hero->GetId()) || std::ranges::any_of(bot.get_parts(), isWorn)) {
				continue; // Stays at home, or has its gear from an earlier choice
			}
			const auto hands = hero->GetEquipableParts();
			const auto gear = lender.Lend(*lent, {
				.science = SporeNet::to_string(hero->GetType()),
				.hasHands = hands != SporeNet::CreatureParts::NoHands,
				.hasFeet = hands != SporeNet::CreatureParts::NoFeet
			}, std::max(1u, bot.get_account().chainProgression));
			std::vector<uint32_t> worn;
			for (const auto& part : gear) {
				bot.get_parts().AddPart(part);
				worn.push_back(bot.get_parts().data().back().GetId());
			}
			bot.get_parts().Equip(hero->GetId(), worn);
		}
	}
}
