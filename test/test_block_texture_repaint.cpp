/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A block's texture repainted from the land's texel rule alone gives byte for byte what block_texture::BuildBlock paints.
// Each texel is repainted from block_texture::InputsOf (its weighted altitude, noise, bump, corner countries and cone
// weights), TexelMaterials of each corner's country, the coast alpha over ShadedColour of those materials, and
// BlendCorners where the corners' countries differ; it is compared with BuildBlock's RGBA8 texel. What is compared is
// BuildBlock's whole output: the materials, the bump, the coast alpha and the country blend, which is the block texture
// before the bake adds the prints, the shadows and the rest (BlockBake, BlockPrints, BlockShadows), none of which is
// compared here. On Land1.lnd's blocks (skipped without the game data) and on synthetic blocks: random countries,
// materials, noise and bump, cells of open sea, 8 and 10 altitude bits, and fewer texels per block than 256.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <filesystem>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/BlockTexture.h"
#include "3D/CoastAlpha.h"
#include "Graphics/Argb4444.h"

using namespace openblack;

namespace
{
constexpr size_t k_MapTexels = 256 * 256;
constexpr size_t k_CellCount = static_cast<size_t>(block_texture::k_CellsPerSide) * block_texture::k_CellsPerSide;

/// How many texels of each kind a comparison met, so that a test can tell it compared more than clear texels
struct Counts
{
	size_t compared {0};
	size_t differing {0};
	size_t clear {0};
	size_t undersea {0};
	size_t single {0};
	size_t blended {0};
};

/// The original's texel `texel` of a block from the texel rule alone, as an ARGB4444 word
uint16_t Repaint(std::span<const lnd::LNDCell> cells, const block_texture::Sources& sources, glm::ivec2 texel, Counts& counts)
{
	const auto inputs = block_texture::InputsOf(cells, sources, texel);
	if (!inputs.has_value())
	{
		++counts.clear;
		return 0;
	}
	const auto paint = [&](size_t corner) -> uint16_t {
		const auto pair =
		    block_texture::TexelMaterials(sources.countries[inputs->countries.at(corner)], inputs->h, inputs->noise);
		if (!pair.has_value())
		{
			++counts.undersea;
			return 0;
		}
		const auto alpha = static_cast<uint16_t>(coast::CoastAlphaNibble(inputs->h, inputs->noise) << 12);
		return static_cast<uint16_t>(alpha |
		                             block_texture::ShadedColour(*pair, inputs->bump, sources.materials, inputs->mapIndex));
	};
	if (inputs->single)
	{
		++counts.single;
		return paint(0);
	}
	++counts.blended;
	return block_texture::BlendCorners({paint(0), paint(1), paint(2), paint(3)}, inputs->weights);
}

/// BuildBlock's texels of one block against the repainted ones, byte for byte
void CompareBlock(std::span<const lnd::LNDCell> cells, const block_texture::Sources& sources, uint16_t texelsPerBlock,
                  Counts& counts)
{
	const size_t side = texelsPerBlock;
	std::vector<uint8_t> rgba(side * side * 4, 0xCD);
	block_texture::BuildBlock(cells, sources,
	                          {.rgba = rgba, .width = side, .origin = {0, 0}, .texelsPerBlock = texelsPerBlock});
	for (size_t tz = 0; tz < side; ++tz)
	{
		for (size_t tx = 0; tx < side; ++tx)
		{
			// the original's texel under this one, as BuildBlock picks it
			const glm::ivec2 texel {static_cast<int>(tx * coast::k_TexelsPerBlock / side),
			                        static_cast<int>(tz * coast::k_TexelsPerBlock / side)};
			const auto expected = graphics::argb4444::Unpack(Repaint(cells, sources, texel, counts));
			++counts.compared;
			if (!std::equal(expected.begin(), expected.end(), rgba.begin() + static_cast<std::ptrdiff_t>((tz * side + tx) * 4)))
			{
				++counts.differing;
			}
		}
	}
}

std::filesystem::path Land1Path()
{
	if (const char* env = std::getenv("OPENBLACK_LAND1_LND"))
	{
		return env;
	}
	if (const char* game = std::getenv("OPENBLACK_GAME_PATH"); game != nullptr && *game != '\0')
	{
		return std::filesystem::path(game) / "Data" / "Landscape" / "Land1.lnd";
	}
	return {};
}

/// `count` countries over `materialCount` materials, with one and two material entries and every coefficient from 0
/// to 256
std::vector<lnd::LNDCountry> RandomCountries(std::mt19937& random, size_t count, uint32_t materialCount)
{
	std::uniform_int_distribution<uint32_t> material(0, materialCount - 1);
	std::uniform_int_distribution<uint32_t> coefficient(0, 256);
	std::uniform_int_distribution<int> percent(0, 99);
	std::vector<lnd::LNDCountry> countries(count);
	for (auto& country : countries)
	{
		for (auto& entry : country.materials)
		{
			const auto first = material(random);
			entry.indices = {first, percent(random) < 30 ? first : material(random)};
			entry.coefficient = coefficient(random);
		}
	}
	return countries;
}

/// 17 x 17 random cells: altitudes over the whole range of `altitudeBits` and some at 0, countries 0 to 4 (more than the three
/// the test's land has, so that the last stands in), some cells of open sea; and, every other call, in large patches of one
/// country so that both single and blended texels are met
std::vector<lnd::LNDCell> RandomCells(std::mt19937& random, uint8_t altitudeBits, bool patches)
{
	std::uniform_int_distribution<int> altitude(0, (1 << altitudeBits) - 1);
	std::uniform_int_distribution<int> country(0, 4);
	std::uniform_int_distribution<int> percent(0, 99);
	std::vector<lnd::LNDCell> cells(k_CellCount);
	for (size_t c = 0; c < cells.size(); ++c)
	{
		auto& cell = cells[c];
		// a tenth at altitude 0, whose corner texels are below altitude 1 and clear
		const auto value = percent(random) < 10 ? uint16_t {0} : static_cast<uint16_t>(altitude(random));
		cell.altitude = static_cast<uint8_t>(value & 0xFFu);
		cell.saveColor = static_cast<uint8_t>(value >> 8u);
		const auto x = c / block_texture::k_CellsPerSide;
		cell.properties.country = patches ? static_cast<uint8_t>(x / 6) : static_cast<uint8_t>(country(random));
		cell.flags = percent(random) < 5 ? uint8_t {0x02} : uint8_t {0};
	}
	return cells;
}
} // namespace

TEST(BlockTextureRepaint, SyntheticBlocksRepaintAsBuildBlockPaints)
{
	std::mt19937 random(1222);
	constexpr uint32_t k_Materials = 5;
	std::vector<uint16_t> materials(k_Materials * k_MapTexels);
	std::vector<uint8_t> noise(k_MapTexels);
	std::vector<uint8_t> bump(k_MapTexels);
	std::uniform_int_distribution<int> word(0, 0xFFFF);
	std::uniform_int_distribution<int> byte(0, 0xFF);
	std::ranges::generate(materials, [&] { return static_cast<uint16_t>(word(random)); });
	std::ranges::generate(noise, [&] { return static_cast<uint8_t>(byte(random)); });
	std::ranges::generate(bump, [&] { return static_cast<uint8_t>(byte(random)); });
	// one material more than the land has, read as black
	const auto countries = RandomCountries(random, 3, k_Materials + 1);
	Counts counts;
	for (const uint8_t altitudeBits : {uint8_t {8}, uint8_t {10}})
	{
		const block_texture::Sources sources {
		    .countries = countries,
		    .materials = {.texels = materials, .count = k_Materials},
		    .noise = noise,
		    .bump = bump,
		    .altitudeBits = altitudeBits,
		};
		for (int block = 0; block < 4; ++block)
		{
			const auto cells = RandomCells(random, altitudeBits, block % 2 == 0);
			for (const uint16_t texelsPerBlock : {uint16_t {256}, uint16_t {37}})
			{
				CompareBlock(cells, sources, texelsPerBlock, counts);
			}
		}
	}
	EXPECT_EQ(counts.differing, 0u) << "of " << counts.compared;
	// 2 bit counts x 4 blocks x (256^2 + 37^2) texels = 8 x (65 536 + 1 369) = 8 x 66 905 = 535 240
	EXPECT_EQ(counts.compared, 535240u);
	EXPECT_GT(counts.clear, 0u);
	EXPECT_GT(counts.undersea, 0u);
	EXPECT_GT(counts.single, 0u);
	EXPECT_GT(counts.blended, 0u);
}

// The synthetic twin above covers the same rule without the data; this one is Land1's own countries, materials, noise
// and bump, all its blocks at 256 texels per block and every eighth at 64
TEST(BlockTextureRepaint, Land1BlocksRepaintAsBuildBlockPaints)
{
	const auto path = Land1Path();
	if (!std::filesystem::exists(path))
	{
		GTEST_SKIP() << "no Land1.lnd at " << path.string();
	}
	const auto file = std::make_unique<lnd::LNDFile>();
	ASSERT_EQ(file->Open(path), lnd::LNDResult::Success);
	ASSERT_FALSE(file->GetBlocks().empty());
	ASSERT_FALSE(file->GetCountries().empty());
	// the materials' texels one after another, as the island keeps them for its painter
	const auto& landMaterials = file->GetMaterials();
	std::vector<uint16_t> materials(landMaterials.size() * k_MapTexels);
	for (size_t m = 0; m < landMaterials.size(); ++m)
	{
		std::memcpy(materials.data() + m * k_MapTexels, landMaterials[m].texels.data(), k_MapTexels * sizeof(uint16_t));
	}
	const auto& extra = file->GetExtra();
	const block_texture::Sources sources {
	    .countries = file->GetCountries(),
	    .materials = {.texels = materials, .count = landMaterials.size()},
	    .noise = extra.noise.texels,
	    .bump = extra.bump.texels,
	    .altitudeBits = file->GetAltitudeBits(),
	};
	Counts counts;
	size_t index = 0;
	for (const auto& block : file->GetBlocks())
	{
		CompareBlock(block.cells, sources, 256, counts);
		if (index++ % 8 == 0)
		{
			CompareBlock(block.cells, sources, 64, counts);
		}
	}
	EXPECT_EQ(counts.differing, 0u) << "of " << counts.compared;
	EXPECT_GT(counts.single, 0u);
	// the land has country borders, and sea below altitude 1
	EXPECT_GT(counts.blended, 0u);
	EXPECT_GT(counts.clear + counts.undersea, 0u);
}
