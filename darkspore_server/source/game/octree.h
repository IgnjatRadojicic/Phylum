
#ifndef _GAME_OCTREE_HEADER
#define _GAME_OCTREE_HEADER

// Include
#include "predefined.h"
#include "noun.h"

// Game
namespace Game {
	// OctTree
	class OctTree {
		static constexpr float sSmallestExtent = 1;

		public:
			OctTree();

			void Update();
			void BuildTree();

			void Enqueue(const ObjectPtr& object);
			bool Insert(const ObjectPtr& object);

			std::vector<ObjectPtr> GetObjectsInRegion(const BoundingBox& region, const std::vector<NounType>& types) const;
			std::vector<ObjectPtr> GetObjectsInRadius(const BoundingSphere& region, const std::vector<NounType>& types) const;

		protected:
			// A child starts out built: building it on its first update as well put new nodes over the ones
			// made since, and every object in those was lost to all searches.
			OctTree(const BoundingBox& region, OctTree* parent, std::vector<ObjectPtr> objects);

			void GetObjectsInRegion(std::vector<ObjectPtr>& objects, const BoundingBox& region, const std::vector<NounType>& types) const;
			void GetObjectsInRadius(std::vector<ObjectPtr>& objects, const BoundingSphere& region, const std::vector<NounType>& types, float largestBody) const;

			float FindLargestBody() const;

			OctTree* CreateNode(const BoundingBox& region, const std::vector<ObjectPtr>& objectList);
			OctTree* CreateNode(const BoundingBox& region, const ObjectPtr& object);

		protected:
			BoundingBox mRegion;

			std::vector<ObjectPtr> mObjects;
			std::vector<ObjectPtr> mQueue;

			OctTree* mChildNode[8] { nullptr };
			OctTree* mParentNode = nullptr;

			// The widest BoundingSphere in the tree, on the root only. A body can reach out of the node
			// its box is in, so a search looks this much further.
			float mLargestBody = 0;

			uint8_t mActiveNodes = 0;

			int8_t mMaxLifespan = 8;
			int8_t mLifespan = -1;

			bool mBuilt = false;
			bool mReady = false;

			friend class GameObject;
	};
}

#endif
