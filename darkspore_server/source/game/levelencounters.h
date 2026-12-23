#ifndef _GAME_LEVELENCOUNTERS_HEADER
#define _GAME_LEVELENCOUNTERS_HEADER

// Include
#include "hordewaves.h"
#include "levelevents.h"
#include "leveltrigger.h"
#include "serverevent.h"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Game
namespace Game {
	class EnemySpawner;
	class Instance;
	class Level;
	class Marker;
	class Object;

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
			void ObjectDied(const Object& object);

			bool IsHordeActive() const;
			// The boss's own script can name another in its place (the Scaldron boss's second form), or nobody
			// for now, and then the fight goes on.
			void SetBoss(uint32_t boss);
			bool IsBossDead() const { return mIsBossDead; }
			// The horde or boss of a marker, for a script that runs first.
			void StartSpawn(uint32_t markerId);

		private:
			struct PlacedTrigger {
				LevelTrigger trigger;
				std::function<void(uint32_t hero)> onEnter;
			};

			struct BossFight {
				uint32_t boss = 0;
				bool isCaptain = false;
				std::string deathEvent;
			};

			struct Horde {
				HordeWaves waves;
				float budget = 0.f;
				std::optional<glm::vec3> captainAt {}; // Where the captain comes in with the last wave
				bool isFinale = false; // Wins the level, in the one without a boss
				std::string deathEvent;
				std::vector<glm::vec3> points {};
				std::vector<uint32_t> enemies {}; // Of the wave now
			};

			void AddSpawnTrigger(const Marker& marker);
			void AddScriptTrigger(const Marker& marker);
			void AddListener(const Marker& marker, const EventListenerData& listener);

			void StartHorde(const SpawnTriggerData& data);
			void UpdateHorde(Horde& horde, uint64_t now);

			void StartBossFight(const glm::vec3& position, const SpawnTriggerData& data);
			void BringBoss(const glm::vec3& position, const std::string& deathEvent);
			void Tell(ClientEventID message);
			void UpdateBossFight();
			void WinLevel(const BossFight& fight);

			void MoveDoor(uint32_t markerId, bool isOpen);
			void OpenGate(const Marker& marker);
			void ThrowBack(uint32_t hero, uint32_t destinationMarkerId);

			bool IsAlive(uint32_t enemy) const;

		private:
			Instance& mGame;
			EnemySpawner& mSpawner;
			LevelEvents mEvents;
			std::map<uint32_t, PlacedTrigger> mTriggers; // By marker
			std::map<uint32_t, std::function<void()>> mSpawns; // What each spawn trigger brings
			std::map<uint32_t, uint32_t> mObjects;       // The object of each marker
			std::map<uint32_t, std::string> mDeathEvents; // Of the objects that have one, by marker
			std::vector<Horde> mHordes;                  // Those going on
			std::optional<BossFight> mBossFight;         // While the boss lives
			bool mIsBossDead = false;
	};
}

#endif
