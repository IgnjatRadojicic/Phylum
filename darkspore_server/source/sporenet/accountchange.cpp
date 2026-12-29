
// Include
#include "accountchange.h"

#include <algorithm>

// SporeNet
namespace SporeNet {
	std::string_view ToString(ChangeAnswer answer) {
		switch (answer) {
			case ChangeAnswer::Done: return "done";
			case ChangeAnswer::Later: return "later";
			case ChangeAnswer::Worn: return "worn";
			case ChangeAnswer::Last: return "last";
			case ChangeAnswer::NotThere: return "not-there";
			case ChangeAnswer::Owned: return "owned";
			case ChangeAnswer::Unknown: return "unknown";
			case ChangeAnswer::Full: return "full";
		}
		return "unknown";
	}

	bool ChangeReceipts::Has(std::string_view number) const {
		return std::ranges::find(mNumbers, number) != mNumbers.end();
	}

	void ChangeReceipts::Add(const std::string& number) {
		constexpr size_t most = 200; // Far more than can be on their way at once
		if (mNumbers.size() >= most) {
			mNumbers.erase(mNumbers.begin());
		}
		mNumbers.push_back(number);
	}

	void ChangeReceipts::Read(const pugi::xml_node& node) {
		for (const auto& change : node.child("changes").children("change")) {
			mNumbers.emplace_back(change.text().as_string());
		}
	}

	void ChangeReceipts::Write(pugi::xml_node& node) const {
		if (mNumbers.empty()) {
			return;
		}
		auto changes = node.append_child("changes");
		for (const auto& number : mNumbers) {
			changes.append_child("change").text().set(number.c_str());
		}
	}
}
