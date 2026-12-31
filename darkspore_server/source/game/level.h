
#ifndef _GAME_LEVEL_HEADER
#define _GAME_LEVEL_HEADER

// Include
#include "levellayout.h"
#include "markercomponents.h"
#include "noun.h"

#include <functional>
#include <unordered_map>
#include <memory>
#include <optional>

// Game
namespace Game {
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

			const std::optional<TeleporterData>& GetTeleporterData() const;
			const std::optional<TriggerVolumeData>& GetTriggerVolumeData() const;
			const std::optional<SpawnTriggerData>& GetSpawnTriggerData() const;
			// Which part of the level a spawn point is in: 0 to 2, or 3 for any.
			std::optional<uint32_t> GetSpawnSection() const;
			const std::vector<EventListenerData>& GetEventListeners() const;
			// Announced when its object dies. Empty for most.
			const std::string& GetDeathEvent() const;
			const std::unique_ptr<MarkerInteractableData>& GetInteractableData() const;

			const glm::vec3& GetPosition() const;
			const glm::vec3& GetRotation() const; // In degrees

			const std::string& GetNounName() const;

			uint64_t GetOverrideAssetId() const;

			uint32_t GetId() const;
			uint32_t GetNoun() const;
			uint32_t GetTargetId() const;

			float GetScale() const;

			bool HasCollision() const;
			bool IsVisible() const;

		private:
			std::optional<TeleporterData> mTeleporterData;
			std::optional<TriggerVolumeData> mTriggerVolumeData;
			std::optional<SpawnTriggerData> mSpawnTriggerData;
			std::optional<uint32_t> mSpawnSection;
			std::vector<EventListenerData> mEventListeners;
			std::string mDeathEvent;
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
			// By the id scripts have for it.
			static LevelConfig Load(uint32_t id);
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

			// Whether its layout has a horde before the one at the end.
			bool HasHordeOnTheWay() const;

			const LevelConfig& GetConfig() const;
			// The names of the objectives it can have.
			const std::vector<std::string>& GetObjectives() const { return mObjectives; }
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
			std::vector<std::string> mObjectives;
	};
}

#endif
