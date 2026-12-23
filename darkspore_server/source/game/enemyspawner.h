#ifndef _GAME_ENEMYSPAWNER_HEADER
#define _GAME_ENEMYSPAWNER_HEADER

// Include
#include "enemydirector.h"
#include "spawnpoints.h"

#include <glm/glm.hpp>

// Game
namespace Game {
	class Instance;
	class Level;

	// EnemySpawner
	// Fills a level with enemies as the heroes come to them: finds the spawn points in reach, asks the
	// director what they give, and puts it on the ground there.
	class EnemySpawner {
		public:
			explicit EnemySpawner(Instance& game);

			// Chooses the kinds this run uses, from the level's and its planet's.
			void Load(const Level& level, uint32_t difficulty, bool isFirstTime, uint32_t seed);
			void Update();

			const EnemyRoster& GetRoster() const;

		private:
			void Spawn(const std::vector<uint32_t>& nouns, const glm::vec3& point);
			glm::vec3 FindSpot(const glm::vec3& point, float radius, const std::vector<glm::vec4>& taken);
			bool IsSquadDoingWell() const;

			float Roll();

		private:
			Instance& mGame;
			EnemyRoster mRoster;
			EnemyDirector mDirector;
			SpawnPoints mPoints;
			std::mt19937 mRandom;
			uint64_t mNextUpdate = 0;
	};
}

#endif
