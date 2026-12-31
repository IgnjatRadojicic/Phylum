#ifndef _GAME_ENEMYSPAWNER_HEADER
#define _GAME_ENEMYSPAWNER_HEADER

// Include
#include "elites.h"
#include "enemydirector.h"
#include "spawnpoints.h"

#include <glm/glm.hpp>
#include <map>

// Game
namespace Game {
	class Instance;
	class Level;
}

// RakNet
namespace RakNet {
	class ChainVoteData;
}

// Game
namespace Game {

	// EnemySpawner
	// Fills a level with enemies as the heroes come to them: finds the spawn points in reach, asks the
	// director what they give, and puts it on the ground there.
	class EnemySpawner {
		public:
			explicit EnemySpawner(Instance& game);

			// Chooses the kinds this run uses, from the level's and its planet's.
			void Load(const Level& level, const RakNet::ChainVoteData& planet);
			void Update();

			// The enemies that stand in the level from the start. Only the tutorial has any.
			void SpawnPlaced(const Level& level);

			// One wave of a horde, spread over its spawn points and after the squad at once.
			std::vector<uint32_t> SpawnHordeWave(const std::vector<glm::vec3>& points, float budget);

			// What turns the others of its wave into elites, by its own scripts. 0 when it cannot come.
			uint32_t SpawnMutationAgent(const glm::vec3& point);
			// What an enemy gets that has just become an elite.
			void GiveEliteTraits(uint32_t enemy);

			const EnemyRoster& GetRoster() const;

			// The enemy that ends the level, and whether it is a captain or the planet's boss.
			struct Leader {
				uint32_t noun = 0;
				bool isCaptain = false;
			};
			const Leader& GetLeader() const;
			// The kinds and the leader, for the planet's picture on the ship.
			void Describe(RakNet::ChainVoteData& planet) const;

			// The share of the level's enemies that are dead, from 0 to 1. A place nobody came to yet counts
			// as one that lives (0x9fb070).
			float GetKillShare() const;

			// One enemy of a list (a level configuration's id) at a portal, after the squad at once if it
			// is to be angry. 0 when the list has none for this level.
			enum class Rank { Minion, Special };
			uint32_t SpawnFromList(uint32_t list, Rank rank, const glm::vec3& position, bool isAngry);

			// 0 when the level has none.
			uint32_t SpawnLeader(const glm::vec3& position);

		private:
			// The ids of those that came.
			std::vector<uint32_t> Spawn(const std::vector<uint32_t>& nouns, const glm::vec3& point);
			void SendAfterSquad(uint32_t enemy) const;
			EliteDraw DrawElites();
			void MakeElite(uint32_t enemy, bool isSpecial, EliteDraw& elites);
			void GiveEliteTraits(uint32_t enemy, bool isSpecial, EliteDraw& elites);
			glm::vec3 FindSpot(const glm::vec3& point, float radius, const std::vector<glm::vec4>& taken);
			bool IsSquadDoingWell() const;

			float Roll();

		private:
			Instance& mGame;
			EnemyRoster mRoster;
			Leader mLeader;
			EnemyDirector mDirector;
			SpawnPoints mPoints;
			std::vector<uint32_t> mSpawned; // All there ever were
			std::map<uint32_t, EnemyRoster::Pool> mListPools; // By list, because a boss asks for the same few again and again
			std::vector<uint32_t> mEliteAffixes; // Their modifiers
			std::mt19937 mRandom;
			uint32_t mDifficulty = 0;
			uint32_t mStars = 0;
			uint64_t mNextUpdate = 0;
	};
}

#endif
