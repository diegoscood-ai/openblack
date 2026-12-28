/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The retexture mod's ground detail (land_detail): the materials it reads at a texel are the ones the block texture
// mixes there, its colour stays finite on black, and the pictures' sizes it takes

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/BlockTexture.h"
#include "3D/CoastAlpha.h"
#include "3D/LandDetail.h"

using namespace openblack;

namespace
{
constexpr size_t k_Materials = 6;
constexpr size_t k_Texels = static_cast<size_t>(lnd::LNDMaterial::k_Width) * lnd::LNDMaterial::k_Height;

/// Material m's one colour, a B5G5R5 word
uint16_t FlatColour(size_t m)
{
	const auto r = static_cast<uint16_t>((m * 5 + 3) & 31U);
	const auto g = static_cast<uint16_t>((m * 11 + 7) & 31U);
	const auto b = static_cast<uint16_t>((m * 17 + 1) & 31U);
	return static_cast<uint16_t>((r << 10U) | (g << 5U) | b);
}

/// k_Materials flat materials, one after another
std::vector<uint16_t> FlatMaterials()
{
	std::vector<uint16_t> texels(k_Materials * k_Texels);
	for (size_t m = 0; m < k_Materials; ++m)
	{
		std::fill_n(texels.begin() + static_cast<std::ptrdiff_t>(m * k_Texels), k_Texels, FlatColour(m));
	}
	return texels;
}

/// Two countries, each level of two random materials and a random coefficient
std::vector<lnd::LNDCountry> RandomCountries(std::mt19937& random)
{
	std::vector<lnd::LNDCountry> countries(2);
	std::uniform_int_distribution<uint32_t> material(0, k_Materials - 1);
	std::uniform_int_distribution<uint32_t> coefficient(0, 256);
	for (auto& country : countries)
	{
		for (auto& entry : country.materials)
		{
			entry.indices = {material(random), material(random)};
			entry.coefficient = coefficient(random);
		}
	}
	return countries;
}

/// The colour (0 to 15 a channel) of the shares, each material's flat colour, as the bake shades it with the bump
/// (saturated at 15)
std::array<float, 3> SharesColour(const std::vector<land_detail::Share>& shares, uint8_t bump)
{
	std::array<float, 3> sum {};
	for (const auto& share : shares)
	{
		const uint16_t colour = FlatColour(share.material);
		const std::array<float, 3> channels {static_cast<float>((colour >> 10U) & 31U),
		                                     static_cast<float>((colour >> 5U) & 31U), static_cast<float>(colour & 31U)};
		for (size_t c = 0; c < 3; ++c)
		{
			sum.at(c) += channels.at(c) * static_cast<float>(share.weight);
		}
	}
	for (auto& channel : sum)
	{
		channel = std::min(channel / static_cast<float>(land_detail::k_WholeWeight) * static_cast<float>(bump) / 256.0f, 15.0f);
	}
	return sum;
}
} // namespace

// the shares say which materials the bake mixes at a texel and by how much: their colours mixed by the shares give
// the bake's texel, to the bake's own rounding
TEST(LandDetail, TheSharesMixTheMaterialsTheBlockTextureMixes)
{
	std::mt19937 random(7);
	const auto texels = FlatMaterials();
	const block_texture::Materials materials {.texels = texels, .count = k_Materials};
	std::uniform_int_distribution<uint32_t> altitude(2, 255);
	std::uniform_int_distribution<uint32_t> byte(0, 255);
	std::uniform_int_distribution<int> place(0, 15);
	std::uniform_int_distribution<uint32_t> country(0, 1);
	for (int trial = 0; trial < 2000; ++trial)
	{
		const auto countries = RandomCountries(random);
		const std::array<uint16_t, 4> altitudes {
		    static_cast<uint16_t>(altitude(random)), static_cast<uint16_t>(altitude(random)),
		    static_cast<uint16_t>(altitude(random)), static_cast<uint16_t>(altitude(random))};
		const std::array<uint8_t, 4> corners {static_cast<uint8_t>(country(random)), static_cast<uint8_t>(country(random)),
		                                      static_cast<uint8_t>(country(random)), static_cast<uint8_t>(country(random))};
		const auto noise = static_cast<uint8_t>(byte(random) & 0x3FU);
		const uint8_t bump = 0x80;
		const int i = place(random);
		const int j = place(random);
		const auto& weights = coast::GetConeWeights().at(static_cast<size_t>(i * 16 + j));
		int32_t h = 0;
		for (size_t k = 0; k < 4; ++k)
		{
			h += static_cast<int32_t>(weights.at(k)) * altitudes.at(k);
		}
		std::array<uint16_t, 4> painted {};
		for (size_t k = 0; k < 4; ++k)
		{
			painted.at(k) = block_texture::CountryTexel(countries.at(corners.at(k)), h, noise, bump, materials, 0);
		}
		const auto texel = block_texture::BlendCorners(painted, weights);
		const auto shares = land_detail::TexelShares(countries, altitudes, corners, noise, i, j);
		ASSERT_FALSE(shares.empty());
		ASSERT_LE(shares.size(), 8U);
		uint32_t total = 0;
		for (const auto& share : shares)
		{
			total += share.weight;
		}
		// every share: the whole texel
		EXPECT_EQ(total, land_detail::k_WholeWeight);
		const auto predicted = SharesColour(shares, bump);
		const std::array<float, 3> baked {static_cast<float>((texel >> 8U) & 15U), static_cast<float>((texel >> 4U) & 15U),
		                                  static_cast<float>(texel & 15U)};
		for (size_t c = 0; c < 3; ++c)
		{
			// the bake truncates to 4 bits in each country, then again in the blend
			EXPECT_NEAR(baked.at(c), predicted.at(c), 2.0f) << "trial " << trial << " channel " << c;
		}
	}
}

TEST(LandDetail, AClearTexelHasNoShares)
{
	std::mt19937 random(3);
	const auto countries = RandomCountries(random);
	EXPECT_TRUE(land_detail::TexelShares(countries, {0, 0, 0, 0}, {0, 0, 0, 0}, 200, 4, 4).empty());
	EXPECT_TRUE(land_detail::TexelShares({}, {9, 9, 9, 9}, {0, 0, 0, 0}, 0, 4, 4).empty());
	EXPECT_TRUE(land_detail::TexelShares(countries, {9, 9, 9, 9}, {0, 0, 0, 0}, 0, 16, 4).empty());
	// one material for the level: the whole texel
	std::vector<lnd::LNDCountry> one(1);
	for (auto& entry : one.front().materials)
	{
		entry.indices = {3, 3};
	}
	EXPECT_EQ(land_detail::TexelShares(one, {9, 9, 9, 9}, {0, 0, 0, 0}, 0, 4, 4),
	          (std::vector<land_detail::Share> {{.material = 3, .weight = land_detail::k_WholeWeight}}));
}

// the ratio's floor: a black material or a black block gives black, never a number that is not one; a fully lit one
// stays lit; the land's own picture as the mod's leaves the block as it is
TEST(LandDetail, TheDetailStaysFiniteOnBlackAndKeepsTheBlockWhereNothingChanged)
{
	const std::array black {land_detail::Sample {.weight = 1.0f, .high = glm::vec3(0.0f), .low = glm::vec3(0.0f)}};
	const auto onBlack = land_detail::DetailColour(glm::vec3(0.0f), black);
	EXPECT_EQ(onBlack, glm::vec3(0.0f));
	// a bright picture over a black material: the block's black, times the bounded ratio
	const std::array bright {land_detail::Sample {.weight = 1.0f, .high = glm::vec3(1.0f), .low = glm::vec3(0.0f)}};
	const auto lifted = land_detail::DetailColour(glm::vec3(0.0f), bright);
	EXPECT_EQ(lifted, glm::vec3(0.0f));
	const auto bounded = land_detail::DetailColour(glm::vec3(0.01f), bright);
	EXPECT_TRUE(std::isfinite(bounded.x) && std::isfinite(bounded.y) && std::isfinite(bounded.z));
	// (0.01, with the picture's difference added at the block's brightness over the floor: 1 x 0.01 / (1 / 32))
	EXPECT_NEAR(bounded.x, 0.33f, 1e-5f);
	const std::array lit {land_detail::Sample {.weight = 1.0f, .high = glm::vec3(1.0f), .low = glm::vec3(1.0f)}};
	EXPECT_EQ(land_detail::DetailColour(glm::vec3(1.0f), lit), glm::vec3(1.0f));
	const std::array same {
	    land_detail::Sample {.weight = 0.25f, .high = glm::vec3(0.5f, 0.2f, 0.7f), .low = glm::vec3(0.5f, 0.2f, 0.7f)},
	    land_detail::Sample {.weight = 0.75f, .high = glm::vec3(0.1f, 0.9f, 0.3f), .low = glm::vec3(0.1f, 0.9f, 0.3f)}};
	const auto kept = land_detail::DetailColour(glm::vec3(0.4f, 0.6f, 0.2f), same);
	EXPECT_NEAR(kept.x, 0.4f, 1e-5f);
	EXPECT_NEAR(kept.y, 0.6f, 1e-5f);
	EXPECT_NEAR(kept.z, 0.2f, 1e-5f);
	// a picture twice as bright doubles the block, clamped at 1
	const std::array twice {land_detail::Sample {.weight = 1.0f, .high = glm::vec3(0.8f), .low = glm::vec3(0.4f)}};
	EXPECT_NEAR(land_detail::DetailColour(glm::vec3(0.3f), twice).x, 0.6f, 1e-5f);
	EXPECT_EQ(land_detail::DetailColour(glm::vec3(0.7f), twice).x, 1.0f);
	EXPECT_EQ(land_detail::DetailColour(glm::vec3(0.7f), {}), glm::vec3(0.7f));
}

// a footprint painted over the ground keeps its own colour with the picture's detail on it, never one channel blown
// up: a grey print over sand that has little blue was turned blue-violet when the block was multiplied by the pictures'
// ratio channel by channel (user, 2026-12-19: the terrain mod's footprints blue and violet by the temple)
TEST(LandDetail, AFootprintKeepsItsOwnColourOverTheModsPicture)
{
	const std::array sand {
	    land_detail::Sample {.weight = 1.0f, .high = glm::vec3(0.65f, 0.50f, 0.05f), .low = glm::vec3(0.60f, 0.45f, 0.03f)}};
	const glm::vec3 print(0.20f, 0.20f, 0.20f);
	const auto drawn = land_detail::DetailColour(print, sand);
	// grey still: no channel more than a few hundredths from the others, and the blue not above the red
	EXPECT_NEAR(drawn.x, drawn.y, 0.02f);
	EXPECT_LE(drawn.z, drawn.x);
	EXPECT_NEAR(drawn.x, 0.2f + 0.05f * (0.6f / 1.08f), 1e-4f);
	// the channel by channel ratio would have given the blue a third more than the red
	const glm::vec3 byRatio = print * sand[0].high / sand[0].low;
	EXPECT_GT(byRatio.z, byRatio.x * 1.4f);
	// a picture with less of a channel than the land's own never takes it below 0: clamped
	const std::array less {
	    land_detail::Sample {.weight = 1.0f, .high = glm::vec3(0.5f, 0.5f, 0.0f), .low = glm::vec3(0.5f, 0.5f, 0.5f)}};
	const auto clamped = land_detail::DetailColour(glm::vec3(0.5f, 0.5f, 0.0f), less);
	EXPECT_EQ(clamped.z, 0.0f);
	EXPECT_NEAR(clamped.x, 0.5f, 1e-5f);
	// the ground as the material paints it, lit or shaded (block = s low): s high, as before
	const auto shaded = land_detail::DetailColour(0.5f * sand[0].low, sand);
	EXPECT_NEAR(shaded.x, 0.5f * 0.65f, 1e-4f);
	EXPECT_NEAR(shaded.z, 0.5f * 0.05f, 1e-4f);
}

// a mod's picture is drawn at its own size from 64 to 4096, halved to the cap; another shape is refused, saying why
TEST(LandDetail, APictureIsDrawnAtItsOwnSizeUpToTheCap)
{
	for (const uint32_t side : {256U, 512U, 1024U, 2048U})
	{
		EXPECT_EQ(land_detail::SideOf(side, side, 4096), side);
		EXPECT_EQ(land_detail::SideOf(side, side, 0), side);
	}
	EXPECT_EQ(land_detail::SideOf(2048, 2048, 1024), 1024U);
	EXPECT_EQ(land_detail::SideOf(4096, 4096, 512), 512U);
	EXPECT_EQ(land_detail::SideOf(64, 64, 512), 64U);
	EXPECT_EQ(land_detail::SideOf(1024, 512, 4096).error(), "it is 1024 x 512, not square");
	EXPECT_EQ(land_detail::SideOf(300, 300, 4096).error(), "it is 300 x 300: its side is not a power of two (64 to 4096)");
	EXPECT_EQ(land_detail::SideOf(32, 32, 4096).error(), "it is 32 x 32: its side is 64 to 4096");
	EXPECT_EQ(land_detail::SideOf(8192, 8192, 4096).error(), "it is 8192 x 8192: its side is 64 to 4096");
}

TEST(LandDetail, TheTablesTheShaderReadsHoldTheCountriesConesAndCells)
{
	std::vector<lnd::LNDCountry> countries(2);
	countries[1].materials[7] = {.indices = {4, 9}, .coefficient = 256};
	countries[1].materials[8] = {.indices = {2, 2}, .coefficient = 90};
	const auto table = land_detail::CountryTable(countries);
	ASSERT_EQ(table.size(), 2U * 256 * 4);
	EXPECT_EQ((std::array {table[(256 + 7) * 4], table[(256 + 7) * 4 + 1], table[(256 + 7) * 4 + 2], table[(256 + 7) * 4 + 3]}),
	          (std::array<uint8_t, 4> {4, 9, 0, 1}));
	EXPECT_EQ((std::array {table[(256 + 8) * 4], table[(256 + 8) * 4 + 1], table[(256 + 8) * 4 + 2], table[(256 + 8) * 4 + 3]}),
	          (std::array<uint8_t, 4> {2, 2, 90, 0}));
	const auto cones = land_detail::ConeTable();
	ASSERT_EQ(cones.size(), 16U * 16 * 4);
	const auto& weights = coast::GetConeWeights().at(3 * 16 + 11);
	for (size_t k = 0; k < 4; ++k)
	{
		// i = 3, j = 11
		EXPECT_EQ(cones[(3 * 16 + 11) * 4 + k], weights.at(k));
	}
	lnd::LNDCell cell {};
	cell.altitude = 0x34;
	cell.saveColor = 0x02;
	cell.properties.country = 5;
	EXPECT_EQ(land_detail::CellTexel(cell, 8), (std::array<uint8_t, 4> {0x34, 0, 5, 0}));
	EXPECT_EQ(land_detail::CellTexel(cell, 10), (std::array<uint8_t, 4> {0x34, 0x02, 5, 0}));
	cell.flags = lnd::LNDCell::k_FullWaterFlag;
	EXPECT_EQ(land_detail::CellTexel(cell, 8)[3], 255);
}

TEST(LandDetail, APictureIsScaledByItsNearestFourTexels)
{
	const std::vector<uint8_t> two {0, 0, 0, 255, 200, 0, 0, 255, 0, 100, 0, 255, 200, 100, 0, 255};
	const auto same = land_detail::LinearResize(two, 2, 2, 2);
	EXPECT_EQ(same, two);
	const auto four = land_detail::LinearResize(two, 2, 2, 4);
	ASSERT_EQ(four.size(), 4U * 4 * 4);
	// the corners keep their texels (edges clamped), the middle is mixed
	EXPECT_EQ(four[0], 0);
	EXPECT_EQ(four[3 * 4], 200);
	EXPECT_EQ(four[(15 * 4) + 1], 100);
	EXPECT_EQ(four[(1 * 4)], 50);
	EXPECT_EQ(four[(2 * 4)], 150);
	const auto down = land_detail::LinearResize(two, 2, 2, 1);
	EXPECT_EQ(down[0], 100);
	EXPECT_EQ(down[1], 50);
}
