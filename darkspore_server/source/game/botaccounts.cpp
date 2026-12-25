
// Include
#include "botaccounts.h"
#include "botgear.h"

#include "sporenet/instance.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

// Game
namespace Game {
	namespace {
		constexpr std::array names {
			std::pair("EasyBot", BotBrain::Skill::Easy), std::pair("NormalBot", BotBrain::Skill::Normal), std::pair("HardBot", BotBrain::Skill::Hard)
		};

		size_t PickBelow(size_t count) {
			return utils::random::get<size_t>(0, count - 1);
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
		const std::scoped_lock lock(bot.GetMutex(), owner.GetMutex());

		auto copy = owner.get_account();
		copy.id = bot.get_account().id; // Before it is the bot's: others look accounts up by it
		copy.dna = 0;
		copy.currentGameId = 0;
		copy.avatarId = utils::random::get<uint32_t>(1, 16);
		auto& account = bot.get_account();
		account = std::move(copy);

		auto heroes = owner.get_creatures().data();
		std::array<uint32_t, SporeNet::Squad::places> squad {};
		bot.get_creatures().data().clear();
		bot.get_parts() = {};
		const BotGear lender(ItemTables::Instance(), PickBelow);
		for (size_t place = 0; place < squad.size() && !heroes.empty(); ++place) {
			const auto picked = heroes.begin() + PickBelow(heroes.size());
			const auto hero = std::make_shared<SporeNet::Creature>(**picked);
			heroes.erase(picked);
			squad[place] = hero->GetId();
			bot.get_creatures().data().push_back(hero);

			const auto hands = hero->GetEquipableParts();
			const auto gear = lender.Lend(owner.get_parts(), {
				.science = SporeNet::to_string(hero->GetType()),
				.hasHands = hands != SporeNet::CreatureParts::NoHands,
				.hasFeet = hands != SporeNet::CreatureParts::NoFeet
			}, std::max(1u, account.chainProgression));
			std::vector<uint32_t> worn;
			for (const auto& part : gear) {
				bot.get_parts().AddPart(part);
				worn.push_back(bot.get_parts().data().back().GetId());
			}
			bot.get_parts().Equip(hero->GetId(), worn);
		}

		bot.ResetSquads();
		for (const auto squadId : { 1u, SporeNet::Squad::pvpId }) {
			bot.GetSquadById(squadId)->SetCreatureIds(squad);
		}
		account.defaultDeckPveId = 1;
	}
}
