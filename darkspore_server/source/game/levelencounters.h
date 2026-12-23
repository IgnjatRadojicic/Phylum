#ifndef _GAME_LEVELENCOUNTERS_HEADER
#define _GAME_LEVELENCOUNTERS_HEADER

// Include
#include "hordewaves.h"
#include "levelevents.h"
#include "leveltrigger.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// Game
namespace Game {
	class EnemySpawner;
	class Instance;
	class Level;
	class Marker;

	// LevelEncounters
	// What happens in a level when a hero gets somewhere: hordes, the doors that close for them, and the
	// gates that throw a hero back in. Run by the level's own triggers and listeners; each names an engine
	// function, and the ones done here are those of the client (docs/director.md).
	class LevelEncounters {
		public:
			LevelEncounters(Instance& game, EnemySpawner& spawner);

			// Once the level's objects are in the world.
			void Load(const Level& level);
			void Update();

			bool IsHordeActive() const;

		private:
			struct PlacedTrigger {
				LevelTrigger trigger;
				std::function<void(uint32_t hero)> onEnter;
			};

			struct Horde {
				HordeWaves waves;
				float budget = 0.f;
				std::string deathEvent;
				std::vector<glm::vec3> points {};
				std::vector<uint32_t> enemies {}; // Of the wave now
			};

			void AddHordeTrigger(const Marker& marker);
			void AddListener(const Marker& marker, const EventListenerData& listener);

			void StartHorde(const SpawnTriggerData& data);
			void UpdateHorde(Horde& horde, uint64_t now);

			void MoveDoor(uint32_t markerId, bool isOpen);
			void OpenGate(const Marker& marker);
			void ThrowBack(uint32_t hero, uint32_t destinationMarkerId);

			std::vector<LevelTrigger::Visitor> GetVisitors() const;
			bool IsAlive(uint32_t enemy) const;

		private:
			Instance& mGame;
			EnemySpawner& mSpawner;
			LevelEvents mEvents;
			std::map<uint32_t, PlacedTrigger> mTriggers; // By marker
			std::map<uint32_t, uint32_t> mDoors;         // The object of each marker
			std::vector<Horde> mHordes;                  // Those going on
	};
}

#endif
