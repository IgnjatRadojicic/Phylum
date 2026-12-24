
// Include
#include "dropsource.h"
#include "instance.h"
#include "object.h"

// Game
namespace {
	const Game::MarkerInteractableData* InteractableOf(const Game::Instance& game, const Game::Object& source) {
		const auto marker = game.GetMarker(source.GetMarkerId());
		return marker ? marker->GetInteractableData().get() : nullptr;
	}
}

namespace Game {
	int32_t DropSource::WorthOf(const Instance& game, const Object& source) {
		const auto& noun = source.GetNoun();
		if (const auto interactable = InteractableOf(game, source)) {
			// A marker that says 0 leaves it to the kind of object (0x9d8be4): half the levels' obelisks do.
			if (interactable->GetChallengeValue() == 0 && noun && noun->GetInteraction()) {
				return noun->GetInteraction()->challengeValue;
			}
			return interactable->GetChallengeValue();
		}
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		return data ? data->GetChallengeValue() : 0;
	}

	NpcType DropSource::TypeOf(const Instance& game, const Object& source) {
		if (InteractableOf(game, source)) {
			return NpcType::Interactable;
		}
		const auto& noun = source.GetNoun();
		const auto data = noun ? noun->GetNonPlayerClassData() : nullptr;
		return data ? data->GetType() : NpcType::Invalid;
	}

	TriggerVolumeData DropSource::TouchArea(const Object& dropped) {
		const auto& box = dropped.GetNoun()->GetBoundingBox();
		TriggerVolumeData data;
		data.shape = TriggerVolumeShape::Box;
		data.halfSize = (box.GetMax() - box.GetMin()) * 0.5f;
		data.offset = (box.GetMax() + box.GetMin()) * 0.5f;
		return data;
	}
}
