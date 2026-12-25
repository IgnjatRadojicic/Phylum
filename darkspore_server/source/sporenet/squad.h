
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
	// Three heroes that go on a mission together, by their ids. 0 is an empty place.
	class Squad {
		public:
			static constexpr size_t places = 3;
			// The one for PvP, after the three for missions. The client keeps the two kinds apart, but names a squad by its number alone.
			static constexpr uint32_t pvpId = 4;

			Squad() = default;
			explicit Squad(uint32_t id) : mId(id) {}

			bool Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

			const std::array<uint32_t, places>& GetCreatureIds() const { return mCreatureIds; }
			void SetCreatureId(uint8_t index, uint32_t id);
			void SetCreatureIds(const std::array<uint32_t, places>& ids) { mCreatureIds = ids; }

			bool IsEmpty() const { return mCreatureIds == std::array<uint32_t, places> {}; }

			uint32_t GetId() const { return mId; }
			bool IsForPvp() const { return mId == pvpId; }
			// Its place among those of its kind, from 1.
			uint32_t GetSlot() const { return IsForPvp() ? 1 : mId; }

			// `bought` are those of its kind. The first for missions is always there, the others are bought on the ship.
			bool IsLocked(uint32_t bought) const { return IsForPvp() ? bought == 0 : mId > 1 && mId > bought; }

		private:
			std::array<uint32_t, places> mCreatureIds {};

			uint32_t mId = 0;
	};

	using SquadPtr = std::shared_ptr<Squad>;
}

#endif
