
// Include
#include "objectmanager.h"
#include "bodysphere.h"
#include "facing.h"
#include "instance.h"
#include "modifiersystem.h"
#include "lua.h"
#include "scripttriggervolumes.h"

#include "utils/functions.h"
#include "utils/log.h"

#include <algorithm>

// Game
namespace Game {
	// ObjectManager
	ObjectManager::ObjectManager(Instance& game) : mGame(game) {
		mOctTree = std::make_unique<OctTree>();
	}

	Instance& ObjectManager::GetGame() {
		return mGame;
	}

	const Instance& ObjectManager::GetGame() const {
		return mGame;
	}

	const std::unordered_set<ObjectPtr>& ObjectManager::GetActiveObjects() const {
		return mActiveObjects;
	}

	ObjectPtr ObjectManager::Get(uint32_t id) const {
		if (auto it = mObjects.find(id); it != mObjects.end()) {
			return it->second;
		}
		return nullptr;
	}

	ObjectPtr ObjectManager::Create(uint32_t noun) {
		uint32_t id = GetNextObjectId();
		if (id == 0) {
			return nullptr;
		}

		const auto& [it, inserted] = mObjects.try_emplace(id);
		if (inserted) {
			// Create a new object
			auto object = ObjectPtr(new Object(*this, id, noun));
			it->second = object;

			// Initialize object (cannot use shared_from_this() when creating the object)
			object->Initialize();

			// Add to octree and active list
			mOctTree->Enqueue(object);
			mActiveObjects.insert(object);

			return std::move(object);
		}

		return nullptr;
	}

	ObjectPtr ObjectManager::Create(const MarkerPtr& marker) {
		if (!marker) {
			return nullptr;
		}

		const auto object = Create(marker->GetNoun());
		if (object) {
			auto overrideAssetId = marker->GetOverrideAssetId();
			if (overrideAssetId > 0) {
				object->SetAssetId(overrideAssetId);
			}

			object->SetPosition(marker->GetPosition());
			object->SetOrientation(OrientationFromDegrees(marker->GetRotation()));
			object->SetMarkerId(marker->GetId());

			object->SetMarkerScale(marker->GetScale());
			object->SetHasCollision(marker->HasCollision());
			// The designers' barriers block the way without being seen.
			object->SetVisible(marker->IsVisible());

			const auto& markerInteractableData = marker->GetInteractableData();
			if (markerInteractableData) {
				const auto& interactableData = object->CreateInteractableData();
				interactableData->SetAbility(utils::hash_id(markerInteractableData->GetAbility()));
				interactableData->SetUsesAllowed(markerInteractableData->GetUsesAllowed());
				interactableData->SetTimesUsed(0);
			}

			object->OnActivate();
		}

		return object;
	}

	std::vector<ObjectPtr> ObjectManager::GetObjectsInRegion(const BoundingBox& region, const std::vector<NounType>& types) const {
		return mOctTree->GetObjectsInRegion(region, types);
	}

	size_t ObjectManager::CountInteractables(std::optional<uint32_t> ability) const {
		return std::ranges::count_if(mObjects, [ability](const auto& entry) {
			const auto& object = entry.second;
			return object && object->HasInteractableData() && (!ability || object->GetInteractableData()->GetAbility() == *ability);
		});
	}

	size_t ObjectManager::CountOfType(NpcType type) const {
		return std::ranges::count_if(mObjects, [type](const auto& entry) { return entry.second && entry.second->GetNpcType() == type; });
	}

	std::vector<ObjectPtr> ObjectManager::GetObjectsOfOwner(uint32_t ownerId) const {
		std::vector<ObjectPtr> owned;
		for (const auto& [id, object] : mObjects) {
			if (object && !object->IsMarkedForDeletion()) {
				if (const auto owner = object->GetOwnerObject(); owner && owner->GetId() == ownerId) {
					owned.push_back(object);
				}
			}
		}
		return owned;
	}

	std::vector<ObjectPtr> ObjectManager::GetObjectsOfType(const std::vector<NounType>& types) const {
		std::vector<ObjectPtr> found;
		for (const auto& [id, object] : mObjects) {
			if (object && !object->IsMarkedForDeletion() && !object->IsInSquadReserve() && std::ranges::contains(types, object->GetType())) {
				found.push_back(object);
			}
		}
		return found;
	}

	std::vector<ObjectPtr> ObjectManager::GetObjectsInRadius(const BoundingSphere& region, const std::vector<NounType>& types) const {
		auto objects = mOctTree->GetObjectsInRadius(region, types);
		// A hero waiting in the squad is not in the world: nothing finds, hits or buffs it (Tork's
		// Field Medic buff used to land on a parked Meditron).
		std::erase_if(objects, [](const ObjectPtr& object) {
			return object->IsInSquadReserve();
		});
		return objects;
	}

	std::vector<ObjectPtr> ObjectManager::GetObjectsAlongLine(const glm::vec3& from, const glm::vec3& to, const std::vector<NounType>& types) const {
		std::vector<std::pair<float, ObjectPtr>> crossed;
		for (const auto& object : GetObjectsInRadius(BoundingSphere((from + to) * 0.5f, glm::distance(from, to) * 0.5f), types)) {
			const auto ball = object->GetBoundingSphere();
			if (const auto entry = BodySphere::Entry(ball.center, ball.radius, from, to)) {
				crossed.emplace_back(*entry, object);
			}
		}
		std::ranges::sort(crossed, {}, [](const auto& entry) { return std::pair(entry.first, entry.second->GetId()); });

		std::vector<ObjectPtr> objects;
		for (const auto& [_, object] : crossed) {
			objects.push_back(object);
		}
		return objects;
	}

	// Approximate: how far from a mob's centre a shot still counts, and how far to look for mobs.
	constexpr float smallestTargetRadius = 0.5f;
	constexpr float largestTargetRadius = 15.f;

	namespace {
		SweepTarget DescribeCreature(const Object& object) {
			// The centre point is halfway up the mob, so it gives the height of the box.
			const float width = std::max(object.GetFootprintRadius(), smallestTargetRadius);
			const float height = (object.GetCenterPoint().z - object.GetPosition().z) * 2;
			return { object.GetId(), object.GetPosition(), glm::vec3(-width, -width, 0), glm::vec3(width, width, height > 0 ? height : width * 2) };
		}

		// Its own box, turned as it stands. As wide as its footprint, a pipe of 0.9 by 2.1 stopped shots in a
		// square of 4.1. A wreck stops them too until its death script takes its body off: the client's hit test
		// (0xa2f7f0) does not ask whether a thing is destroyed.
		SweepTarget DescribeScenery(const Object& object) {
			const auto& noun = object.GetNoun();
			if (!noun || std::get<float>(Noun::GetExtents(noun->GetPresetExtents())) != 0) {
				return DescribeCreature(object);
			}
			const auto& box = noun->GetBoundingBox();
			return { object.GetId(), object.GetPosition(), box.GetMin() * object.GetScale(), box.GetMax() * object.GetScale(), object.GetOrientation() };
		}
	}

	std::vector<SweepHit> ObjectManager::SweepObjects(const glm::vec3& from, const glm::vec3& to, const glm::vec3& halfExtent,
		const std::vector<NounType>& types, uint32_t intendedId, const std::function<bool(const ObjectPtr&)>& canHit) const {
		const BoundingSphere area((from + to) * 0.5f, glm::length(to - from) * 0.5f + glm::length(halfExtent) + largestTargetRadius);

		std::vector<SweepTarget> targets;
		for (const auto& object : GetObjectsInRadius(area, types)) {
			if (canHit && !canHit(object)) {
				continue;
			}

			targets.push_back(object->GetType() == NounType::DestructibleOrnament ? DescribeScenery(*object) : DescribeCreature(*object));
		}

		return ProjectileSweep(from, to, halfExtent, intendedId).Find(targets);
	}

	// The client moves a box half the creature's size from its middle to the same height above the target
	// (0x9e4c10). Approximate: a ball as wide as that box.
	bool ObjectManager::IsInLineOfSight(const ObjectPtr& object, const ObjectPtr& target, const glm::vec3& targetPosition) const {
		if (!object) {
			return false;
		}

		const auto from = object->GetCenterPoint();
		const float height = from.z - object->GetPosition().z;
		const auto to = (target ? target->GetPosition() : targetPosition) + glm::vec3(0, 0, height);
		return mGame.GetGeometry().IsClear(from, to, std::min(object->GetFootprintRadius(), height) * 0.5f);
	}

	void ObjectManager::Update(float deltaTime) {
		mOctTree->Update();
		for (const auto& object : mActiveObjects) {
			object->OnTick(deltaTime);
			if (object->NeedUpdate()) {
				mGame.SendObjectUpdate(object);
			}
		}

		auto* triggerVolumes = mGame.GetTriggerVolumes();
		if (triggerVolumes) {
			triggerVolumes->Update(*this);
		}

		if (!mMarkedObjects.empty()) {
			auto& lua = mGame.GetLua();

			// Before the objects go, because deactivate scripts still reach for them. They can mark
			// more objects too, so the list can grow and move while this runs.
			for (size_t index = 0; index < mMarkedObjects.size(); ++index) {
				const auto object = mMarkedObjects[index];
				// As its physics body goes, so trigger volume scripts still find it.
				if (triggerVolumes) {
					triggerVolumes->OnObjectRemoved(object->GetId());
				}
				mGame.GetModifiers().OnAgentDestroyed(object->GetId());
				// A pet's follow behavior would otherwise wait for it forever.
				object->OnRemoved();
				// The thread a script gave it ends with it (client 0x9d1b30): a laser burns for as long
				// as its job object is there.
				lua.CancelThread(object->GetLuaThread());
				object->SetHasCollision(false);
			}

			mGame.SendObjectDelete(mMarkedObjects);
			for (const auto& object : mMarkedObjects) {
				mActiveObjects.erase(object);

				auto id = object->GetId();
				lua.RemovePrivateTable(id);

				mObjects.erase(id);
			}
			mMarkedObjects.clear();

			// Cleanup removed private tables
			lua.CollectGarbage();
		}
	}

	void ObjectManager::MarkForDeletion(const ObjectPtr& object) {
		if (!object->IsMarkedForDeletion()) {
			mMarkedObjects.push_back(object);
		}
	}

	uint32_t ObjectManager::GetNextObjectId() {
		// Ids only count up, as Darkspin's do (zone/allocator.go): a freed id handed out again let a
		// script still holding it (a missile's thread) reach the new object.
		static thread_local uint32_t sNextId = 1;
		return sNextId++;
	}
}
