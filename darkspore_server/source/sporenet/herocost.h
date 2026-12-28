
#ifndef _SPORENET_HEROCOST_HEADER
#define _SPORENET_HEROCOST_HEADER

// Include
#include <cstdint>
#include <optional>

// SporeNet
namespace SporeNet {
	// What a player has, and what they have paid for one hero's decoration so far.
	struct HeroCost {
		uint32_t dna = 0;
		uint32_t paid = 0;

		bool operator==(const HeroCost&) const = default;
	};

	// The client says what an edit of a hero costs. Below 0 it gives DNA back, for decoration that was taken off.
	// isChecked: no more comes back than was paid, whatever the client says. Nothing if the player cannot pay.
	std::optional<HeroCost> PayForEdit(HeroCost now, int32_t cost, bool isChecked);
}

#endif
