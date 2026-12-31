
#ifndef _SPORENET_USER_HEADER
#define _SPORENET_USER_HEADER

// Include
#include "predefined.h"

#include "account.h"
#include "contacts.h"
#include "creature.h"
#include "part.h"
#include "playerstats.h"
#include "squad.h"
#include "room.h"
#include "signintickets.h"

#include "game/instance.h"

#include "blaze/functions.h"

#include <atomic>
#include <mutex>
#include <cstdint>
#include <string>
#include <map>
#include <optional>
#include <span>
#include <pugixml.hpp>

// SporeNet
namespace SporeNet {
	// FeedMessageType
	enum class FeedMessageType : uint32_t {
		Friend = 1,
		Creature = 2,
		Upgrade = 3
	};

	// FeedItem
	struct FeedItem {
		std::string metadata;
		std::string name;

		uint64_t timestamp; // time in seconds?

		uint32_t accountId;
		uint32_t id;

		FeedMessageType messageId;
	};

	// Feed
	class Feed {
		public:
			decltype(auto) begin() { return mItems.begin(); }
			decltype(auto) begin() const { return mItems.begin(); }
			decltype(auto) end() { return mItems.end(); }
			decltype(auto) end() const { return mItems.end(); }

			auto& data() { return mItems; }
			const auto& data() const { return mItems; }

			void Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

			void Add(FeedItem&& item);

		private:
			std::vector<FeedItem> mItems;
	};

	// User
	class User {
		public:
			User(const std::string& username);
			User(const std::string& name, const std::string& username, const std::string& password);
			~User();

			//
			auto& get_account() { return mAccount; }
			const auto& get_account() const { return mAccount; }

			auto& get_creatures() { return mCreatures; }
			const auto& get_creatures() const { return mCreatures; }

			auto& get_squads() { return mSquads; }
			const auto& get_squads() const { return mSquads; }

			auto& get_feed() { return mFeed; }
			const auto& get_feed() const { return mFeed; }

			auto& get_stats() { return mStats; }
			const auto& get_stats() const { return mStats; }

			auto& get_parts() { return mParts; }
			const auto& get_parts() const { return mParts; }

			auto& GetContacts() { return mContacts; }
			const auto& GetContacts() const { return mContacts; }

			const std::string& get_auth_token() const { return mAuthToken; }
			void set_auth_token(const std::string& authToken) { mAuthToken = authToken; }

			const Game::InstancePtr& get_game() const { return mGame; }
			void set_game(const Game::InstancePtr& game) { const auto lock = Lock(); mGame = game; }
			// Does nothing for one who is in another match by now.
			void LeaveGame(uint32_t gameId);

			auto get_id() const { return mAccount.id; }

			const auto& get_username() const { return mUsername; }
			const auto& get_password() const { return mPassword; }
			const auto& get_name() const { return mName; }
			void set_name(const std::string& name) { const auto lock = Lock(); mName = name; }

			// Played by the server, for as long as it runs: nothing of it is ever saved.
			bool IsBot() const { return mIsBot; }

			bool UpdateState(uint32_t newState);

			// Blaze
			auto& get_extended_data() { return mExtendedData; }
			const auto& get_extended_data() const { return mExtendedData; }

			// Creature
			CreaturePtr GetCreatureById(uint32_t id) const;

			// Pays with one of the picks that the player has. One they have already costs nothing.
			uint32_t UnlockCreature(uint32_t templateId);

			// What the host gives and takes. The game knows its heroes from the sign-in only, and shows a taken one until then.
			ChangeAnswer GiveHero(uint32_t templateId);
			ChangeAnswer GiveHeroPick();
			// One who is in no squad takes their place, and what they wear goes back into the bag.
			ChangeAnswer TakeHero(uint32_t templateId);
			// False if there is no room.
			bool GiveItem(const Part& part);

			auto& GetReceipts() { return mReceipts; }

			// Whether their game has names for our new items. Their launcher says so at each sign-in; it is not in the save.
			bool ShowsNewItems() const { return mShowsNewItems; }
			void SetShowsNewItems(bool shows) { mShowsNewItems = shows; }

			// Squads
			const std::vector<SquadPtr>& GetSquads() const;

			SquadPtr GetSquadById(uint32_t id) const;
			// That one, or if it has no heroes the first that has. Nothing without any.
			SquadPtr GetPlayableSquad(uint32_t id) const;

			void ResetSquads();

			// As the hero room sends it: the heroes of all squads, one squad after the other, with 0 for an empty place. A hero
			// the player does not have leaves its place empty.
			void SetSquads(std::span<const uint32_t> heroIds, uint32_t activeSquad);

			// Parts
			void AddPart(Part part);
			// An item found in a level.
			void TakePart(Part part);

			// Auth
			bool Logout(); // Whether the progress is saved

			// Held while the account is read or changed: the running game does so on its own thread, the web server on
			// another. Keep it short, and ask for nothing else that waits meanwhile.
			[[nodiscard]] std::unique_lock<std::recursive_mutex> Lock() const { return std::unique_lock(mMutex); }
			// For those who need two accounts at once.
			std::recursive_mutex& GetMutex() const { return mMutex; }

			// The match that keeps their place after a broken connection, or 0. For any thread.
			uint32_t GetKeptGame() const { const auto lock = Lock(); return mAccount.currentGameId; }
			void SetKeptGame(uint32_t gameId) { const auto lock = Lock(); mAccount.currentGameId = gameId; }

			// In a match, or with a place kept in one. For any thread.
			bool IsInMatch() const { const auto lock = Lock(); return mGame || mAccount.currentGameId != 0; }

			// Storage
			bool Load();
			bool Save();

			// WebAPI
			void WriteAccountAPI(pugi::xml_node& node) const;
			void WriteCreaturesAPI(pugi::xml_node& node) const;
			void WriteSquadsAPI(pugi::xml_node& node) const;

		private:
			CreaturePtr FindHero(uint32_t templateId) const;
			bool IsInSquad(uint32_t heroId) const;

		private:
			mutable std::recursive_mutex mMutex;

			Account mAccount;

			Contacts mContacts;
			std::vector<SquadPtr> mSquads;

			Creatures mCreatures;
			Feed mFeed;
			PlayerStats mStats;
			Parts mParts;
			ChangeReceipts mReceipts;
			std::atomic<bool> mShowsNewItems = false;

			std::string mUsername;
			std::string mPassword;
			std::string mName;
			std::string mAuthToken;

			Game::InstancePtr mGame;

			uint32_t mId = 0;
			uint32_t mState = 0;
			bool mIsBot = false;

			friend class UserManager;

			// Blaze server data
			Blaze::UserSessionExtendedData mExtendedData;
	};

	// UserManager
	class UserManager {
		public:
			UserPtr SignUp(const std::string& name, const std::string& username, const std::string& password);
			std::tuple<UserPtr, bool, bool> Login(const std::string& username, const std::string& password);

			// Signs in without a password, for who has shown a ticket. Null without a save that can be read.
			UserPtr Open(const std::string& username);
			// The account of somebody who may not be signed in. Not kept then: whoever changes it has to save it.
			UserPtr Peek(const std::string& username) const;

			// What to tell a player as soon as they have signed in.
			void AddNews(const std::string& username, const std::string& text);
			std::vector<std::string> TakeNews(const std::string& username);

			// An account that is in memory only, for a bot.
			UserPtr AddBot(const std::string& name);

			void AddTicket(const SignInTicket& ticket);
			void SetPicture(const std::string& username, uint32_t picture);
			void SetShowsNewItems(const std::string& username, bool shows);
			std::optional<SignInTicket> UseTicket(const std::string& username, const std::string& code);

			std::vector<UserPtr> GetUsers() const;

			UserPtr GetUserById(int64_t id) const;
			// By the name the other players see, in any case.
			UserPtr GetUserByName(const std::string& name) const;
			UserPtr GetUserByEmail(const std::string& username) const;
			UserPtr GetUserByAuthToken(const std::string& authToken) const;

		private:
			void RemoveUser(const std::string& username);
			static UserPtr Read(const std::string& username);

		private:
			mutable std::recursive_mutex mMutex;
			std::map<std::string, UserPtr> sUsersByEmail;
			SignInTickets mTickets;
			std::map<std::string, std::vector<std::string>> mNews;

			friend class User;
	};
}

#endif
