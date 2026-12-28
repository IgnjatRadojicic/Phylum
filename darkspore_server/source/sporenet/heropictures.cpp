
// Include
#include "heropictures.h"

#include <openssl/sha.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <fstream>

// SporeNet
namespace {
	constexpr std::string_view signature = "\x89PNG\r\n\x1a\n";

	bool Write(const std::filesystem::path& path, std::string_view data) {
		std::ofstream file(path, std::ios::binary);
		return data.starts_with(signature) && file.write(data.data(), static_cast<std::streamsize>(data.size())).flush();
	}

	bool IsPicture(const std::filesystem::path& path) {
		std::array<char, signature.size()> start {};
		std::ifstream file(path, std::ios::binary);
		return file.read(start.data(), start.size()) && std::ranges::equal(start, signature);
	}
}

namespace SporeNet {
	std::optional<uint32_t> HeroPictures::Save(uint32_t heroId, std::string_view large, std::string_view thumb) const {
		if (large.size() > largest || thumb.size() > largest) {
			return std::nullopt;
		}
		std::error_code error;
		std::filesystem::create_directories(mFolder, error);
		const auto version = VersionOf(large);
		const bool isSaved = Write(mFolder / NameOf(heroId, version, "large"), large) && Write(mFolder / NameOf(heroId, version, "thumb"), thumb);
		return isSaved ? std::optional(version) : std::nullopt;
	}

	bool HeroPictures::Has(uint32_t heroId, uint32_t version) const {
		return IsPicture(mFolder / NameOf(heroId, version, "large")) && IsPicture(mFolder / NameOf(heroId, version, "thumb"));
	}

	uint32_t HeroPictures::VersionOf(std::string_view large) {
		std::array<unsigned char, SHA256_DIGEST_LENGTH> digest {};
		SHA256(reinterpret_cast<const unsigned char*>(large.data()), large.size(), digest.data());
		const auto start = static_cast<uint32_t>(digest[0]) << 24 | static_cast<uint32_t>(digest[1]) << 16
			| static_cast<uint32_t>(digest[2]) << 8 | digest[3];
		return std::max(start >> 2, originalVersion + 1);
	}

	std::filesystem::path HeroPictures::Find(std::string_view name) const {
		uint64_t number = 0;
		const auto end = name.data() + name.size();
		const auto [rest, error] = std::from_chars(name.data(), end, number);
		const auto heroId = static_cast<uint32_t>(number);
		return mFolder / (std::to_string(heroId) + std::string(rest, end));
	}

	uint64_t HeroPictures::LookOf(uint32_t heroId, uint32_t version, uint32_t noun) {
		return version > originalVersion ? static_cast<uint64_t>(version) << 32 | heroId : noun;
	}

	std::string HeroPictures::NameOf(uint32_t heroId, uint32_t version, std::string_view size) {
		return std::format("{}_{}_{}.png", heroId, version, size);
	}
}
