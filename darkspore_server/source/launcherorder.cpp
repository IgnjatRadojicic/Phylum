
// Include
#include "launcherorder.h"

#include "sporenet/accountname.h"

#include <algorithm>
#include <charconv>
#include <limits>

namespace {
	std::string_view TakeField(std::string_view& line) {
		const auto end = std::min(line.find(' '), line.size());
		const auto field = line.substr(0, end);
		line.remove_prefix(std::min(end + 1, line.size()));
		return field;
	}

	bool IsCode(std::string_view text) {
		constexpr size_t length = 32;
		return text.size() == length && text.find_first_not_of("0123456789abcdef") == std::string_view::npos;
	}

	// Digits only, and none too many in front.
	std::optional<uint32_t> ParseNumber(std::string_view text, uint32_t highest) {
		uint32_t number = 0;
		const auto* end = text.data() + text.size();
		const auto [last, error] = std::from_chars(text.data(), end, number);
		if (error != std::errc() || last != end || number > highest || (text.size() > 1 && text.front() == '0')) {
			return std::nullopt;
		}
		return number;
	}

	bool IsPlayerName(std::string_view text) {
		return !text.empty() && text.front() != ' ' && std::ranges::none_of(text, [](char c) {
			return static_cast<unsigned char>(c) < 0x20;
		});
	}
}

std::optional<LauncherOrder> ParseLauncherOrder(std::string_view line) {
	if (line.ends_with('\r')) {
		line.remove_suffix(1);
	}
	if (line == "stop") {
		return StopOrder {};
	}
	const auto kind = TakeField(line);
	if (kind == "say") {
		constexpr size_t longest = 200;
		return IsPlayerName(line) && line.size() <= longest ? std::optional<LauncherOrder>(SayOrder { std::string(line) }) : std::nullopt;
	}
	const auto account = TakeField(line);
	if (!SporeNet::IsAccountName(account)) {
		return std::nullopt;
	}
	if (kind == "picture") {
		constexpr uint32_t lastPicture = 16;
		const auto picture = ParseNumber(line, lastPicture);
		return picture ? std::optional<LauncherOrder>(PictureOrder { std::string(account), *picture }) : std::nullopt;
	}
	if (kind == "mute") {
		const auto seconds = ParseNumber(line, std::numeric_limits<uint32_t>::max());
		return seconds ? std::optional<LauncherOrder>(MuteOrder { std::string(account), *seconds }) : std::nullopt;
	}
	if (kind == "release") {
		return IsCode(line) ? std::optional<LauncherOrder>(ReleaseOrder { std::string(account), std::string(line) }) : std::nullopt;
	}

	constexpr uint32_t longestLife = 600;
	const auto code = TakeField(line);
	const auto lifetime = ParseNumber(TakeField(line), longestLife);
	if (kind != "ticket" || !IsCode(code) || !lifetime || *lifetime == 0 || !IsPlayerName(line)) {
		return std::nullopt;
	}
	return SporeNet::SignInTicket { std::string(account), std::string(code), std::chrono::seconds(*lifetime), std::string(line) };
}
