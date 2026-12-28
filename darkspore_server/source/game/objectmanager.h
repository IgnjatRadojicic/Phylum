
#ifndef _GAME_OBJECT_MANAGER_HEADER
#define _GAME_OBJECT_MANAGER_HEADER

// Include
#include "object.h"
#include "octree.h"
#include "lua.h"
#include "level.h"
#include "projectilesweep.h"

#include <functional>

#include <unordered_map>
#include <unordered_set>
#include <set>
#include <optional>
#include <vector>

// Game
namespace Game {
	// ObjectManager
	class ObjectManager {
		public:
			ObjectManager(Instance& game);

			Instance& GetGame();
			const Instance& GetGame() const;

			const std::unordered_set<ObjectPtr>& GetActiveObjects() const;

			// Those a click starts this ability on; all of them when none is given.
			size_t CountInteractables(std::optional<uint32_t> ability) const;
			size_t CountOfType(NpcType type) const;

			ObjectPtr Get(uint32_t id) const;
			ObjectPtr Create(uint32_t noun);
			ObjectPtr Create(const MarkerPtr& marker);

			std::vector<ObjectPtr> GetObjectsInRegion(const BoundingBox& region, const std::vector<NounType>& types) const;
			std::vector<ObjectPtr> GetObjectsInRadius(const BoundingSphere& region, const std::vector<NounType>& types) const;

			// Whose ball (BodySphere) a line crosses, nearest first: beams, laser walls and lightning.
			std::vector<ObjectPtr> GetObjectsAlongLine(const glm::vec3& from, const glm::vec3& to, const std::vector<NounType>& types) const;

			// Every living object whose owner is this one (summons, a boss's adds), as the client's
			// nObjectManager.GetObjectsOfOwner walks all objects (0xa00b50).
			std::vector<ObjectPtr> GetObjectsOfOwner(uint32_t ownerId) const;
			std::vector<ObjectPtr> GetObjectsOfType(const std::vector<NounType>& types) const;

			// What a box of halfExtent touches moving from one point to another, nearest first.
			// Shots and beams share it, so both agree on how big a mob is.
			std::vector<SweepHit> SweepObjects(const glm::vec3& from, const glm::vec3& to, const glm::vec3& halfExtent,
				const std::vector<NounType>& types, uint32_t intendedId, const std::function<bool(const ObjectPtr&)>& canHit) const;

			bool IsInLineOfSight(const ObjectPtr& object, const ObjectPtr& target, const glm::vec3& targetPosition) const;

			void Update(float deltaTime);

		private:
			void MarkForDeletion(const ObjectPtr& object);
			uint32_t GetNextObjectId();

		private:
			Instance& mGame;

			std::unique_ptr<OctTree> mOctTree;

			std::unordered_map<uint32_t, ObjectPtr> mObjects;
			std::unordered_set<ObjectPtr> mActiveObjects;

			std::vector<ObjectPtr> mMarkedObjects;

			friend class Object;
	};
}

#endif
