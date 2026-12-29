
#ifndef _SPORENET_SQUAD_HEADER
#define _SPORENET_SQUAD_HEADER

// Include
#include <array>
#include <cstdint>
#include <memory>
#include <pugixml.hpp>

// SporeNet
namespace SporeNet {
	// Squad
	// Three heroes that go on a mission or into a match together, by their ids. 0 is an empty place.
	class Squad {
		public:
			static constexpr size_t places = 3;
			// The squads of a player, numbered from 1. The client knows a kind for PvP too, but this version of it plays PvP with
			// these (0x4039A0). It can not show one of that kind, and does not let its heroes into any other squad (0x414C10).
			static constexpr uint32_t count = 3;

			Squad() = default;
			explicit Squad(uint32_t id) : mId(id) {}

			bool Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

			const std::array<uint32_t, places>& GetCreatureIds() const { return mCreatureIds; }
			void SetCreatureId(uint8_t index, uint32_t id);
			void SetCreatureIds(const std::array<uint32_t, places>& ids) { mCreatureIds = ids; }

			bool IsEmpty() const { return mCreatureIds == std::array<uint32_t, places> {}; }

			uint32_t GetId() const { return mId; }

			// The first is always there, the others are bought on the ship.
			bool IsLocked(uint32_t bought) const { return mId > 1 && mId > bought; }

		private:
			std::array<uint32_t, places> mCreatureIds {};

			uint32_t mId = 0;
	};

	using SquadPtr = std::shared_ptr<Squad>;
}

#endif
