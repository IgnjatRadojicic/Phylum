
#ifndef _GAME_BOTBRAIN_HEADER
#define _GAME_BOTBRAIN_HEADER

// Include
#include <array>
#include <cstdint>
#include <glm/glm.hpp>
#include <optional>
#include <span>
#include <vector>

// Game
namespace Game {
	// BotBrain
	// Decides what a player without a person does next. It sees what a person would, and gives one order at a time; whether
	// the order is allowed is checked where a person's are. It knows nothing of the match around it (see Bot).
	class BotBrain {
		public:
			// Better ones look more often and choose better. None hits harder or lasts longer than a person with the same hero.
			enum class Skill : uint8_t { Easy, Normal, Hard };

			struct Fighter {
				uint32_t id = 0;
				glm::vec3 position {};
				float radius = 0;
				float health = 1; // Share, 0 to 1
				float mostHealth = 0;
				bool isInSight = true;
			};

			struct Button {
				enum class Use : uint8_t { Attack, Heal, Boost };

				uint8_t index = 0; // As on the ability bar; 0 is the basic attack
				Use use = Use::Attack;
				float range = 0; // 0 when it works around the hero
				bool isReady = false;
				uint32_t cooldown = 0; // ms
			};

			struct Reserve {
				bool canCome = false;
				float health = 0;
			};

			// A blow on its way to this hero, such as an enemy who raises its arm.
			struct Threat {
				glm::vec3 from {};
				uint64_t lands = 0; // ms
			};

			struct View {
				uint64_t now = 0; // ms
				Fighter self;
				bool canAct = true; // Not stunned, thrown or in the middle of a cast
				bool canSwap = true;
				bool canOverdrive = false;
				uint32_t onField = 0;
				std::array<Reserve, 3> squad {};
				std::vector<Fighter> foes; // Only who can be fought now
				std::vector<Fighter> friends;
				std::optional<Fighter> leader; // The person it goes along with. It fights only near them
				std::vector<Button> buttons;
				std::optional<Threat> threat;
			};

			struct Order {
				enum class Kind : uint8_t { Nothing, Walk, Press, Swap, Overdrive };

				Kind kind = Kind::Nothing;
				uint32_t target = 0;  // Whom to press it on, 0 for nobody
				uint8_t index = 0;    // The button, or the hero to swap to
				glm::vec3 place {};   // Where to walk to
			};

			explicit BotBrain(Skill skill);

			// Between two looks it decides nothing, so there is no need to gather a view.
			bool IsLooking(uint64_t now) const;
			Order Decide(const View& view);

		private:
			struct Habits;
			static const Habits& Of(Skill skill);

			std::optional<Order> BringInNext(const View& view) const;
			std::optional<Order> Heal(const View& view) const;
			std::optional<Order> SwapHurt(const View& view) const;
			std::optional<Order> StepAside(const View& view);
			std::optional<Order> Flee(const View& view);
			// Away from the foe for a moment, unless it did so just now.
			std::optional<Order> Retreat(const View& view, const Fighter& foe, float distance);
			bool IsRetreating(const View& view);
			std::optional<Order> UseAbility(const View& view, const Fighter& foe);
			Order Attack(const View& view, const Fighter& foe);
			std::optional<Order> Follow(const View& view) const;
			const Fighter* ChooseFoe(const View& view) const;
			// A crowd, or a foe as strong as itself: worth an Overdrive or an ability with a long wait.
			static bool IsWorthMuch(const View& view, const Fighter& foe);

		private:
			const Habits& mHabits;
			uint64_t mNextLook = 0;
			uint64_t mNextAbility = 0;
			uint64_t mNextStepAside = 0;
			bool mStepsLeft = false;
			uint64_t mNextRetreat = 0;
			uint64_t mRetreatEnd = 0;
			glm::vec3 mLastPlace {}; // Where the last look during a retreat found it
			uint8_t mLastAbility = 0;
	};
}

#endif
