
// Include
#include "heropictures.h"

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
	bool HeroPictures::Save(uint32_t heroId, uint32_t version, std::string_view large, std::string_view thumb) const {
		std::error_code error;
		std::filesystem::create_directories(mFolder, error);
		return Write(mFolder / NameOf(heroId, version, "large"), large) && Write(mFolder / NameOf(heroId, version, "thumb"), thumb);
	}

	bool HeroPictures::Has(uint32_t heroId, uint32_t version) const {
		return IsPicture(mFolder / NameOf(heroId, version, "large")) && IsPicture(mFolder / NameOf(heroId, version, "thumb"));
	}

	uint32_t HeroPictures::NextVersion(uint32_t heroId, uint32_t version) const {
		do {
			++version;
		} while (std::filesystem::exists(mFolder / NameOf(heroId, version, "large")));
		return version;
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
