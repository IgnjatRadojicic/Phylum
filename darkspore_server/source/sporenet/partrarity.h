
#ifndef _SPORENET_PARTRARITY_HEADER
#define _SPORENET_PARTRARITY_HEADER

// Include
#include <cstdint>

// SporeNet
namespace SporeNet {
	// PartRarity
	enum class PartRarity : uint8_t {
		Basic = 0,
		Uncommon,
		Rare,
		Epic,
		Unique,
		RareUnique,
		EpicUnique
	};
}

#endif
