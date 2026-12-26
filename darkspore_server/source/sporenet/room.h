
#ifndef _SPORENET_ROOM_HEADER
#define _SPORENET_ROOM_HEADER

// Include
#include "predefined.h"
#include "blaze/types.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// Blaze::TDF
namespace Blaze::TDF {
	class Packet;
}

// SporeNet
namespace SporeNet {
	// Predefined types
	class RoomManager;

	// RoomCategoryFlags
	enum class RoomCategoryFlags : uint8_t {
		Pseudo = 4,
		Unknown = 8 // sub_E25720
	};

	// RoomView
	class RoomView {
		private:
			RoomView() = default;

		public:
			uint32_t GetId() const { return mId; }
			const auto& GetName() const { return mName; }

			void WriteTo(Blaze::TDF::Packet& packet) const;

		private:
			std::string mName;

			uint32_t mId = 0;

			friend class RoomManager;
	};

	using RoomViewPtr = std::shared_ptr<RoomView>;

	// RoomCategory
	class RoomCategory {
		private:
			RoomCategory() = default;

		public:
			auto GetId() const { return mId; }
			const auto& GetName() const { return mName; }

			const auto& GetView() const { return mView; }
			void SetView(const RoomViewPtr& view) { mView = view; }

			void WriteTo(Blaze::TDF::Packet& packet) const;

		private:
			RoomViewPtr mView;

			std::string mName;
			std::string mDescription;
			std::string mPassword;

			uint32_t mId = 0;

			friend class RoomManager;
	};

	using RoomCategoryPtr = std::shared_ptr<RoomCategory>;

	// Room
	// Players who see each other and talk, wherever on the ship or in a level they are. Lives on the network's thread.
	class Room {
		private:
			Room() = default;

		public:
			// Everybody of the largest server that the launcher makes has a place in one room.
			static constexpr size_t mostMembers = 250;

			uint32_t GetId() const { return mId; }
			const auto& GetName() const { return mName; }

			const auto& GetCategory() const { return mCategory; }
			void SetCategory(const RoomCategoryPtr& category) { mCategory = category; }

			// False if it is full, or the player is in it already.
			bool Join(int64_t userId);
			// False if the player is not in it.
			bool Leave(int64_t userId);
			bool Has(int64_t userId) const;
			// Who came first is first.
			const auto& GetMembers() const { return mMembers; }

			// Blaze functions
			void WriteTo(Blaze::TDF::Packet& packet) const;

		private:
			std::vector<int64_t> mMembers;

			RoomCategoryPtr mCategory;

			std::string mName;
			std::string mPassword;

			uint32_t mId = 0;

			friend class RoomManager;
	};

	using RoomPtr = std::shared_ptr<Room>;

	// RoomManager
	// Owns the rooms, categories and views. None of them takes itself off the lists when it goes: that would be in the
	// middle of taking down the list, or after it when a user still held the room.
	class RoomManager {
		public:
			RoomManager();

			RoomPtr GetRoom(uint32_t id) const;
			// Null for one who is in none.
			RoomPtr GetRoomOf(int64_t userId) const;
			// The client names no room, only the category. This is the one the player is in already, or the first with a place, so
			// that everybody comes together. Null if there is no such category.
			RoomPtr FindLobby(uint32_t categoryId, int64_t userId);
			RoomPtr CreateRoom(uint32_t id = 0);
			void RemoveRoom(uint32_t id);

			RoomCategoryPtr GetRoomCategory(uint32_t id) const;
			RoomCategoryPtr CreateRoomCategory(uint32_t id = 0);
			void RemoveRoomCategory(uint32_t id);

			RoomViewPtr GetRoomView(uint32_t id) const;
			RoomViewPtr CreateRoomView(uint32_t id = 0);
			void RemoveRoomView(uint32_t id);

		private:
			std::map<uint32_t, RoomPtr> mRooms;
			std::map<uint32_t, RoomCategoryPtr> mRoomCategories;
			std::map<uint32_t, RoomViewPtr> mRoomViews;
	};
}

#endif
