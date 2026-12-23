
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

			Squad() = default;
			explicit Squad(uint32_t id) : mId(id) {}

			bool Read(const pugi::xml_node& node);
			void Write(pugi::xml_node& node) const;

			const std::array<uint32_t, places>& GetCreatureIds() const { return mCreatureIds; }
			void SetCreatureId(uint8_t index, uint32_t id);

			uint32_t GetId() const { return mId; }

			// The first squad is always there, the others are bought on the ship.
			bool IsLocked(uint32_t bought) const { return mId > 1 && mId > bought; }

		private:
			std::array<uint32_t, places> mCreatureIds {};

			uint32_t mId = 0;
	};

	using SquadPtr = std::shared_ptr<Squad>;
}

#endif
