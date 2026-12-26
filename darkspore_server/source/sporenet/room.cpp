
// Include
#include "room.h"

#include "blaze/tdf.h"

#include <algorithm>
#include <ranges>

/*
RoomViewData
	DISP = 0x24
	GMET = 0x54
	META = 0x54
	MXRM = 0x38
	NAME = 0x24
	USRM = 0x38
	VWID = 0x38

RoomCategoryData
	CAPA = 0x38
	CMET = 0x54
	CRIT = 0x54
	CTID = 0x38
	DESC = 0x24
	DISP = 0x24
	DISR = 0x24
	EMAX = 0x38
	EPCT = 0x40
	FLAG = 0x28
	GMET = 0x54
	LOCL = 0x24
	NAME = 0x24
	NEXP = 0x40
	PASS = 0x24
	UCRT = 0x50
	VWID = 0x38

RoomData
	AREM = 0x50
	ATTR = 0x54
	BLST = 0x58
	CAP = 0x3C
	CNAM = 0x24
	CRET = 0x34
	CRIT = 0x54
	CRTM = 0x38
	CTID = 0x38
	ENUM = 0x38
	HNAM = 0x24
	HOST = 0x34
	NAME = 0x24
	POPU = 0x38
	PSWD = 0x24
	PVAL = 0x24
	RMID = 0x38
	UCRT = 0x50
*/

// SporeNet
namespace SporeNet {
	// RoomView
	void RoomView::WriteTo(Blaze::TDF::Packet& packet) const {
		packet.put_string("DISP", "hello");

		packet.push_map("GMET", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		// packet.put_string("abc", "def");
		packet.pop();

		packet.push_map("META", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		// packet.put_string("123", "456");
		packet.pop();

		packet.put_integer("MXRM", 1); // Maxis room?
		packet.put_string("NAME", mName);
		packet.put_integer("USRM", 0); // User room?
		packet.put_integer("VWID", mId);
	}

	// RoomCategory
	void RoomCategory::WriteTo(Blaze::TDF::Packet& packet) const {
		uint32_t viewId;
		if (mView) {
			viewId = mView->GetId();
		} else {
			viewId = 0;
		}

		packet.put_integer("CAPA", Room::mostMembers);

		packet.push_map("CMET", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		packet.pop();

		packet.push_map("CRIT", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		packet.pop();

		packet.put_integer("CTID", mId);
		packet.put_string("DESC", mDescription);
		packet.put_string("DISP", "");
		packet.put_string("DISR", "");
		packet.put_integer("EMAX", 10);
		packet.put_integer("EPCT", 0);
		packet.put_integer("FLAG", 0); // RoomCategoryFlags::Unknown

		packet.push_map("GMET", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		packet.pop();

		packet.put_string("LOCL", "");
		packet.put_string("NAME", mName);
		packet.put_integer("NEXP", 1);
		packet.put_string("PASS", mPassword);
		packet.put_integer("UCRT", 1); // ?
		packet.put_integer("VWID", viewId);
	}

	// Room
	bool Room::Join(int64_t userId) {
		if (Has(userId) || mMembers.size() >= mostMembers) {
			return false;
		}
		mMembers.push_back(userId);
		return true;
	}

	bool Room::Leave(int64_t userId) {
		return std::erase(mMembers, userId) != 0;
	}

	bool Room::Has(int64_t userId) const {
		return std::ranges::contains(mMembers, userId);
	}

	void Room::WriteTo(Blaze::TDF::Packet& packet) const {
		std::string categoryName;

		uint32_t categoryId;

		if (mCategory) {
			categoryName = mCategory->GetName();
			categoryId = mCategory->GetId();
		} else {
			categoryName = "Unknown category";
			categoryId = 0;
		}

		packet.put_integer("AREM", 1);

		packet.push_map("ATTR", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		packet.pop();

		packet.push_list("BLST", Blaze::TDF::Type::Integer);
		for (const auto userId : mMembers) {
			packet.put_integer("", userId);
		}
		packet.pop();

		packet.put_integer("CAP", mostMembers);
		packet.put_string("CNAM", categoryName);
		packet.put_integer("CRET", 0);

		packet.push_map("CRIT", Blaze::TDF::Type::String, Blaze::TDF::Type::String);
		packet.pop();

		packet.put_integer("CRTM", 0);
		packet.put_integer("CTID", categoryId);
		packet.put_integer("ENUM", 1);
		packet.put_string("HNAM", "Lobby");
		packet.put_integer("HOST", 1);
		packet.put_string("NAME", mName);
		packet.put_integer("POPU", mMembers.size());
		packet.put_string("PSWD", mPassword);
		packet.put_string("PVAL", "");
		packet.put_integer("RMID", mId);
		packet.put_integer("UCRT", 1); // ?
	}

	// RoomManager
	RoomManager::RoomManager() {
		//	Create static room data
		//		Views
		auto roomView = CreateRoomView(1);
		//		Categories
		//		lobby/ship category?
		for (uint32_t i = 0; i < 4; ++i) {
			CreateRoomCategory(i + 1)->SetView(roomView);
		}

		//		Rooms
		for (uint32_t i = 0; i < 4; ++i) {
			const auto room = CreateRoom(i + 1);
			room->SetCategory(GetRoomCategory(i + 1));
			room->mName = "Lobby"; // The chat shows it. The client only ever asks for one of the four, by its region
		}
	}

	RoomPtr RoomManager::GetRoom(uint32_t id) const {
		auto it = mRooms.find(id);
		return it != mRooms.end() ? it->second : nullptr;
	}

	RoomPtr RoomManager::GetRoomOf(int64_t userId) const {
		const auto rooms = std::views::values(mRooms);
		const auto it = std::ranges::find_if(rooms, [userId](const auto& room) { return room->Has(userId); });
		return it != rooms.end() ? *it : nullptr;
	}

	RoomPtr RoomManager::FindLobby(uint32_t categoryId, int64_t userId) {
		const auto category = GetRoomCategory(categoryId);
		if (!category) {
			return nullptr;
		}
		if (const auto current = GetRoomOf(userId); current && current->GetCategory() == category) {
			return current;
		}
		for (const auto& room : std::views::values(mRooms)) {
			if (room->GetCategory() == category && room->GetMembers().size() < Room::mostMembers) {
				return room;
			}
		}
		const auto room = CreateRoom();
		room->SetCategory(category);
		return room;
	}

	RoomPtr RoomManager::CreateRoom(uint32_t id) {
		if (id == 0) {
			if (mRooms.empty()) {
				id = 1;
			} else {
				auto it = mRooms.end();
				id = (--it)->first + 1;
			}
		}

		const auto& [it, success] = mRooms.try_emplace(id, nullptr);
		if (success) {
			auto room = RoomPtr(new Room());
			room->mId = id;
			room->mName = "Lobby #" + std::to_string(id);
			it->second = std::move(room);
		}

		return it->second;
	}

	void RoomManager::RemoveRoom(uint32_t id) {
		auto it = mRooms.find(id);
		if (it != mRooms.end()) {
			mRooms.erase(it);
		}

		// Send data to 
	}

	RoomCategoryPtr RoomManager::GetRoomCategory(uint32_t id) const {
		auto it = mRoomCategories.find(id);
		return it != mRoomCategories.end() ? it->second : nullptr;
	}

	RoomCategoryPtr RoomManager::CreateRoomCategory(uint32_t id) {
		if (id == 0) {
			if (mRoomCategories.empty()) {
				id = 1;
			} else {
				auto it = mRoomCategories.end();
				id = (--it)->first + 1;
			}
		}

		const auto& [it, success] = mRoomCategories.try_emplace(id, nullptr);
		if (success) {
			auto roomCategory = RoomCategoryPtr(new RoomCategory());
			roomCategory->mId = id;
			roomCategory->mName = "Lobby Category #" + std::to_string(id);
			it->second = std::move(roomCategory);
		}

		return it->second;
	}

	void RoomManager::RemoveRoomCategory(uint32_t id) {
		auto it = mRoomCategories.find(id);
		if (it != mRoomCategories.end()) {
			mRoomCategories.erase(it);
		}
	}

	RoomViewPtr RoomManager::GetRoomView(uint32_t id) const {
		auto it = mRoomViews.find(id);
		return it != mRoomViews.end() ? it->second : nullptr;
	}

	RoomViewPtr RoomManager::CreateRoomView(uint32_t id) {
		// TODO: always create, same with the others
		if (id == 0) {
			if (mRoomViews.empty()) {
				id = 1;
			} else {
				auto it = mRoomViews.end();
				id = (--it)->first + 1;
			}
		}

		const auto& [it, success] = mRoomViews.try_emplace(id, nullptr);
		if (success) {
			auto roomView = RoomViewPtr(new RoomView());
			roomView->mId = id;
			roomView->mName = "Lobby View #" + std::to_string(id);
			it->second = std::move(roomView);
		}

		return it->second;
	}

	void RoomManager::RemoveRoomView(uint32_t id) {
		auto it = mRoomViews.find(id);
		if (it != mRoomViews.end()) {
			mRoomViews.erase(it);
		}
	}
}
