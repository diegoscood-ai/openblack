/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The land's texel rule without the painting (block_texture::TexelMaterials, ShadedColour and InputsOf), on synthetic
// countries, materials and cells: which entry of a country a texel's weighted altitude and noise pick, the colour a
// pair of materials gives, and what a texel of a block is painted from (its weighted altitude, its noise and bump, its
// corners' countries and weights).

#include <cstdint>

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/BlockTexture.h"
#include "3D/CoastAlpha.h"

using namespace openblack;

namespace
{
constexpr size_t k_MapTexels = 256 * 256;
constexpr int k_Side = block_texture::k_CellsPerSide;

/// A country whose entry for level l is materials {l % 7, (3 l) % 11} with coefficient l, so that each level's entry
/// can be told from the others'
std::unique_ptr<lnd::LNDCountry> LevelCountry()
{
	auto country = std::make_unique<lnd::LNDCountry>();
	for (uint32_t level = 0; level < country->materials.size(); ++level)
	{
		country->materials.at(level) = {.indices = {level % 7u, (3u * level) % 11u}, .coefficient = level};
	}
	return country;
}

lnd::LNDCell& At(std::vector<lnd::LNDCell>& cells, int x, int z)
{
	return cells.at(static_cast<size_t>(x) * k_Side + static_cast<size_t>(z));
}

/// 17 x 17 cells at one altitude (8 bits) and in one country, none of open sea
std::vector<lnd::LNDCell> FlatCells(uint8_t altitude, uint8_t country)
{
	std::vector<lnd::LNDCell> cells(static_cast<size_t>(k_Side) * k_Side);
	for (auto& cell : cells)
	{
		cell.altitude = altitude;
		cell.properties.country = country;
	}
	return cells;
}
} // namespace

TEST(TexelMaterials, NoneBelowAltitudeOne)
{
	const auto country = LevelCountry();
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0, 0), std::nullopt);
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0xFF, 200), std::nullopt); // the noise does not lift it
	EXPECT_EQ(block_texture::TexelMaterials(*country, -5, 0), std::nullopt);
	// 0x100: level 1, {1 % 7, 3 % 11, 1}
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0x100, 0),
	          (block_texture::MaterialPair {.index0 = 1, .index1 = 3, .coefficient = 1}));
}

TEST(TexelMaterials, TheLevelIsTheAltitudesHighBitsLiftedByTheNoise)
{
	const auto country = LevelCountry();
	// 0x1234 >> 8 = 18, + 5 = level 23: {23 % 7 = 2, 69 % 11 = 3, 23}
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0x1234, 5),
	          (block_texture::MaterialPair {.index0 = 2, .index1 = 3, .coefficient = 23}));
	// the low byte is dropped: 0x12FF is level 18 + 5 too
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0x12FF, 5), block_texture::TexelMaterials(*country, 0x1234, 5));
	// 0x80 + 0x7F = 255: {255 % 7 = 3, 765 % 11 = 6, 255}
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0x80FF, 0x7F),
	          (block_texture::MaterialPair {.index0 = 3, .index1 = 6, .coefficient = 255}));
	// 0x80 + 0x80 = 256 and a 10-bit hill (1019 + 0) both stay at level 255
	EXPECT_EQ(block_texture::TexelMaterials(*country, 0x8000, 0x80), block_texture::TexelMaterials(*country, 0x80FF, 0x7F));
	EXPECT_EQ(block_texture::TexelMaterials(*country, 255 * 1023, 0), block_texture::TexelMaterials(*country, 0x80FF, 0x7F));
}

TEST(TexelMaterials, ShadedColourOfOneMaterial)
{
	// one material, white (31, 31, 31): bump 128 halves the 5-bit channels into the nibbles' top bits
	const std::vector<uint16_t> texels(k_MapTexels, 0x7FFF);
	const block_texture::Materials materials {.texels = texels, .count = 1};
	const block_texture::MaterialPair one {.index0 = 0, .index1 = 0, .coefficient = 77}; // the coefficient is not read
	// red (0x7C00 x 128) >> 10 = 0xF80 -> 0xF00, green (0x3E0 x 128) >> 9 = 0xF8 -> 0xF0, blue (0x1F x 128) >> 8 = 0xF
	EXPECT_EQ(block_texture::ShadedColour(one, 0x80, materials, 0), 0xFFF);
	// bump 64: red 0x7C0 -> 0x700, green 0x7C -> 0x70, blue 0x7
	EXPECT_EQ(block_texture::ShadedColour(one, 0x40, materials, 0), 0x777);
	// bump 255 saturates every channel at 15
	EXPECT_EQ(block_texture::ShadedColour(one, 0xFF, materials, 0), 0xFFF);
	// bump 0 is black
	EXPECT_EQ(block_texture::ShadedColour(one, 0, materials, 0), 0);
	// a material the land does not have, and a texel outside the map, read as black
	EXPECT_EQ(block_texture::ShadedColour({.index0 = 1, .index1 = 1, .coefficient = 0}, 0x80, materials, 0), 0);
	EXPECT_EQ(block_texture::ShadedColour(one, 0x80, materials, k_MapTexels), 0);
}

TEST(TexelMaterials, ShadedColourOfTwoMaterialsWeighsTheCoefficientOutOf256)
{
	// material 0 pure red (0x7C00), material 1 pure blue (0x001F)
	std::vector<uint16_t> texels(2 * k_MapTexels, 0);
	std::fill(texels.begin(), texels.begin() + k_MapTexels, uint16_t {0x7C00});
	std::fill(texels.begin() + k_MapTexels, texels.end(), uint16_t {0x001F});
	const block_texture::Materials materials {.texels = texels, .count = 2};
	// coefficient 64, bump 128: red ((0x7C00 x 64) x 128) >> 18 = 0x3E0 -> 0x300; blue ((31 x 192) x 128) >> 16 = 11
	EXPECT_EQ(block_texture::ShadedColour({.index0 = 0, .index1 = 1, .coefficient = 64}, 0x80, materials, 5), 0x30B);
	// coefficient 256: red alone, 0x7C00 x 256 x 128 >> 18 = 0xF80 -> 0xF00; blue 0
	EXPECT_EQ(block_texture::ShadedColour({.index0 = 0, .index1 = 1, .coefficient = 256}, 0x80, materials, 5), 0xF00);
	// coefficient 0: blue alone, 31 x 256 x 128 >> 16 = 15
	EXPECT_EQ(block_texture::ShadedColour({.index0 = 0, .index1 = 1, .coefficient = 0}, 0x80, materials, 5), 0x00F);
	// the texel index picks the place in each material: a green texel of material 1 at index 9 only
	texels.at(k_MapTexels + 9) = 0x03E0;
	// coefficient 0, bump 128: green (0x3E0 x 256 x 128) >> 17 = 0xF8 -> 0xF0
	EXPECT_EQ(block_texture::ShadedColour({.index0 = 0, .index1 = 1, .coefficient = 0}, 0x80, materials, 9), 0x0F0);
}

TEST(TexelMaterials, CountryTexelIsTheCoastAlphaOverTheShadedColour)
{
	const auto country = LevelCountry();
	std::vector<uint16_t> texels(11 * k_MapTexels);
	for (size_t t = 0; t < texels.size(); ++t)
	{
		texels[t] = static_cast<uint16_t>((t * 2654435761u) >> 7);
	}
	const block_texture::Materials materials {.texels = texels, .count = 11};
	for (const int32_t h : {0, 0xFF, 0x100, 0x180, 0x2FF, 0x400, 0x1234, 0x9000, 255 * 1023})
	{
		for (const uint8_t noise : {uint8_t {0}, uint8_t {0x13}, uint8_t {0x80}, uint8_t {0xFF}})
		{
			for (const uint8_t bump : {uint8_t {0}, uint8_t {0x80}, uint8_t {0xC7}})
			{
				const size_t index = static_cast<size_t>(h) % k_MapTexels;
				const auto pair = block_texture::TexelMaterials(*country, h, noise);
				const uint16_t expected =
				    pair.has_value() ? static_cast<uint16_t>((coast::CoastAlphaNibble(h, noise) << 12) |
				                                             block_texture::ShadedColour(*pair, bump, materials, index))
				                     : uint16_t {0};
				EXPECT_EQ(block_texture::CountryTexel(*country, h, noise, bump, materials, index), expected)
				    << "h " << h << " noise " << int {noise} << " bump " << int {bump};
			}
		}
	}
}

TEST(TexelMaterials, InputsOfAFlatBlock)
{
	std::vector<lnd::LNDCountry> countries(2);
	std::vector<uint8_t> noise(k_MapTexels);
	std::vector<uint8_t> bump(k_MapTexels);
	for (size_t t = 0; t < k_MapTexels; ++t)
	{
		noise[t] = static_cast<uint8_t>(t * 7);
		bump[t] = static_cast<uint8_t>(t * 13);
	}
	const auto cells = FlatCells(10, 1);
	const block_texture::Sources sources {.countries = countries, .materials = {}, .noise = noise, .bump = bump};
	const auto inputs = block_texture::InputsOf(cells, sources, {5, 7});
	ASSERT_TRUE(inputs.has_value());
	// the cone weights add up to 255: h = 255 x 10
	EXPECT_EQ(inputs->h, 2550);
	// x 256 + z = 5 x 256 + 7 = 1287; noise 1287 x 7 = 9009 -> 0x31, bump 1287 x 13 = 16731 -> 0x5B
	EXPECT_EQ(inputs->mapIndex, 1287u);
	EXPECT_EQ(inputs->noise, 0x31);
	EXPECT_EQ(inputs->bump, 0x5B);
	EXPECT_TRUE(inputs->single);
	EXPECT_EQ(inputs->countries, (std::array<uint8_t, 4> {1, 1, 1, 1}));
	// texel (5, 7) is the cell's texel i = 5, j = 7
	EXPECT_EQ(inputs->weights, coast::GetConeWeights().at(5 * 16 + 7));

	// maps too small read as noise 0 and bump 128
	const block_texture::Sources noMaps {.countries = countries, .materials = {}, .noise = {}, .bump = {}};
	const auto plain = block_texture::InputsOf(cells, noMaps, {5, 7});
	ASSERT_TRUE(plain.has_value());
	EXPECT_EQ(plain->noise, 0);
	EXPECT_EQ(plain->bump, 0x80);
}

TEST(TexelMaterials, InputsOfACellWithFourCorners)
{
	std::vector<lnd::LNDCountry> countries(3);
	auto cells = FlatCells(0, 0);
	// texel (35, 69) is in cell (2, 4) at i = 3, j = 5; its corners in the weights' order are cells (2, 4), (2, 5),
	// (3, 5), (3, 4)
	At(cells, 2, 4).altitude = 10;
	At(cells, 2, 5).altitude = 20;
	At(cells, 3, 5).altitude = 30;
	At(cells, 3, 4).altitude = 40;
	At(cells, 2, 4).properties.country = 0;
	At(cells, 2, 5).properties.country = 1;
	At(cells, 3, 5).properties.country = 2;
	At(cells, 3, 4).properties.country = 9; // more than the land has: its last
	const block_texture::Sources sources {.countries = countries, .materials = {}, .noise = {}, .bump = {}};
	const auto inputs = block_texture::InputsOf(cells, sources, {35, 69});
	ASSERT_TRUE(inputs.has_value());
	const auto& w = coast::GetConeWeights().at(3 * 16 + 5);
	EXPECT_EQ(inputs->weights, w);
	// h = w0 x 10 + w1 x 20 + w2 x 30 + w3 x 40
	EXPECT_EQ(inputs->h, w[0] * 10 + w[1] * 20 + w[2] * 30 + w[3] * 40);
	EXPECT_EQ(inputs->countries, (std::array<uint8_t, 4> {0, 1, 2, 2}));
	EXPECT_FALSE(inputs->single);
	EXPECT_EQ(inputs->mapIndex, 35u * 256u + 69u);

	// 10 altitude bits: the high bits come from the save colour's low bits, 0x100 + 10 = 266 at the first corner
	At(cells, 2, 4).saveColor = 0x01;
	const block_texture::Sources tenBits {.countries = countries, .materials = {}, .noise = {}, .bump = {}, .altitudeBits = 10};
	const auto high = block_texture::InputsOf(cells, tenBits, {35, 69});
	ASSERT_TRUE(high.has_value());
	EXPECT_EQ(high->h, w[0] * 266 + w[1] * 20 + w[2] * 30 + w[3] * 40);
	// with 8 bits the save colour is not altitude
	EXPECT_EQ(block_texture::InputsOf(cells, sources, {35, 69})->h, inputs->h);
}

TEST(TexelMaterials, NoInputsWhereTheBlockIsLeftClear)
{
	std::vector<lnd::LNDCountry> countries(1);
	auto cells = FlatCells(10, 0);
	const block_texture::Sources sources {.countries = countries, .materials = {}, .noise = {}, .bump = {}};
	// a cell of open sea is clear in all its texels, the first corner deciding
	At(cells, 1, 0).flags = 0x02;
	EXPECT_FALSE(block_texture::InputsOf(cells, sources, {16, 0}).has_value());
	EXPECT_FALSE(block_texture::InputsOf(cells, sources, {31, 15}).has_value());
	// the cell before it along x has it as a corner only: still painted
	EXPECT_TRUE(block_texture::InputsOf(cells, sources, {15, 0}).has_value());
	// outside the block's 256 x 256
	EXPECT_FALSE(block_texture::InputsOf(cells, sources, {-1, 0}).has_value());
	EXPECT_FALSE(block_texture::InputsOf(cells, sources, {0, 256}).has_value());
	EXPECT_TRUE(block_texture::InputsOf(cells, sources, {255, 255}).has_value());
	// too few cells, or an island without countries
	EXPECT_FALSE(block_texture::InputsOf(std::span(cells).first(cells.size() - 1), sources, {0, 0}).has_value());
	const block_texture::Sources noCountries {.countries = {}, .materials = {}, .noise = {}, .bump = {}};
	EXPECT_FALSE(block_texture::InputsOf(cells, noCountries, {0, 0}).has_value());
}
