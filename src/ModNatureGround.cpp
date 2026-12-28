/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModNatureGround.h"

#include <cmath>

#include <algorithm>
#include <numbers>
#include <utility>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "3D/BlockTexture.h"
#include "3D/CoastAlpha.h"
#include "3D/LandBlock.h"
#include "3D/LandHeights.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandNormal.h"
#include "3D/MapCoords.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;

namespace
{
constexpr int k_CellsPerBlock = block_texture::k_CellsPerBlock;
constexpr int k_CellsPerSide = block_texture::k_CellsPerSide;
constexpr size_t k_BlockCells = static_cast<size_t>(k_CellsPerSide) * k_CellsPerSide;
constexpr int k_TexelsPerBlock = coast::k_TexelsPerBlock;
/// A texel's share of its materials in whole units: the cone weights add up to 255 and a material pair's coefficient
/// is out of 256
constexpr uint32_t k_TexelUnits = 255u * 256u;
/// The coast alpha's top nibble
constexpr float k_CoastSteps = 15.0f;

/// The block at a place on the block grid, none off the grid or where there is no block
const lnd::LNDCell* BlockAt(const ground::GroundSources& sources, int x, int z)
{
	if (x < 0 || z < 0 || x >= sources.blocksPerSide || z >= sources.blocksPerSide)
	{
		return nullptr;
	}
	const auto index = static_cast<size_t>(x) * sources.blocksPerSide + static_cast<size_t>(z);
	return index < sources.blocks.size() ? sources.blocks[index] : nullptr;
}

/// A cell of the land as the island's cell lookup finds it: the cell in its own block, none without a block
const lnd::LNDCell* CellAt(const ground::GroundSources& sources, int x, int z)
{
	if (x < 0 || z < 0)
	{
		return nullptr;
	}
	const auto* block = BlockAt(sources, x / k_CellsPerBlock, z / k_CellsPerBlock);
	if (block == nullptr)
	{
		return nullptr;
	}
	return &block[static_cast<size_t>(x % k_CellsPerBlock) * k_CellsPerSide + static_cast<size_t>(z % k_CellsPerBlock)];
}

/// What the block texture's texel rule reads: the countries, the noise and the altitude bits (no colour is painted)
block_texture::Sources TextureSources(const ground::GroundSources& sources)
{
	return {
	    .countries = sources.countries,
	    .materials = {.texels = {}, .count = 0},
	    .noise = sources.noise,
	    .bump = {},
	    .altitudeBits = sources.altitudeBits,
	};
}

/// Adds `weight` to a material's entry, a new entry for a material not met yet
template <size_t N, typename Weight>
void AddShare(std::array<std::pair<uint32_t, Weight>, N>& entries, uint8_t& count, uint32_t index, Weight weight)
{
	for (size_t i = 0; i < count; ++i)
	{
		if (entries.at(i).first == index)
		{
			entries.at(i).second += weight;
			return;
		}
	}
	if (count < N)
	{
		entries.at(count++) = {index, weight};
	}
}

/// Heaviest first, the lower index first between equals
bool Heavier(const ground::MaterialShare& a, const ground::MaterialShare& b)
{
	return a.weight != b.weight ? a.weight > b.weight : a.index < b.index;
}

/// The four texels around a point of the texture and their bilinear weights, as the texture is drawn: texel x sits at
/// (x + 0.5) texel sizes
struct TexelCorners
{
	std::array<glm::ivec2, 4> texels {};
	std::array<float, 4> weights {};
};
TexelCorners CornersOf(glm::vec2 point)
{
	const glm::vec2 at = point / ground::k_TexelSize - 0.5f;
	const glm::vec2 first = glm::floor(at);
	const glm::vec2 f = at - first;
	const glm::ivec2 t(first);
	return {
	    .texels = {t, t + glm::ivec2(1, 0), t + glm::ivec2(0, 1), t + glm::ivec2(1, 1)},
	    .weights = {(1.0f - f.x) * (1.0f - f.y), f.x * (1.0f - f.y), (1.0f - f.x) * f.y, f.x * f.y},
	};
}

/// A value from -1 to 1 for a point of the integer lattice, the same every time for the same point and seed
float LatticeValue(int32_t x, int32_t z, uint32_t seed)
{
	auto h = static_cast<uint32_t>(x) * 0x8DA6B343u ^ static_cast<uint32_t>(z) * 0xD8163841u ^ seed * 0xCB1AB31Fu;
	h ^= h >> 16u;
	h *= 0x7FEB352Du;
	h ^= h >> 15u;
	h *= 0x846CA68Bu;
	h ^= h >> 16u;
	return static_cast<float>(h >> 8u) * (2.0f / 16777215.0f) - 1.0f;
}

/// The smooth normal of a corner of the land's cells, as the mesh gives it (LandBlock's corners): the heights of the
/// cells either side along x and z, clamped at the map's edge, 0 where there is no block
glm::vec3 CornerNormal(const ground::GroundSources& sources, int x, int z)
{
	const int last = sources.blocksPerSide * k_CellsPerBlock - 1;
	const auto height = [&sources, last](int cx, int cz) {
		const auto* cell = CellAt(sources, std::clamp(cx, 0, last), std::clamp(cz, 0, last));
		const auto altitude = cell != nullptr ? cell->Altitude(sources.altitudeBits) : uint16_t {0};
		return static_cast<float>(altitude) * LandIslandInterface::k_HeightUnit;
	};
	return land_normal::SmoothCorner(height(x - 1, z), height(x + 1, z), height(x, z - 1), height(x, z + 1));
}
} // namespace

ground::TexelMix ground::TexelMixAt(const GroundSources& sources, glm::ivec2 texel)
{
	TexelMix mix;
	if (texel.x < 0 || texel.y < 0)
	{
		return mix;
	}
	const auto* block = BlockAt(sources, texel.x / k_TexelsPerBlock, texel.y / k_TexelsPerBlock);
	if (block == nullptr)
	{
		return mix;
	}
	const auto textureSources = TextureSources(sources);
	const auto inputs = block_texture::InputsOf(std::span(block, k_BlockCells), textureSources,
	                                            {texel.x % k_TexelsPerBlock, texel.y % k_TexelsPerBlock});
	if (!inputs.has_value())
	{
		return mix;
	}
	// each corner country's materials by the coefficient out of 256 (the first alone when both are the same, as the
	// painter shades them), the corners by their cone weights out of 255; one country paints the whole texel when the
	// four corners share it
	std::array<std::pair<uint32_t, uint32_t>, 8> units {};
	uint8_t count = 0;
	const size_t corners = inputs->single ? 1 : 4;
	for (size_t k = 0; k < corners; ++k)
	{
		const auto pair = block_texture::TexelMaterials(sources.countries[inputs->countries.at(k)], inputs->h, inputs->noise);
		if (!pair.has_value())
		{
			// below altitude 1, whatever the country: the texel is clear
			return mix;
		}
		const uint32_t corner = inputs->single ? 255u : inputs->weights.at(k);
		if (pair->index0 == pair->index1)
		{
			AddShare(units, count, pair->index0, corner * 256u);
		}
		else
		{
			AddShare(units, count, pair->index0, corner * pair->coefficient);
			AddShare(units, count, pair->index1, corner * (256u - std::min(pair->coefficient, 256u)));
		}
	}
	for (size_t i = 0; i < count; ++i)
	{
		if (units.at(i).second == 0)
		{
			continue;
		}
		mix.materials.at(mix.count++) = {
		    .index = units.at(i).first,
		    .weight = static_cast<float>(units.at(i).second) / static_cast<float>(k_TexelUnits),
		};
	}
	mix.clear = false;
	mix.coast = static_cast<float>(coast::CoastAlphaNibble(inputs->h, inputs->noise)) / k_CoastSteps;
	return mix;
}

ground::MaterialMix ground::MaterialsAt(const GroundSources& sources, glm::vec2 point)
{
	MaterialMix out;
	const auto corners = CornersOf(point);
	std::array<std::pair<uint32_t, float>, 32> weights {};
	uint8_t count = 0;
	for (size_t c = 0; c < corners.texels.size(); ++c)
	{
		const float w = corners.weights.at(c);
		if (w <= 0.0f)
		{
			continue;
		}
		const auto texel = TexelMixAt(sources, corners.texels.at(c));
		if (texel.clear)
		{
			out.clear += w;
			continue;
		}
		for (size_t m = 0; m < texel.count; ++m)
		{
			AddShare(weights, count, texel.materials.at(m).index, w * texel.materials.at(m).weight);
		}
	}
	for (size_t i = 0; i < count; ++i)
	{
		out.materials.at(i) = {.index = weights.at(i).first, .weight = weights.at(i).second};
	}
	out.count = count;
	std::sort(out.materials.begin(), out.materials.begin() + count, Heavier);
	return out;
}

// the four lattice points around `p` blended by a smoothstep of the fractions, so that it has no jump anywhere
float ground::ValueNoise(glm::vec2 p, uint32_t seed)
{
	const glm::vec2 first = glm::floor(p);
	const glm::vec2 f = p - first;
	const glm::vec2 s = f * f * (3.0f - 2.0f * f);
	const auto x = static_cast<int32_t>(first.x);
	const auto z = static_cast<int32_t>(first.y);
	const float a = LatticeValue(x, z, seed);
	const float b = LatticeValue(x + 1, z, seed);
	const float c = LatticeValue(x, z + 1, seed);
	const float d = LatticeValue(x + 1, z + 1, seed);
	return glm::mix(glm::mix(a, b, s.x), glm::mix(c, d, s.x), s.y);
}

glm::vec2 ground::WarpedPoint(const Warp& warp, glm::vec2 point)
{
	const float amplitude = std::min(warp.amplitude, k_MostWarp);
	if (!(amplitude > 0.0f) || !(warp.wavelength > 0.0f))
	{
		return point;
	}
	// two fields, one per axis, each from -1 to 1: the move is at most the amplitude long
	const glm::vec2 at = point / warp.wavelength;
	const glm::vec2 move(ValueNoise(at, warp.seed), ValueNoise(at, warp.seed ^ 0x9E3779B9u));
	return point + move * (amplitude / std::numbers::sqrt2_v<float>);
}

float ground::HeightAt(const GroundSources& sources, glm::vec2 point)
{
	// the point's 16.16 map coordinates, as the island's height lookup takes them
	const int32_t fixedX = map_coords::ToFixed(point.x);
	const int32_t fixedZ = map_coords::ToFixed(point.y);
	const int32_t cellX = map_coords::SignedCellOf(fixedX);
	const int32_t cellZ = map_coords::SignedCellOf(fixedZ);
	const auto* base = CellAt(sources, cellX, cellZ);
	if (base == nullptr)
	{
		return k_DrawnSeaLevel;
	}
	// the cell's corners in its own block: +1 along z, +17 along x
	const land_heights::CellCorners corners {
	    .u00 = base[0].Altitude(sources.altitudeBits),
	    .u01 = base[1].Altitude(sources.altitudeBits),
	    .u10 = base[k_CellsPerSide].Altitude(sources.altitudeBits),
	    .u11 = base[k_CellsPerSide + 1].Altitude(sources.altitudeBits),
	    .split = base[0].properties.split != 0,
	};
	const float drawn = land_heights::AltitudeInCell(static_cast<uint32_t>(fixedX) & 0xFFFFu,
	                                                 static_cast<uint32_t>(fixedZ) & 0xFFFFu, corners, false, true);
	return drawn - k_DrawnSeaLevel;
}

glm::vec3 ground::NormalAt(const GroundSources& sources, glm::vec2 point)
{
	const glm::vec3 up(0.0f, 1.0f, 0.0f);
	const glm::vec2 cells = point / k_CellSize;
	const glm::vec2 first = glm::floor(cells);
	const int x = static_cast<int>(first.x);
	const int z = static_cast<int>(first.y);
	const auto* cell = CellAt(sources, x, z);
	if (cell == nullptr)
	{
		return up;
	}
	const glm::vec2 f = cells - first;
	const auto n00 = CornerNormal(sources, x, z);
	const auto n01 = CornerNormal(sources, x, z + 1);
	const auto n10 = CornerNormal(sources, x + 1, z);
	const auto n11 = CornerNormal(sources, x + 1, z + 1);
	// the mesh's two triangles: from (x, z) to (x + 1, z + 1), or across from (x + 1, z) to (x, z + 1) on a split cell;
	// on each the three corners weighed by where the point is in it
	glm::vec3 n;
	if (cell->properties.split != 0)
	{
		if (f.x + f.y > 1.0f)
		{
			n = n11 * (f.x + f.y - 1.0f) + n10 * (1.0f - f.y) + n01 * (1.0f - f.x);
		}
		else
		{
			n = n00 * (1.0f - f.x - f.y) + n10 * f.x + n01 * f.y;
		}
	}
	else if (f.x > f.y)
	{
		n = n00 * (1.0f - f.x) + n10 * (f.x - f.y) + n11 * f.y;
	}
	else
	{
		n = n00 * (1.0f - f.y) + n01 * (f.y - f.x) + n11 * f.x;
	}
	const float length = glm::length(n);
	return length > 0.0f ? n / length : up;
}

float ground::ShoreAt(const GroundSources& sources, glm::vec2 point)
{
	const auto corners = CornersOf(point);
	float shore = 0.0f;
	for (size_t c = 0; c < corners.texels.size(); ++c)
	{
		if (corners.weights.at(c) > 0.0f)
		{
			shore += corners.weights.at(c) * TexelMixAt(sources, corners.texels.at(c)).coast;
		}
	}
	return shore;
}

ground::GroundSample ground::HeaviestOf(const MaterialMix& mix, std::span<const MaterialClass> classes)
{
	GroundSample sample;
	float total = 0.0f;
	for (size_t i = 0; i < mix.count; ++i)
	{
		total += mix.materials.at(i).weight;
	}
	sample.count = static_cast<uint8_t>(std::min<size_t>(mix.count, k_SampleMaterials));
	float kept = 0.0f;
	for (size_t i = 0; i < sample.count; ++i)
	{
		kept += mix.materials.at(i).weight;
	}
	if (kept > 0.0f)
	{
		for (size_t i = 0; i < sample.count; ++i)
		{
			const auto index = mix.materials.at(i).index;
			sample.materials.at(i) = {
			    .index = index,
			    .weight = mix.materials.at(i).weight / kept,
			    .materialClass = index < classes.size() ? classes[index] : MaterialClass {},
			};
		}
		sample.leftOut = std::max(0.0f, (total - kept) / total);
	}
	else
	{
		sample.count = 0;
	}
	return sample;
}

ground::GroundSample ground::SampleAt(const GroundSources& sources, glm::vec2 point)
{
	const auto mix = MaterialsAt(sources, WarpedPoint(sources.warp, point));
	GroundSample sample = HeaviestOf(mix, sources.classes);
	sample.clear = mix.clear;
	sample.height = HeightAt(sources, point);
	sample.normal = NormalAt(sources, point);
	sample.slopeDegrees = std::acos(std::clamp(sample.normal.y, -1.0f, 1.0f)) * (180.0f / std::numbers::pi_v<float>);
	sample.shore = ShoreAt(sources, point);
	const glm::vec2 cell = glm::floor(point / k_CellSize);
	sample.onLand = CellAt(sources, static_cast<int>(cell.x), static_cast<int>(cell.y)) != nullptr;
	return sample;
}

ground::GroundSources ground::LandGround::Sources() const
{
	return {
	    .blocks = blocks,
	    .blocksPerSide = blocksPerSide,
	    .countries = countries,
	    .noise = noise,
	    .altitudeBits = altitudeBits,
	    .classes = classes,
	    .warp = warp,
	};
}

ground::LandGround ground::GroundOfFile(const lnd::LNDFile& file)
{
	LandGround land;
	land.blocksPerSide = file.GetBlocksPerSide();
	land.blocks.assign(static_cast<size_t>(land.blocksPerSide) * land.blocksPerSide, nullptr);
	for (const auto& block : file.GetBlocks())
	{
		auto& entry = land.blocks.at(static_cast<size_t>(block.blockX) * land.blocksPerSide + block.blockZ);
		if (entry == nullptr)
		{
			entry = block.cells.data();
		}
	}
	land.countries = file.GetCountries();
	const auto& noise = file.GetExtra().noise.texels;
	land.noise.assign(noise.begin(), noise.end());
	land.altitudeBits = file.GetAltitudeBits();
	return land;
}

ground::LandGround ground::GroundOfLand(LandIslandInterface& island, std::vector<MaterialClass> classes)
{
	LandGround land;
	land.blocksPerSide = static_cast<uint16_t>(island.GetCellsPerSide() / k_CellsPerBlock);
	land.blocks.assign(static_cast<size_t>(land.blocksPerSide) * land.blocksPerSide, nullptr);
	for (const auto& block : island.GetBlocks())
	{
		const auto* cells = block.GetCells();
		const auto place = block.GetBlockPosition();
		if (cells == nullptr || place.x < 0 || place.y < 0 || place.x >= land.blocksPerSide || place.y >= land.blocksPerSide)
		{
			continue;
		}
		auto& entry = land.blocks.at(static_cast<size_t>(place.x) * land.blocksPerSide + static_cast<size_t>(place.y));
		if (entry == nullptr)
		{
			entry = cells;
		}
	}
	land.countries = island.GetCountries();
	// the island's noise map as its block texture reads it, [x * 256 + z]
	land.noise.resize(static_cast<size_t>(k_TexelsPerBlock) * k_TexelsPerBlock);
	for (int x = 0; x < k_TexelsPerBlock; ++x)
	{
		for (int z = 0; z < k_TexelsPerBlock; ++z)
		{
			land.noise[static_cast<size_t>(x) * k_TexelsPerBlock + static_cast<size_t>(z)] =
			    island.GetNoise(glm::u8vec2(static_cast<uint8_t>(x), static_cast<uint8_t>(z)));
		}
	}
	land.altitudeBits = island.GetAltitudeBits();
	land.classes = std::move(classes);
	return land;
}
