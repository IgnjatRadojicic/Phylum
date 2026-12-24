
// Include
#include "launcherorder.h"

#include "sporenet/accountname.h"

#include <algorithm>
#include <charconv>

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

	std::optional<std::chrono::seconds> ParseLifetime(std::string_view text) {
		constexpr int longest = 600;
		int seconds = 0;
		const auto* end = text.data() + text.size();
		const auto [last, error] = std::from_chars(text.data(), end, seconds);
		if (error != std::errc() || last != end || seconds < 1 || seconds > longest) {
			return std::nullopt;
		}
		return std::chrono::seconds(seconds);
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
	if (TakeField(line) != "ticket") {
		return std::nullopt;
	}

	const auto account = TakeField(line);
	const auto code = TakeField(line);
	const auto lifetime = ParseLifetime(TakeField(line));
	if (!SporeNet::IsAccountName(account) || !IsCode(code) || !lifetime || !IsPlayerName(line)) {
		return std::nullopt;
	}
	return SporeNet::SignInTicket { std::string(account), std::string(code), *lifetime, std::string(line) };
}
