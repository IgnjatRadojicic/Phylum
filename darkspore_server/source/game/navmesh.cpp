// Include
#include "navmesh.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <unordered_map>

// Game
namespace Game {
	namespace {
		constexpr size_t layerCountOffset = 0x2c;
		constexpr size_t firstLayerOffset = 0x30;
		constexpr size_t layerHeaderSize = 0x13c;
		constexpr size_t polygonHeaderSize = 0x34;
		constexpr size_t edgeSize = 0x18;
		constexpr uint32_t mostLayers = 32;

		class Reader {
			public:
				explicit Reader(std::span<const uint8_t> data) : mData(data) {}

				template<typename T>
				T At(size_t offset) const {
					if (offset > mData.size() || mData.size() - offset < sizeof(T)) {
						throw std::out_of_range("navigation map cut short");
					}
					T value;
					std::memcpy(&value, mData.data() + offset, sizeof(T));
					return value;
				}

			private:
				std::span<const uint8_t> mData;
		};

		// A neighbour is written as its polygon's offset from the start of the layer; 0 is none.
		NavLayer ReadLayer(const Reader& reader, size_t start) {
			const size_t end = start + layerHeaderSize + reader.At<uint32_t>(start + 0x08);
			const float radius = reader.At<float>(start + 0x18);

			std::vector<NavLayer::Polygon> polygons;
			std::unordered_map<uint32_t, uint32_t> indexes;
			for (size_t at = start + layerHeaderSize; at < end;) {
				indexes.emplace(static_cast<uint32_t>(at - start), static_cast<uint32_t>(polygons.size()));
				const uint32_t corners = reader.At<uint32_t>(at + 0x28) & 0x7f;
				if (corners < 3) {
					throw std::runtime_error("navigation map polygon without an area");
				}
				auto& polygon = polygons.emplace_back(corners);
				at += polygonHeaderSize;
				for (auto& corner : polygon) {
					corner.neighbour = reader.At<uint32_t>(at);
					corner.position = reader.At<glm::vec3>(at + 4);
					at += edgeSize;
				}
			}
			for (auto& polygon : polygons) {
				for (auto& corner : polygon) {
					corner.neighbour = corner.neighbour == 0 ? NavLayer::none : indexes.at(corner.neighbour);
				}
			}
			return NavLayer(std::move(polygons), radius);
		}
	}

	NavMesh::NavMesh(std::vector<NavLayer> layers) : mLayers(std::move(layers)) {}

	std::optional<NavMesh> NavMesh::Load(const std::filesystem::path& path) {
		std::ifstream file(path, std::ios::binary);
		const std::vector<uint8_t> data(std::istreambuf_iterator<char>(file), {});
		return Parse(data);
	}

	std::optional<NavMesh> NavMesh::Parse(std::span<const uint8_t> data) {
		try {
			const Reader reader(data);
			const auto count = reader.At<uint32_t>(layerCountOffset);
			if (count == 0 || count > mostLayers) {
				return std::nullopt;
			}

			std::vector<NavLayer> layers;
			size_t offset = firstLayerOffset;
			for (uint32_t i = 0; i < count; ++i) {
				layers.push_back(ReadLayer(reader, offset));
				offset += reader.At<uint32_t>(offset + 0x0c);
			}
			return NavMesh(std::move(layers));
		} catch (const std::exception&) {
			return std::nullopt;
		}
	}

	const NavLayer& NavMesh::LayerFor(float radius) const {
		for (const auto& layer : mLayers) {
			if (layer.GetRadius() >= radius) {
				return layer;
			}
		}
		return mLayers.back();
	}

	const NavLayer& NavMesh::CommonLayer() const {
		return mLayers.size() > 1 ? mLayers[mLayers.size() - 2] : mLayers.front();
	}

	const std::vector<NavLayer>& NavMesh::GetLayers() const {
		return mLayers;
	}
}
