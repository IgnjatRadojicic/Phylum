
#ifndef _GAME_NEWPLAYER_HEADER
#define _GAME_NEWPLAYER_HEADER

// SporeNet
namespace SporeNet {
	class User;
}

// Game
namespace Game {
	// NewPlayer
	// What a new account has. A player starts as one who has just finished the tutorial. With
	// TEST_EVERYTHING_UNLOCKED on in the server config, every hero, part and upgrade is there from the start.
	class NewPlayer {
		public:
			static void SetUp(SporeNet::User& user);

		private:
			static void GiveStart(SporeNet::User& user);
			static void GiveEverything(SporeNet::User& user);
	};
}

#endif
