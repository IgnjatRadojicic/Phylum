
#ifndef _GAME_ABILITYTEXTS_HEADER
#define _GAME_ABILITYTEXTS_HEADER

// Include
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

struct lua_State;

// Game
namespace Game {
	// AbilityTexts
	// Where the game keeps the name and the description of each ability. Only the abilities' scripts say it, and those run
	// in a level. Here they run once in a state of their own, where everything they ask the game for leads nowhere.
	class AbilityTexts {
		public:
			struct Text {
				uint32_t table = 0;
				uint32_t name = 0;
				uint32_t description = 0;
			};

			AbilityTexts();

			// All abilities and modifiers of the game, read when first asked for.
			static const AbilityTexts& Instance();

			// False if the script failed. What it registered before that counts.
			bool Read(const std::string& script);

			// Null for one without a text.
			const Text* Find(uint32_t ability) const;

		private:
			static int Register(lua_State* L);

		private:
			struct Closer {
				void operator()(lua_State* L) const;
			};
			std::unique_ptr<lua_State, Closer> mState;
			// Its place must not change: the scripts' state writes to it.
			std::unique_ptr<std::unordered_map<uint32_t, Text>> mTexts;
	};
}

#endif
