
#ifndef _GAME_ABILITYSCRIPTS_HEADER
#define _GAME_ABILITYSCRIPTS_HEADER

// Include
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

struct lua_State;

// Game
namespace Game {
	// AbilityScripts
	// What the abilities' scripts say about them on the ship: their names, and the numbers in their descriptions. In a level
	// they run in the level's own Lua. Here they run once in a state of their own, where nearly everything they ask the
	// game for leads nowhere.
	class AbilityScripts {
		public:
			struct Text {
				uint32_t table = 0;
				uint32_t name = 0;
				uint32_t description = 0;
			};

			// The hero whose numbers are asked for.
			struct Hero {
				float weaponMin = 0;
				float weaponMax = 0;
				// By the name in the scripts' nAttributeType, such as "Dexterity". Without a name the hero's main one.
				std::function<float(const std::string& attribute)> attribute;
			};

			// How its numbers grow, and which one stands beside its name.
			struct Traits {
				float damageCoefficient = 0;
				float healingCoefficient = 0;
				std::string scalingAttribute; // Empty: the hero's main one
				std::string shownAs;          // In nAbilityPrimaryStat, such as "Duration"
				std::string shownFrom;        // The ability it is taken from, empty for its own
			};

			AbilityScripts();

			// All abilities and modifiers of the game, read when first asked for.
			static const AbilityScripts& Instance();

			// False if the script failed. What it registered before that counts.
			bool Read(const std::string& script);

			// Null for one without a text.
			const Text* Find(uint32_t ability) const;

			Traits GetTraits(uint32_t ability) const;

			// What stands for ~token~ in its description at the first rank, before the hero's stats add to it.
			std::optional<float> GetNumber(uint32_t ability, const std::string& token, const Hero& hero) const;

		private:
			static int Register(lua_State* L);

			// Puts a function of ours and the ability on the stack.
			void Ask(const char* function, uint32_t ability) const;

		private:
			struct Closer {
				void operator()(lua_State* L) const;
			};

			std::unique_ptr<lua_State, Closer> mState;
			// Its place must not change: the scripts' state writes to it.
			std::unique_ptr<std::unordered_map<uint32_t, Text>> mTexts;
			std::unique_ptr<std::mutex> mAsking; // The state answers one at a time
	};
}

#endif
