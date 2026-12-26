
// Include
#include "devcommandline.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <sstream>

// Game
namespace Game {
	DevCommandLine::DevCommandLine(std::string_view text) {
		std::istringstream words { std::string(text) };
		const auto readName = [&] {
			mName.clear();
			words >> mName;
			std::ranges::transform(mName, mName.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
		};
		readName();
		if (mName == "as") {
			words >> mPlayer;
			readName();
		}
		for (std::string word; words >> word;) {
			mArguments.push_back(std::move(word));
		}
	}

	const std::string& DevCommandLine::GetName() const {
		return mName;
	}

	const std::string& DevCommandLine::GetPlayer() const {
		return mPlayer;
	}

	std::string_view DevCommandLine::GetArgument(size_t index) const {
		return index < mArguments.size() ? std::string_view(mArguments[index]) : std::string_view();
	}

	std::optional<float> DevCommandLine::GetNumber(size_t index) const {
		const auto word = GetArgument(index);
		float number = 0;
		const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), number);
		if (word.empty() || error != std::errc() || end != word.data() + word.size() || !std::isfinite(number)) {
			return std::nullopt;
		}
		return number;
	}

	std::optional<glm::vec3> DevCommandLine::GetPosition() const {
		const auto x = GetNumber(0), y = GetNumber(1), z = GetNumber(2);
		if (!x || !y || !z) {
			return std::nullopt;
		}
		return glm::vec3(*x, *y, *z);
	}

	bool DevCommandLine::GetSwitch(bool current) const {
		const auto word = GetArgument(0);
		return word == "on" || (word != "off" && !current);
	}

	bool MayGiveDevCommands(std::string_view address) {
		return address == "127.0.0.1" || (!address.empty() && !address.starts_with("127."));
	}
}
