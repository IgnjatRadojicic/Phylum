
// Include
#include "user.h"
#include "instance.h"
#include "vendor.h"
#include "accountname.h"

#include "game/config.h"
#include "utils/functions.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <limits>
#include <random>

/*
<feed>
	<count>20</count>
	<total>161</total>
	<items>
		<item>
		<account_id>386571374</account_id>
		<id>1803</id>
		<message_id>2</message_id>
		<metadata>3524487169;1002340</metadata>
		<name>maxisjohn</name>
		<time>1296011517</time>
		</item>
		<item>
		<account_id>386571374</account_id>
		<id>1802</id>
		<message_id>2</message_id>
		<metadata>2128242117;1002339</metadata>
		<name>maxisjohn</name>
		<time>1296011487</time>
		</item>
		<item>
		<account_id>386571374</account_id>
		<id>1798</id>
		<message_id>3</message_id>
		<metadata>8</metadata>
		<name>maxisjohn</name>
		<time>1296008728</time>
		</item>
		<item>
		<account_id>386573487</account_id>
		<id>1773</id>
		<message_id>1</message_id>
		<metadata>Synesthesiac</metadata>
		<name>somegamerdood</name>
		<time>1295961120</time>
		</item>
		<item>
		<account_id>386573487</account_id>
		<id>1772</id>
		<message_id>1</message_id>
		<metadata>MaxisJohn</metadata>
		<name>somegamerdood</name>
		<time>1295961116</time>
		</item>
	</items>
</feed>
*/

// SporeNet
namespace SporeNet {
	// Account
	void Account::Read(const pugi::xml_node& node) {
		auto account = node.child("account");
		if (!account) {
			return;
		}

		tutorialCompleted = utils::xml_get_text_node(account, "tutorial_completed") == "Y";
		grantAllAccess = utils::xml_get_text_node<uint32_t>(account, "grant_all_access");
		grantOnlineAccess = utils::xml_get_text_node<uint32_t>(account, "grant_online_access");

		chainProgression = utils::xml_get_text_node<uint32_t>(account, "chain_progression");
		creatureRewards = utils::xml_get_text_node<uint32_t>(account, "creature_rewards");

		defaultDeckPveId = utils::xml_get_text_node<uint32_t>(account, "default_deck_pve_id");

		level = utils::xml_get_text_node<uint32_t>(account, "level");
		xp = utils::xml_get_text_node<uint32_t>(account, "xp");
		dna = utils::xml_get_text_node<uint32_t>(account, "dna");
		avatarId = std::clamp<uint32_t>(utils::xml_get_text_node<uint32_t>(account, "avatar_id"), 0, 16);
		id = utils::xml_get_text_node<int64_t>(account, "id");

		newPlayerInventory = utils::xml_get_text_node<uint32_t>(account, "new_player_inventory");
		newPlayerProgress = utils::xml_get_text_node<uint32_t>(account, "new_player_progress");

		cashoutBonusTime = utils::xml_get_text_node<uint32_t>(account, "cashout_bonus_time");
		starLevel = utils::xml_get_text_node<uint32_t>(account, "star_level");

		unlockCatalysts = utils::xml_get_text_node<uint32_t>(account, "unlock_catalysts");
		unlockDiagonalCatalysts = utils::xml_get_text_node<uint32_t>(account, "unlock_diagonal_catalysts");
		unlockFuelTanks = utils::xml_get_text_node<uint32_t>(account, "unlock_fuel_tanks");
		unlockInventory = utils::xml_get_text_node<uint32_t>(account, "unlock_inventory");
		unlockPveDecks = utils::xml_get_text_node<uint32_t>(account, "unlock_pve_decks");
		unlockPvpDecks = utils::xml_get_text_node<uint32_t>(account, "unlock_pvp_decks");
		unlockStats = utils::xml_get_text_node<uint32_t>(account, "unlock_stats");
		unlockInventoryIdentify = utils::xml_get_text_node<uint32_t>(account, "unlock_inventory_identify");
		unlockEditorFlairSlots = utils::xml_get_text_node<uint32_t>(account, "unlock_editor_flair_slots");

		upsell = utils::xml_get_text_node<uint32_t>(account, "upsell");

		capLevel = utils::xml_get_text_node<uint32_t>(account, "cap_level");
		if (capLevel == 0) {
			capLevel = noLevelCap; // Accounts from before it was known
		}
		capProgression = utils::xml_get_text_node<uint32_t>(account, "cap_progression");
	}

	void Account::Write(pugi::xml_node& node) const {
		utils::xml_add_text_node(node, "tutorial_completed", tutorialCompleted ? "Y" : "N");
		utils::xml_add_text_node(node, "chain_progression", chainProgression);
		utils::xml_add_text_node(node, "creature_rewards", creatureRewards);
		utils::xml_add_text_node(node, "current_game_id", currentGameId);
		utils::xml_add_text_node(node, "current_playgroup_id", currentPlaygroupId);
		utils::xml_add_text_node(node, "default_deck_pve_id", defaultDeckPveId);
		utils::xml_add_text_node(node, "default_deck_pvp_id", defaultDeckPveId); // There is one kind of squad
		utils::xml_add_text_node(node, "dna", dna);
		utils::xml_add_text_node(node, "level", level);
		utils::xml_add_text_node(node, "avatar_id", avatarId);
		utils::xml_add_text_node(node, "id", id);
		utils::xml_add_text_node(node, "new_player_inventory", newPlayerInventory);
		utils::xml_add_text_node(node, "new_player_progress", newPlayerProgress);
		utils::xml_add_text_node(node, "cashout_bonus_time", cashoutBonusTime);
		utils::xml_add_text_node(node, "star_level", starLevel);
		utils::xml_add_text_node(node, "unlock_catalysts", unlockCatalysts);
		utils::xml_add_text_node(node, "unlock_diagonal_catalysts", unlockDiagonalCatalysts);
		utils::xml_add_text_node(node, "unlock_fuel_tanks", unlockFuelTanks);
		utils::xml_add_text_node(node, "unlock_inventory", unlockInventory);
		utils::xml_add_text_node(node, "unlock_pve_decks", unlockPveDecks);
		utils::xml_add_text_node(node, "unlock_pvp_decks", unlockPvpDecks);
		utils::xml_add_text_node(node, "unlock_stats", unlockStats);
		utils::xml_add_text_node(node, "unlock_inventory_identify", unlockInventoryIdentify);
		utils::xml_add_text_node(node, "unlock_editor_flair_slots", unlockEditorFlairSlots);
		utils::xml_add_text_node(node, "upsell", upsell);
		utils::xml_add_text_node(node, "xp", xp);
		utils::xml_add_text_node(node, "grant_all_access", grantAllAccess ? 1 : 0);
		// utils::xml_add_text_node(node, "grant_online_access", grantOnlineAccess ? 1 : 0);
		utils::xml_add_text_node(node, "cap_level", capLevel);
		utils::xml_add_text_node(node, "cap_progression", capProgression);
	}

	void Account::WritePublic(pugi::xml_node& node) const {
		utils::xml_add_text_node(node, "tutorial_completed", tutorialCompleted ? "Y" : "N");
		utils::xml_add_text_node(node, "chain_progression", chainProgression);
		utils::xml_add_text_node(node, "default_deck_pve_id", defaultDeckPveId);
		utils::xml_add_text_node(node, "default_deck_pvp_id", defaultDeckPveId);
		utils::xml_add_text_node(node, "level", level);
		utils::xml_add_text_node(node, "avatar_id", avatarId);
		utils::xml_add_text_node(node, "blaze_id", id);
		utils::xml_add_text_node(node, "id", id);
		utils::xml_add_text_node(node, "star_level", starLevel);
		utils::xml_add_text_node(node, "unlock_pvp_decks", unlockPvpDecks); // A party plays PvP only when all may (0x51B930)
		utils::xml_add_text_node(node, "xp", xp);
	}

	// Feed
	void Feed::Read(const pugi::xml_node& node) {
		auto feed = node.child("feed");
		if (!feed) {
			return;
		}

		auto items = feed.child("items");
		if (!items) {
			return;
		}

		for (const auto& item : items) {
			decltype(auto) feedItem = mItems.emplace_back();
			feedItem.accountId = utils::xml_get_text_node<uint32_t>(item, "account_id");
			feedItem.id = utils::xml_get_text_node<uint32_t>(item, "id");

			auto messageId = utils::xml_get_text_node<FeedMessageType>(item, "message_id");
			switch (messageId) {
				case FeedMessageType::Friend: // metadata = friend account id
				case FeedMessageType::Creature: // metadata = creature_id;localized_name_id
				case FeedMessageType::Upgrade: // metadata = maybe upgrade id?
					feedItem.messageId = messageId;
					break;
			}

			feedItem.metadata = utils::xml_get_text_node(item, "metadata");
			feedItem.name = utils::xml_get_text_node(item, "name");
			feedItem.timestamp = utils::xml_get_text_node<uint64_t>(item, "time");
		}
	}

	void Feed::Write(pugi::xml_node& node) const {
		auto feed = node.append_child("feed");
		if (mItems.empty()) {
			return;
		}

		auto items = feed.append_child("items");
		for (const auto& feedItem : mItems) {
			auto item = items.append_child("item");
			utils::xml_add_text_node(item, "account_id", feedItem.accountId);
			utils::xml_add_text_node(item, "id", feedItem.id);
			utils::xml_add_text_node(item, "message_id", feedItem.messageId);
			utils::xml_add_text_node(item, "metadata", feedItem.metadata);
			utils::xml_add_text_node(item, "name", feedItem.name);
			utils::xml_add_text_node(item, "time", feedItem.timestamp);
		}
	}

	// User
	User::User(const std::string& username) : mUsername(username) {
		// Empty
	}

	User::User(const std::string& name, const std::string& username, const std::string& password) : mName(name), mUsername(username), mPassword(password) {
		// Empty
	}

	User::~User() {
		// Empty
	}

	void User::LeaveGame(uint32_t gameId) {
		const auto lock = Lock();
		if (mGame && mGame->GetId() == gameId) {
			mGame = nullptr;
		}
	}

	bool User::UpdateState(uint32_t newState) {
		if (mState != newState) {
			mState = newState;
			return true;
		}
		return false;
	}

	CreaturePtr User::GetCreatureById(uint32_t id) const {
		for (const auto& creature : mCreatures) {
			if (creature->GetId() == id) {
				return creature;
			}
		}
		return nullptr;
	}

	uint32_t User::UnlockCreature(uint32_t templateId) {
		if (const auto owned = FindHero(templateId)) {
			return owned->GetId(); // Such as one that the host has given them. The game takes 0 for a hero, too
		}
		if (mAccount.creatureRewards == 0) {
			return 0;
		}
		const auto id = mCreatures.Add(templateId);
		if (id != 0) { // One that this server does not know costs nothing
			mAccount.creatureRewards--;
		}
		return id;
	}

	CreaturePtr User::FindHero(uint32_t templateId) const {
		const auto hero = std::ranges::find_if(mCreatures, [templateId](const auto& creature) { return creature->GetNoun() == templateId; });
		return hero != mCreatures.end() ? *hero : nullptr;
	}

	bool User::IsInSquad(uint32_t heroId) const {
		return std::ranges::any_of(mSquads, [heroId](const auto& squad) { return std::ranges::contains(squad->GetCreatureIds(), heroId); });
	}

	ChangeAnswer User::GiveHero(uint32_t templateId) {
		if (FindHero(templateId)) {
			return ChangeAnswer::Owned;
		}
		return mCreatures.Add(templateId) != 0 ? ChangeAnswer::Done : ChangeAnswer::Unknown;
	}

	ChangeAnswer User::GiveHeroPick() {
		constexpr uint32_t most = 100; // As many as there are heroes
		if (mAccount.creatureRewards >= most) {
			return ChangeAnswer::Full;
		}
		++mAccount.creatureRewards;
		return ChangeAnswer::Done;
	}

	ChangeAnswer User::TakeHero(uint32_t templateId) {
		const auto hero = FindHero(templateId);
		if (!hero) {
			return ChangeAnswer::NotThere;
		}
		if (std::ranges::distance(mCreatures) < 2) {
			return ChangeAnswer::Last;
		}
		if (IsInMatch()) {
			return ChangeAnswer::Later;
		}
		mParts.Equip(hero->GetId(), {});
		mCreatures.Remove(hero->GetId());
		for (const auto& squad : mSquads) {
			auto ids = squad->GetCreatureIds();
			const auto place = std::ranges::find(ids, hero->GetId());
			if (place == ids.end()) {
				continue;
			}
			const auto other = std::ranges::find_if(mCreatures, [this](const auto& creature) { return !IsInSquad(creature->GetId()); });
			*place = other != mCreatures.end() ? (*other)->GetId() : 0;
			squad->SetCreatureIds(ids);
		}
		return ChangeAnswer::Done;
	}

	bool User::GiveItem(const Part& part) {
		if (!Vendor::HasRoom(mParts, { .inventorySize = mAccount.unlockInventory })) {
			return false;
		}
		mParts.AddPart(part);
		return true;
	}

	const std::vector<SquadPtr>& User::GetSquads() const {
		return mSquads;
	}

	SquadPtr User::GetSquadById(uint32_t id) const {
		for (const auto& squad : mSquads) {
			if (squad->GetId() == id) {
				return squad;
			}
		}
		return nullptr;
	}

	SquadPtr User::GetPlayableSquad(uint32_t id) const {
		// Its heroes may all be ones that this server does not know (Creatures::mUnknown)
		const auto isPlayable = [this](const SquadPtr& squad) {
			return std::ranges::any_of(squad->GetCreatureIds(), [this](uint32_t heroId) { return GetCreatureById(heroId) != nullptr; });
		};
		if (const auto squad = GetSquadById(id); squad && isPlayable(squad)) {
			return squad;
		}
		const auto other = std::ranges::find_if(mSquads, isPlayable);
		return other != mSquads.end() ? *other : nullptr;
	}

	void User::ResetSquads() {
		mSquads.clear();
		for (uint32_t id = 1; id <= Squad::count; ++id) {
			mSquads.push_back(std::make_shared<Squad>(id));
		}
	}

	void User::SetSquads(std::span<const uint32_t> heroIds, uint32_t activeSquad) {
		size_t place = 0;
		for (const auto& squad : mSquads) {
			for (uint8_t index = 0; index < Squad::places && place < heroIds.size(); ++index, ++place) {
				const auto heroId = heroIds[place];
				squad->SetCreatureId(index, mCreatures.Get(heroId) ? heroId : 0);
			}
		}
		if (GetSquadById(activeSquad)) {
			mAccount.defaultDeckPveId = activeSquad;
		}
	}

	void User::AddPart(Part part) {
		mParts.AddPart(part);
	}

	void User::TakePart(Part part) {
		Buyer owner { .dna = mAccount.dna, .inventorySize = mAccount.unlockInventory };
		Vendor::SellIfNoRoom(part, mParts, owner);
		mAccount.dna = owner.dna;
		mParts.AddPart(std::move(part));
	}

	// Storage
	bool User::Logout() {
		// A match holds this record, also one that has not noticed yet that the player is gone, and one that keeps their
		// place. Read again from the file it would be another one, and the last of the two to be saved would win.
		if (!IsInMatch()) {
			SporeNet::Get().GetUserManager().RemoveUser(mUsername);
		}
		return Save();
	}

	bool User::Load() {
		const auto lock = Lock();
		std::string filepath = Game::Config::Get(Game::CONFIG_STORAGE_PATH) + "user/" + mUsername + ".xml";

		pugi::xml_document document;
		if (!document.load_file(filepath.c_str())) {
			return false;
		}

		const auto docUser = document.child("user");
		if (docUser) {
			mName = utils::xml_get_text_node(docUser, "name");
			mPassword = utils::xml_get_text_node(docUser, "password"); // Hash this later?

			mAccount.Read(docUser);
			mCreatures.Read(docUser);
			if (auto docSquads = docUser.child("squads")) {
				for (const auto& docSquad : docSquads) {
					auto squad = std::make_shared<Squad>();
					if (squad->Read(docSquad) && squad->GetId() <= Squad::count) { // Accounts of December 2026 have a fourth, for PvP
						mSquads.push_back(std::move(squad));
					}
				}
			}

			mContacts.Read(docUser);
			mFeed.Read(docUser);
			mStats.Read(docUser);
			mParts.Read(docUser);
			mReceipts.Read(docUser);
			mParts.ForgetSold();
		}

		return static_cast<bool>(docUser);
	}

	bool User::Save() {
		if (mIsBot) {
			return true;
		}
		const auto lock = Lock();
		const std::string folder = Game::Config::Get(Game::CONFIG_STORAGE_PATH) + "user/";
		const std::string filepath = folder + mUsername + ".xml";

		pugi::xml_document document;
		if (auto docUser = document.append_child("user")) {
			utils::xml_add_text_node(docUser, "name", mName);
			utils::xml_add_text_node(docUser, "password", mPassword);

			if (auto docAccount = docUser.append_child("account")) {
				// The door takes no save with more (SaveCheck.cs), and nobody can spend it
				constexpr uint32_t mostDna = 1'000'000'000;
				mAccount.dna = std::min(mAccount.dna, mostDna);
				mAccount.Write(docAccount);
			}

			mCreatures.Write(docUser);
			if (auto docSquads = docUser.append_child("squads")) {
				for (const auto& squad : mSquads) {
					squad->Write(docSquads);
				}
			}

			mContacts.Write(docUser);
			mFeed.Write(docUser);
			mStats.Write(docUser);
			mParts.Write(docUser);
			mReceipts.Write(docUser);
		}

		// Written beside the old file first, so a server that is closed meanwhile leaves the account whole.
		std::error_code error;
		std::filesystem::create_directories(folder, error);
		const std::string unfinished = filepath + ".new";
		if (!document.save_file(unfinished.c_str(), "\t", 1U, pugi::encoding_latin1)) {
			return false;
		}
		std::filesystem::rename(unfinished, filepath, error);
		return !error;
	}

	void User::WriteAccountAPI(pugi::xml_node& node) const {
		mAccount.Write(node);
	}

	void User::WriteCreaturesAPI(pugi::xml_node& node) const {
		// TODO: 
	}

	void User::WriteSquadsAPI(pugi::xml_node& node) const {
		// Also known as "decks" internally
		auto decks = node.append_child("decks");
		for (const auto& squad : mSquads) {
			const auto id = squad->GetId();
			auto deck = decks.append_child("deck");
			utils::xml_add_text_node(deck, "name", "Squad " + std::to_string(id));
			utils::xml_add_text_node(deck, "category", "pve");
			utils::xml_add_text_node(deck, "id", id);
			utils::xml_add_text_node(deck, "slot", id);
			utils::xml_add_text_node(deck, "locked", squad->IsLocked(mAccount.unlockPveDecks) ? 1 : 0);

			// The client fills the places in order, so an empty one needs a node too.
			auto heroes = deck.append_child("creatures");
			for (const auto heroId : squad->GetCreatureIds()) {
				const auto hero = mCreatures.Get(heroId);
				auto heroNode = heroes.append_child("creature");
				utils::xml_add_text_node(heroNode, "id", hero ? hero->GetId() : 0);
				utils::xml_add_text_node(heroNode, "noun_id", hero ? hero->GetNoun() : 0);
				if (hero) {
					utils::xml_add_text_node(heroNode, "name", hero->GetName());
					utils::xml_add_text_node(heroNode, "version", hero->GetLook().version);
					utils::xml_add_text_node(heroNode, "gear_score", hero->GetGearScore());
					utils::xml_add_text_node(heroNode, "item_points", hero->GetItemPoints());
				}
			}
		}
	}

	// UserManager
	UserPtr UserManager::SignUp(const std::string& name, const std::string& username, const std::string& password) {
		const std::scoped_lock lock(mMutex);
		if (!IsAccountName(username)) {
			throw std::runtime_error("This is no valid e-mail");
		}

		UserPtr user;

		auto it = sUsersByEmail.find(username);
		if (it != sUsersByEmail.end()) {
			throw std::runtime_error("There is already a registered user with that e-mail");
		}
		else {
			user = std::make_shared<User>(name, username, password);

			// Any two saves may meet on one server, so no two should have the same number.
			std::random_device random;
			user->get_account().id = std::uniform_int_distribution<uint32_t>(1, std::numeric_limits<int32_t>::max())(random);

			std::string filepath = Game::Config::Get(Game::CONFIG_STORAGE_PATH) + "user/" + username + ".xml";
			if (std::filesystem::exists(filepath)) {
				throw std::runtime_error("There is already a registered user with that e-mail");
			}

			if (!user->Save()) {
				throw std::runtime_error("Failed to save new user");
			}
		}

		return user;
	}
	std::tuple<UserPtr, bool, bool> UserManager::Login(const std::string& username, const std::string& password) {
		const std::scoped_lock lock(mMutex);

		// Still signed in after a client that ended without signing out. That is no reason to skip the password.
		const bool wasSignedIn = GetUserByEmail(username) != nullptr;

		auto user = wasSignedIn ? GetUserByEmail(username) : Read(username);
		// An account without a password is the launcher's: only a ticket opens it.
		const bool matches = user && !password.empty() && user->get_password() == password;
		if (matches && !wasSignedIn) {
			sUsersByEmail.emplace(username, user);
		}
		return std::make_tuple(user, matches && !wasSignedIn, matches && wasSignedIn);
	}

	UserPtr UserManager::Open(const std::string& username) {
		const std::scoped_lock lock(mMutex);
		if (auto user = GetUserByEmail(username)) {
			return user;
		}
		auto user = Read(username);
		if (user) {
			sUsersByEmail.emplace(username, user);
		}
		return user;
	}

	UserPtr UserManager::Peek(const std::string& username) const {
		const std::scoped_lock lock(mMutex);
		const auto user = GetUserByEmail(username);
		return user ? user : Read(username);
	}

	void UserManager::AddNews(const std::string& username, const std::string& text) {
		constexpr size_t most = 10;
		const std::scoped_lock lock(mMutex);
		auto& news = mNews[username];
		if (news.size() < most) {
			news.push_back(text);
		}
	}

	std::vector<std::string> UserManager::TakeNews(const std::string& username) {
		const std::scoped_lock lock(mMutex);
		auto news = mNews.extract(username);
		return news.empty() ? std::vector<std::string>() : std::move(news.mapped());
	}

	UserPtr UserManager::AddBot(const std::string& name) {
		const std::scoped_lock lock(mMutex);
		// No account can have such a name, so nobody signs in with it.
		const auto username = "?" + name;
		auto user = std::make_shared<User>(name, username, "");
		user->mIsBot = true;
		std::random_device random;
		do {
			user->get_account().id = std::uniform_int_distribution<uint32_t>(1, std::numeric_limits<int32_t>::max())(random);
		} while (GetUserById(user->get_id()));
		sUsersByEmail.emplace(username, user);
		return user;
	}

	UserPtr UserManager::Read(const std::string& username) {
		auto user = std::make_shared<User>(username);
		return IsAccountName(username) && user->Load() ? user : nullptr;
	}

	void UserManager::AddTicket(const SignInTicket& ticket) {
		const std::scoped_lock lock(mMutex);
		mTickets.Add(ticket, std::chrono::steady_clock::now());
	}

	void UserManager::SetPicture(const std::string& username, uint32_t picture) {
		const std::scoped_lock lock(mMutex);
		mTickets.SetPicture(username, picture);
	}

	void UserManager::SetShowsNewItems(const std::string& username, bool shows) {
		const std::scoped_lock lock(mMutex);
		mTickets.SetShowsNewItems(username, shows);
	}

	std::optional<SignInTicket> UserManager::UseTicket(const std::string& username, const std::string& code) {
		const std::scoped_lock lock(mMutex);
		return mTickets.Use(username, code, std::chrono::steady_clock::now());
	}

	std::vector<UserPtr> UserManager::GetUsers() const {
		const std::scoped_lock lock(mMutex);
		// Cache this somewhere
		std::vector<UserPtr> result;
		for (const auto& [_, user] : sUsersByEmail) {
			result.push_back(user);
		}
		return result;
	}

	UserPtr UserManager::GetUserById(int64_t id) const {
		const std::scoped_lock lock(mMutex);
		for (const auto& [_, user] : sUsersByEmail) {
			if (user->get_id() == id) {
				return user;
			}
		}
		return nullptr;
	}

	UserPtr UserManager::GetUserByName(const std::string& name) const {
		const std::scoped_lock lock(mMutex);
		for (const auto& [_, user] : sUsersByEmail) {
			if (utils::string_iequals(user->get_name(), name)) {
				return user;
			}
		}
		return nullptr;
	}

	UserPtr UserManager::GetUserByEmail(const std::string& username) const {
		const std::scoped_lock lock(mMutex);
		if (auto it = sUsersByEmail.find(username); it != sUsersByEmail.end()) {
			return it->second;
		}
		return nullptr;
	}

	UserPtr UserManager::GetUserByAuthToken(const std::string& authToken) const {
		const std::scoped_lock lock(mMutex);
		for (const auto& [_, user] : sUsersByEmail) {
			if (!authToken.empty() && user->get_auth_token() == authToken) {
				return user;
			}
		}
		return nullptr;
	}

	void UserManager::RemoveUser(const std::string& email) {
		const std::scoped_lock lock(mMutex);
		auto it = sUsersByEmail.find(email);
		if (it != sUsersByEmail.end()) {
			sUsersByEmail.erase(it);
		}
	}
}
