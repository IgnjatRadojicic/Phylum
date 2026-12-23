
#ifndef _GAME_LEVEL_HEADER
#define _GAME_LEVEL_HEADER

// Include
#include "levellayout.h"
#include "noun.h"

#include <functional>
#include <unordered_map>
#include <memory>

// Game
namespace Game {
	// TriggerVolumeShape
	enum class TriggerVolumeShape : uint32_t {
		Sphere = 0,
		Box,
		Capsule
	};

	// TriggerVolumeActivationType
	enum class TriggerVolumeActivationType : uint32_t {
		EachObject = 0,
		EachPlayer,
		AnyObject,
		AllPlayers
	};

	// TriggerVolumeEvents
	class TriggerVolumeEvents {
		public:
			void Read(pugi::xml_node node);

		private:
			std::string mOnEnter;
			std::string mOnExit;
	};

	// TriggerVolumeData
	class TriggerVolumeData {
		public:
			void Read(pugi::xml_node node);

			const BoundingBox& GetBoundingBox() const;

			const glm::vec3& GetOffset() const;

			TriggerVolumeShape GetShape() const;
			TriggerVolumeActivationType GetActivationType() const;

			float GetTimeToActivate() const;

		private:
			BoundingBox mBoundingBox;

			TriggerVolumeEvents mEvents;

			glm::vec3 mOffset {};

			std::string mOnEnter;
			std::string mOnExit;
			std::string mOnStay;
			std::string mLuaCallbackOnEnter;
			std::string mLuaCallbackOnExit;
			std::string mLuaCallbackOnStay;

			TriggerVolumeShape mShape = TriggerVolumeShape::Sphere;
			TriggerVolumeActivationType mActivationType = TriggerVolumeActivationType::EachObject;

			float mTimeToActivate = 0;

			bool mUseObjectDimensions = false;
			bool mIsKinematic = false;
			bool mPersistentTimer = false;
			bool mTriggerOnceOnly = false;
			bool mTriggerIfNotBeaten = false;
	};

	// TeleporterData
	class TeleporterData {
		public:
			void Read(pugi::xml_node node);

			const std::unique_ptr<TriggerVolumeData>& GetTriggerVolumeData() const;

			uint32_t GetDestinationId() const;

			bool DeferTriggerCreation() const;

		private:
			std::unique_ptr<TriggerVolumeData> mTriggerVolumeData;

			uint32_t mDestinationMarkerId = 0;

			bool mDeferTriggerCreation = false;
	};

	// MarkerInteractableData
	class MarkerInteractableData {
		public:
			void Read(pugi::xml_node node);

			const std::string& GetAbility() const;
			const std::string& GetStartInteractEvent() const;
			const std::string& GetEndInteractEvent() const;
			const std::string& GetOptionalInteractEvent() const;

			int32_t GetUsesAllowed() const;
			int32_t GetChallengeValue() const;

		private:
			std::string mAbility;
			std::string mStartInteractEvent;
			std::string mEndInteractEvent;
			std::string mOptionalInteractEvent;

			int32_t mUsesAllowed = 0;
			int32_t mChallengeValue = 0;
	};

	// Marker
	class Marker {
		public:
			void Read(pugi::xml_node node);

			const std::unique_ptr<TeleporterData>& GetTeleporterData() const;
			const std::unique_ptr<MarkerInteractableData>& GetInteractableData() const;

			const glm::vec3& GetPosition() const;
			const glm::vec3& GetRotation() const;

			const std::string& GetNounName() const;

			uint64_t GetOverrideAssetId() const;

			uint32_t GetId() const;
			uint32_t GetNoun() const;
			uint32_t GetTargetId() const;

			float GetScale() const;

			bool HasCollision() const;

		private:
			std::unique_ptr<TeleporterData> mTeleporterData;
			std::unique_ptr<MarkerInteractableData> mInteractableData;

			glm::vec3 mPosition;
			glm::vec3 mRotation;

			std::string mName;
			std::string mNounName;

			uint64_t mOverrideAssetId = 0;

			uint32_t mId = 0;
			uint32_t mNoun = 0;
			uint32_t mTargetId = 0;

			float mScale = 0;

			bool mVisible = false;
			bool mHasCollision = false;

			friend class Markerset;
	};

	using MarkerPtr = std::shared_ptr<Marker>;

	// Markerset
	class Markerset {
		public:
			bool Load(const std::string& difficultyName, const std::string& markersetAsset);

			void Read(pugi::xml_node node);

			const std::vector<MarkerPtr>& GetMarkers() const;
			std::vector<MarkerPtr> GetMarkersByType(uint32_t noun) const;

			// The group it is an alternative in, and its share of that group.
			const LevelLayout::Option& GetLayoutOption() const;

		private:
			std::unordered_map<uint32_t, std::vector<MarkerPtr>> mMarkersByNoun;
			std::vector<MarkerPtr> mMarkers;

			std::string mName;

			LevelLayout::Option mLayoutOption;

			friend class Level;
	};

	// DirectorClass
	class DirectorClass {
		public:
			void Read(pugi::xml_node node);

			const std::string& GetNounName() const;

			int32_t GetMinLevel() const;
			int32_t GetMaxLevel() const;

			bool IsHordeLegal() const;

		private:
			std::string mNounName;

			int32_t mMinLevel = 0;
			int32_t mMaxLevel = 100;

			bool mHordeLegal = true;
	};

	// LevelConfig
	class LevelConfig {
		public:
			// A file of its own, such as "Zelem.LevelConfig". Empty when there is none.
			static LevelConfig Load(const std::string& name);
			void Read(pugi::xml_node node);

			const std::vector<DirectorClass>& GetMinions() const;
			const std::vector<DirectorClass>& GetSpecials() const;
			const std::vector<DirectorClass>& GetBosses() const;
			const std::vector<DirectorClass>& GetAgents() const;
			const std::vector<DirectorClass>& GetCaptains() const;

		private:
			std::vector<DirectorClass> mMinions;
			std::vector<DirectorClass> mSpecial;
			std::vector<DirectorClass> mBoss;
			std::vector<DirectorClass> mAgent;
			std::vector<DirectorClass> mCaptain;
	};

	// Level
	class Level {
		public:
			Level();
			~Level();

			// Keeps only the marker sets that the layout seed selects.
			bool Load(const std::string& difficultyName, const std::string& levelName, uint32_t layoutSeed);

			// The markers of one noun in all of the level's sets.
			std::vector<MarkerPtr> GetMarkersByType(uint32_t noun) const;
			// All of them.
			std::vector<MarkerPtr> GetMarkers() const;
			void ForEachMarker(const std::function<void(const std::string& markerSet, const MarkerPtr& marker)>& visit) const;

			bool GetMarkerset(const std::string& name, Markerset& markerset) const;

			const LevelConfig& GetConfig() const;
			const LevelConfig& GetFirstTimeConfig() const;
			const LevelConfig& GetPlanetConfig() const;

			// The creature types that belong here (Technology, Spacetime, Life, Elements, Supernatural).
			uint32_t GetPrimaryType() const;
			uint32_t GetSecondaryType() const;

		private:
			void SelectMarkersets(const std::vector<uint32_t>& loadOrder, uint32_t layoutSeed);

		private:
			std::unordered_map<uint32_t, Markerset> mMarkersets;

			LevelConfig mConfig;
			LevelConfig mFirstTimeConfig;
			LevelConfig mPlanetConfig;

			uint32_t mPrimaryType = 0;
			uint32_t mSecondaryType = 0;
	};
}

#endif
