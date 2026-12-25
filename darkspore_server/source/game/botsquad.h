
#ifndef _GAME_BOTSQUAD_HEADER
#define _GAME_BOTSQUAD_HEADER

// Include
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// Game
namespace Game {
	// BotSquad
	// Which of its heroes a bot takes. Enemies deal double damage to heroes of their own type, so those stay at home, and the
	// squad is a mix of roles and types. Where several are as good, chance decides.
	class BotSquad {
		public:
			struct Hero {
				uint32_t type = 0; // The creature type, as the nouns have it
				uint32_t role = 0; // Ravager, sentinel or tempest
			};

			// A number below the given one.
			using Random = std::function<size_t(size_t)>;

			// Their places in `heroes`, at most `count`. `enemyTypes` has one entry for each kind of enemy, so a type that more
			// kinds have counts for more. Nothing in it when nobody knows who comes.
			static std::vector<size_t> Pick(std::span<const Hero> heroes, std::span<const uint32_t> enemyTypes, size_t count, const Random& random);
	};
}

#endif
