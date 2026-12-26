
#ifndef _SPORENET_HEROLOOK_HEADER
#define _SPORENET_HEROLOOK_HEADER

// Include
#include "heropictures.h"

#include <cstdint>
#include <string>

// SporeNet
namespace SporeNet {
	// HeroLook
	// How the client is told to show a hero. It waits at the login for the picture of a version it is told, so one whose
	// picture is not here (a save from another computer) is shown as made by EA. The save keeps the version.
	struct HeroLook {
		uint32_t version = HeroPictures::originalVersion;
		std::string largePicture; // No address for an original look
		std::string smallPicture;

		static HeroLook Of(uint32_t heroId, uint32_t version, const HeroPictures& pictures, const std::string& address);
	};
}

#endif
