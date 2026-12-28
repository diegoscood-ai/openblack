/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "BlockTexture.h"

#include <cstring>

#include <algorithm>
#include <optional>
#include <string_view>
#include <unordered_map>

#include <LNDFile.h>
#include <glm/common.hpp>

#include "3D/CoastAlpha.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "Common/WorkerPool.h"
#include "Graphics/Argb4444.h"

using namespace openblack;

namespace
{
/// A cell of open sea, which isn't drawn: its texels are left clear
constexpr uint8_t k_OpenSeaFlag = 0x02;
constexpr size_t k_MapTexels = static_cast<size_t>(lnd::LNDMaterial::k_Width) * lnd::LNDMaterial::k_Height;
/// The noise and bump maps' texels, one per texel of the original's block texture
constexpr size_t k_BlockTexels = static_cast<size_t>(coast::k_TexelsPerBlock) * coast::k_TexelsPerBlock;

uint16_t MaterialTexel(const block_texture::Materials& materials, uint32_t material, size_t texelIndex)
{
	if (material >= materials.count || texelIndex >= k_MapTexels)
	{
		return 0;
	}
	return materials.texels[material * k_MapTexels + texelIndex];
}

/// The inputs of the original's texel (ox, oz) of a block, its cells and texel already known to be in range
std::optional<block_texture::TexelInputs> InputsAt(std::span<const lnd::LNDCell> cells, const block_texture::Sources& sources,
                                                   int ox, int oz)
{
	const auto& countries = sources.countries;
	const int cx = ox / coast::k_TexelsPerCell;
	const int i = ox % coast::k_TexelsPerCell;
	const int cz = oz / coast::k_TexelsPerCell;
	const int j = oz % coast::k_TexelsPerCell;
	// the block's own 17 x 17 cells: +1 along z, +17 along x; corners (x, z), (x, z + 1), (x + 1, z + 1), (x + 1, z)
	// like the weights
	const auto base = static_cast<size_t>(cx) * block_texture::k_CellsPerSide + static_cast<size_t>(cz);
	const std::array<const lnd::LNDCell*, 4> corners = {&cells[base], &cells[base + 1],
	                                                    &cells[base + block_texture::k_CellsPerSide + 1],
	                                                    &cells[base + block_texture::k_CellsPerSide]};
	if ((corners[0]->flags & k_OpenSeaFlag) != 0 || countries.empty())
	{
		return std::nullopt;
	}
	block_texture::TexelInputs inputs;
	inputs.weights = coast::GetConeWeights().at(static_cast<size_t>(i * coast::k_TexelsPerCell + j));
	for (size_t k = 0; k < corners.size(); ++k)
	{
		inputs.h += static_cast<int32_t>(inputs.weights.at(k)) * corners.at(k)->Altitude(sources.altitudeBits);
		inputs.countries.at(k) =
		    static_cast<uint8_t>(std::min<size_t>(corners.at(k)->properties.country, countries.size() - 1));
	}
	inputs.mapIndex = static_cast<size_t>(ox) * coast::k_TexelsPerBlock + static_cast<size_t>(oz);
	inputs.noise = sources.noise.size() >= k_BlockTexels ? sources.noise[inputs.mapIndex] : uint8_t {0};
	inputs.bump = sources.bump.size() >= k_BlockTexels ? sources.bump[inputs.mapIndex] : uint8_t {0x80};
	// one build when the four corners share the country, else one per corner country blended by BlendCorners (the
	// same result for equal ones, the weights add up to 255)
	const auto own = corners[0]->properties.country;
	inputs.single =
	    std::all_of(corners.begin(), corners.end(), [own](const lnd::LNDCell* c) { return c->properties.country == own; });
	return inputs;
}
} // namespace

std::optional<block_texture::MaterialPair> block_texture::TexelMaterials(const lnd::LNDCountry& country, int32_t h,
                                                                         uint8_t noise)
{
	if (h < 0x100)
	{
		return std::nullopt;
	}
	// The country's materials for the height, lifted by the noise
	const auto level = static_cast<size_t>(std::min((h >> 8) + static_cast<int32_t>(noise), 255));
	const auto& entry = country.materials.at(level);
	return MaterialPair {.index0 = entry.indices[0], .index1 = entry.indices[1], .coefficient = entry.coefficient};
}

uint16_t block_texture::ShadedColour(const MaterialPair& pair, uint8_t bump, const Materials& materials, size_t texelIndex)
{
	const uint32_t b = bump;
	const uint32_t first = MaterialTexel(materials, pair.index0, texelIndex);
	uint32_t red;
	uint32_t green;
	uint32_t blue;
	if (pair.index0 == pair.index1)
	{
		// The 5-bit channels shaded by the bump map into the top 4 bits of their nibbles
		red = ((first & 0x7C00u) * b) >> 10;
		green = ((first & 0x3E0u) * b) >> 9;
		blue = ((first & 0x1Fu) * b) >> 8;
	}
	else
	{
		// The first material weighs the coefficient out of 256, the second the rest, in 32-bit products
		const uint32_t second = MaterialTexel(materials, pair.index1, texelIndex);
		const uint32_t k0 = pair.coefficient;
		const uint32_t k1 = 0x100u - k0;
		red = (((first & 0x7C00u) * k0 + (second & 0x7C00u) * k1) * b) >> 18;
		green = (((first & 0x3E0u) * k0 + (second & 0x3E0u) * k1) * b) >> 17;
		blue = (((first & 0x1Fu) * k0 + (second & 0x1Fu) * k1) * b) >> 16;
	}
	// A bright bump saturates each channel
	red = red > 0xF00u ? 0xF00u : (red & 0xF00u);
	green = green > 0xF0u ? 0xF0u : (green & 0xF0u);
	blue = blue > 0xFu ? 0xFu : (blue & 0xFu);
	return static_cast<uint16_t>(red | green | blue);
}

uint16_t block_texture::CountryTexel(const lnd::LNDCountry& country, int32_t h, uint8_t noise, uint8_t bump,
                                     const Materials& materials, size_t texelIndex)
{
	const auto pair = TexelMaterials(country, h, noise);
	if (!pair.has_value())
	{
		return 0;
	}
	const uint32_t alpha = static_cast<uint32_t>(coast::CoastAlphaNibble(h, noise)) << 12;
	return static_cast<uint16_t>(alpha | ShadedColour(*pair, bump, materials, texelIndex));
}

uint16_t block_texture::BlendCorners(const std::array<uint16_t, 4>& texels, const std::array<uint8_t, 4>& weights)
{
	uint32_t out = 0;
	for (const uint32_t mask : {0xF00u, 0xF0u, 0xFu, 0xF000u})
	{
		uint32_t sum = 0;
		for (size_t k = 0; k < texels.size(); ++k)
		{
			sum += (texels.at(k) & mask) * weights.at(k);
		}
		out |= (sum / 255u) & mask;
	}
	return static_cast<uint16_t>(out);
}

block_texture::TexelBox block_texture::TexelsOf(const CellBox& box, uint16_t texelsPerBlock)
{
	// texel t of the block lies in cell (t x 256 / texelsPerBlock) / 16: the first texel of each end of the box
	const auto firstTexelOf = [texelsPerBlock](int cell) {
		const int originalTexel = cell * coast::k_TexelsPerCell;
		return (originalTexel * texelsPerBlock + coast::k_TexelsPerBlock - 1) / coast::k_TexelsPerBlock;
	};
	const glm::ivec2 low = glm::clamp(box.min, 0, k_CellsPerBlock - 1);
	const glm::ivec2 high = glm::clamp(box.max, 0, k_CellsPerBlock - 1);
	return {
	    .min = {firstTexelOf(low.x), firstTexelOf(low.y)},
	    .max = {firstTexelOf(high.x + 1) - 1, firstTexelOf(high.y + 1) - 1},
	};
}

std::optional<block_texture::TexelInputs> block_texture::InputsOf(std::span<const lnd::LNDCell> cells, const Sources& sources,
                                                                  glm::ivec2 texel)
{
	if (cells.size() < static_cast<size_t>(k_CellsPerSide) * k_CellsPerSide || texel.x < 0 || texel.y < 0 ||
	    texel.x >= coast::k_TexelsPerBlock || texel.y >= coast::k_TexelsPerBlock)
	{
		return std::nullopt;
	}
	return InputsAt(cells, sources, texel.x, texel.y);
}

void block_texture::BuildBlock(std::span<const lnd::LNDCell> cells, const Sources& sources, const Target& target,
                               const CellBox& box)
{
	if (cells.size() < static_cast<size_t>(k_CellsPerSide) * k_CellsPerSide || target.texelsPerBlock == 0)
	{
		return;
	}
	const auto& countries = sources.countries;
	const auto texels = TexelsOf(box, target.texelsPerBlock);
	// row by row (z), along each row (x), so that the writes follow one another; each texel is worked out on its own
	for (int tz = texels.min.y; tz <= texels.max.y; ++tz)
	{
		// the original's texel under this one (the same one with 256 texels per block)
		const int oz = tz * coast::k_TexelsPerBlock / target.texelsPerBlock;
		for (int tx = texels.min.x; tx <= texels.max.x; ++tx)
		{
			const int ox = tx * coast::k_TexelsPerBlock / target.texelsPerBlock;
			uint16_t texel = 0;
			if (const auto inputs = InputsAt(cells, sources, ox, oz); inputs.has_value())
			{
				const auto& in = *inputs;
				if (in.single)
				{
					texel = CountryTexel(countries[in.countries[0]], in.h, in.noise, in.bump, sources.materials, in.mapIndex);
				}
				else
				{
					std::array<uint16_t, 4> painted {};
					for (size_t k = 0; k < painted.size(); ++k)
					{
						painted.at(k) = CountryTexel(countries[in.countries.at(k)], in.h, in.noise, in.bump, sources.materials,
						                             in.mapIndex);
					}
					texel = BlendCorners(painted, in.weights);
				}
			}
			const auto row = static_cast<size_t>(target.origin.y + tz);
			const auto column = static_cast<size_t>(target.origin.x + tx);
			std::ranges::copy(graphics::argb4444::Unpack(texel),
			                  target.rgba.subspan((row * target.width + column) * 4, 4).begin());
		}
	}
}

void block_texture::BuildBoxes(std::span<const BoxJob> jobs, WorkerPool* pool)
{
	const auto build = [&jobs](size_t index, size_t /*lane*/) {
		const auto& job = jobs[index];
		if (job.sources != nullptr)
		{
			BuildBlock(job.cells, *job.sources, job.target, job.box);
		}
	};
	if (pool == nullptr)
	{
		for (size_t index = 0; index < jobs.size(); ++index)
		{
			build(index, 0);
		}
		return;
	}
	// (one lane, or one job: the pool does them on the calling thread)
	pool->ForEach(jobs.size(), build);
}

block_texture::CellBox block_texture::CellsOfCorner(glm::ivec2 corner)
{
	return {
	    .min = glm::clamp(corner - 1, 0, k_CellsPerBlock - 1),
	    .max = glm::clamp(corner, 0, k_CellsPerBlock - 1),
	};
}

block_texture::CellBox block_texture::Union(const CellBox& a, const CellBox& b)
{
	return {.min = glm::min(a.min, b.min), .max = glm::max(a.max, b.max)};
}

block_texture::Patch block_texture::PaintBox(std::span<const lnd::LNDCell> cells, const Sources& sources,
                                             uint16_t texelsPerBlock, const CellBox& box)
{
	Patch patch {.texels = TexelsOf(box, texelsPerBlock), .rgba = {}};
	if (patch.texels.Empty())
	{
		return patch;
	}
	const glm::ivec2 size = patch.texels.max - patch.texels.min + 1;
	patch.rgba.assign(static_cast<size_t>(size.x) * static_cast<size_t>(size.y) * 4, 0);
	// the block's first texel sits before the patch's, so that the box's texels land at its start
	const Target target {
	    .rgba = patch.rgba,
	    .width = static_cast<size_t>(size.x),
	    .origin = -patch.texels.min,
	    .texelsPerBlock = texelsPerBlock,
	};
	BuildBlock(cells, sources, target, box);
	return patch;
}

std::vector<uint8_t> block_texture::BuildIslandBlockTexture(const LandIslandInterface& island, glm::u16vec2 extentIndexMin,
                                                            glm::u16vec2 indexSize, uint16_t texelsPerBlock,
                                                            std::span<const uint8_t> noise, std::span<const uint8_t> bump,
                                                            const Materials& materials)
{
	const size_t width = static_cast<size_t>(indexSize.x) * texelsPerBlock;
	const size_t height = static_cast<size_t>(indexSize.y) * texelsPerBlock;
	std::vector<uint8_t> texels(width * height * 4, 0);
	BuildIslandBlockTexture(island, extentIndexMin, indexSize, texelsPerBlock, noise, bump, materials, texels);
	return texels;
}

void block_texture::BuildIslandBlockTexture(const LandIslandInterface& island, glm::u16vec2 extentIndexMin,
                                            glm::u16vec2 indexSize, uint16_t texelsPerBlock, std::span<const uint8_t> noise,
                                            std::span<const uint8_t> bump, const Materials& materials, std::span<uint8_t> rgba)
{
	const size_t width = static_cast<size_t>(indexSize.x) * texelsPerBlock;
	const size_t height = static_cast<size_t>(indexSize.y) * texelsPerBlock;
	if (rgba.size() < width * height * 4)
	{
		std::ranges::fill(rgba, uint8_t {0});
		return;
	}
	const Sources sources {
	    .countries = island.GetCountries(),
	    .materials = materials,
	    .noise = noise,
	    .bump = bump,
	    .altitudeBits = island.GetAltitudeBits(),
	};
	constexpr size_t k_CellCount = static_cast<size_t>(k_CellsPerSide) * k_CellsPerSide;
	constexpr size_t k_CellBytes = k_CellCount * sizeof(lnd::LNDCell);
	const size_t rowBytes = static_cast<size_t>(texelsPerBlock) * 4;
	const auto tileStart = [width, texelsPerBlock](glm::ivec2 position) {
		return (static_cast<size_t>(position.y) * texelsPerBlock * width + static_cast<size_t>(position.x) * texelsPerBlock) *
		       4;
	};
	// the key is the cells byte for byte, padding included: LNDCell is 8 one-byte fields, so equal bytes are equal cells
	// (padding could only miss a repeat, never give a wrong texel)
	const auto bytesOf = [](const lnd::LNDCell* cells) {
		return std::string_view(reinterpret_cast<const char*>(cells), k_CellBytes);
	};

	// A block's texels depend only on its own 17 x 17 cells (its corners, the next blocks' first row and column
	// included) and on what is the same for the whole island (countries, materials, noise, bump, altitude bits,
	// texels per block): the noise and bump maps are read at the texel's place inside the block, never at its place on
	// the island. So a block whose cells are byte for byte those of a block already painted gets a copy of that block's
	// texels. A painted block is only copied from while its texels are still in the image: a later block at the same
	// place (which a land file does not have) paints over it and it is dropped.
	struct Painted
	{
		const lnd::LNDCell* cells;
		glm::ivec2 position;
	};
	std::vector<Painted> painted;
	std::unordered_multimap<size_t, size_t> paintedByHash;
	const auto places = static_cast<size_t>(indexSize.x) * indexSize.y;
	// for each place, the painted block whose texels it holds, if it is still copied from
	std::vector<std::optional<size_t>> sourceAt(places);
	std::vector<bool> written(places, false);
	const auto placeOf = [&indexSize](glm::ivec2 position) {
		return static_cast<size_t>(position.y) * indexSize.x + static_cast<size_t>(position.x);
	};

	for (const auto& block : island.GetBlocks())
	{
		const auto* cells = block.GetCells();
		const auto position = block.GetBlockPosition() - glm::ivec2(extentIndexMin);
		if (cells == nullptr || position.x < 0 || position.y < 0 || position.x >= indexSize.x || position.y >= indexSize.y)
		{
			continue;
		}
		const auto place = placeOf(position);
		if (const auto overwritten = sourceAt[place]; overwritten.has_value())
		{
			const auto [first, last] =
			    paintedByHash.equal_range(std::hash<std::string_view> {}(bytesOf(painted[*overwritten].cells)));
			for (auto it = first; it != last; ++it)
			{
				if (it->second == *overwritten)
				{
					paintedByHash.erase(it);
					break;
				}
			}
			sourceAt[place].reset();
		}
		written[place] = true;

		const auto key = bytesOf(cells);
		const auto hash = std::hash<std::string_view> {}(key);
		const auto [first, last] = paintedByHash.equal_range(hash);
		const auto same = std::find_if(
		    first, last, [&](const auto& entry) { return std::memcmp(painted[entry.second].cells, cells, k_CellBytes) == 0; });
		if (same != last)
		{
			const auto from = tileStart(painted[same->second].position);
			const auto to = tileStart(position);
			for (size_t row = 0; row < texelsPerBlock; ++row)
			{
				std::memcpy(rgba.data() + to + row * width * 4, rgba.data() + from + row * width * 4, rowBytes);
			}
			continue;
		}
		const Target target {
		    .rgba = rgba,
		    .width = width,
		    .origin = position * static_cast<int>(texelsPerBlock),
		    .texelsPerBlock = texelsPerBlock,
		};
		BuildBlock(std::span(cells, k_CellCount), sources, target);
		sourceAt[place] = painted.size();
		paintedByHash.emplace(hash, painted.size());
		painted.push_back({.cells = cells, .position = position});
	}

	// the places no block paints stay clear
	for (int z = 0; z < indexSize.y; ++z)
	{
		for (int x = 0; x < indexSize.x; ++x)
		{
			if (written[placeOf({x, z})])
			{
				continue;
			}
			const auto start = tileStart({x, z});
			for (size_t row = 0; row < texelsPerBlock; ++row)
			{
				std::memset(rgba.data() + start + row * width * 4, 0, rowBytes);
			}
		}
	}
}
