
#ifndef _GAME_NEWPLAYER_HEADER
#define _GAME_NEWPLAYER_HEADER

// Include
#include <memory>
#include <string>

// SporeNet
namespace SporeNet {
	class User;
}

// Game
namespace Game {
	// NewPlayer
	// What a new account has: two heroes and the tutorial before it. With TEST_EVERYTHING_UNLOCKED on in the
	// server config, the tutorial is over and every hero, part and upgrade is there from the start.
	class NewPlayer {
		public:
			static void SetUp(SporeNet::User& user);
			// Makes and saves a new account. Throws std::runtime_error if there is one or the name will not do.
			static std::shared_ptr<SporeNet::User> Register(const std::string& name, const std::string& username, const std::string& password);

			// The client plays the tutorial for as long as this is so.
			static bool IsInTutorial(const SporeNet::User& user);
			// Gives what the tutorial is worth. Nothing for one who plays it again.
			static void FinishTutorial(SporeNet::User& user);
			// At the login: the lesson on the ship that they left at.
			static void ResumeLessons(SporeNet::User& user);

		private:
			static void GiveStart(SporeNet::User& user);
			static void GiveEverything(SporeNet::User& user);
	};
}

#endif
