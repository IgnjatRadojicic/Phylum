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

			// One wave of a horde, spread over its spawn points and after the squad at once.
			std::vector<uint32_t> SpawnHordeWave(const std::vector<glm::vec3>& points, float budget);

			const EnemyRoster& GetRoster() const;

			// The enemy that ends the level, and whether it is a captain or the planet's boss.
			struct Leader {
				uint32_t noun = 0;
				bool isCaptain = false;
			};
			const Leader& GetLeader() const;
			// 0 when the level has none.
			uint32_t SpawnLeader(const glm::vec3& position);

		private:
			// The ids of those that came.
			std::vector<uint32_t> Spawn(const std::vector<uint32_t>& nouns, const glm::vec3& point);
			void SendAfterSquad(uint32_t enemy) const;
			glm::vec3 FindSpot(const glm::vec3& point, float radius, const std::vector<glm::vec4>& taken);
			bool IsSquadDoingWell() const;

			float Roll();

		private:
			Instance& mGame;
			EnemyRoster mRoster;
			Leader mLeader;
			EnemyDirector mDirector;
			SpawnPoints mPoints;
			std::mt19937 mRandom;
			uint32_t mDifficulty = 0;
			uint64_t mNextUpdate = 0;
	};
}

#endif
