
// Include
#include "herolook.h"

#include <format>

// SporeNet
namespace SporeNet {
	HeroLook HeroLook::Of(uint32_t heroId, uint32_t version, const HeroPictures& pictures, const std::string& address) {
		if (version <= HeroPictures::originalVersion || !pictures.Has(heroId, version)) {
			return {};
		}
		const auto addressOf = [&](std::string_view size) {
			return std::format("{}/creature_png/{}", address, HeroPictures::NameOf(heroId, version, size));
		};
		return { .version = version, .largePicture = addressOf("large"), .smallPicture = addressOf("thumb") };
	}
}
