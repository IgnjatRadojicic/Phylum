
#ifndef _SPORENET_HEROPICTURES_HEADER
#define _SPORENET_HEROPICTURES_HEADER

// Include
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

// SporeNet
namespace SporeNet {
	// HeroPictures
	// The pictures of edited heroes. As in Spore, a picture holds the hero itself: the client builds the hero from it.
	// It asks for them by the hero's version; version 1 is the hero as made by EA and needs none (docs/items.md).
	class HeroPictures {
		public:
			static constexpr uint32_t originalVersion = 1;
			// Of one picture, in bytes. The game's have some hundred thousand at most, and the launcher takes no larger ones either.
			static constexpr size_t largest = 300 * 1024;

			explicit HeroPictures(std::filesystem::path folder) : mFolder(std::move(folder)) {}

			// The version they are kept by, or nothing if they are no pictures, or too large.
			std::optional<uint32_t> Save(uint32_t heroId, std::string_view large, std::string_view thumb) const;
			bool Has(uint32_t heroId, uint32_t version) const;

			// The version comes from the picture: the first 30 bits of its SHA-256, and at least 2. The name the client asks
			// for does not say whose hero it is, and heroes of two accounts or computers can have the same id. So one look has
			// the same version everywhere, and two looks do not share one. The launcher counts the same way (hero-looks).
			static uint32_t VersionOf(std::string_view large);

			// The file for a name the client asks for: in a level it uses the look's number instead of the hero's.
			std::filesystem::path Find(std::string_view name) const;

			// Tells one look of a hero from another. The client keeps looks by this number alone (Darkspin's formula;
			// an original look has the number of its noun).
			static uint64_t LookOf(uint32_t heroId, uint32_t version, uint32_t noun);

			static std::string NameOf(uint32_t heroId, uint32_t version, std::string_view size);

		private:
			std::filesystem::path mFolder;
	};
}

#endif
