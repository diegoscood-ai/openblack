/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>
#include <vector>

#include <gtest/gtest.h>

#include "ModGroundColour.h"

using namespace openblack::mod_ground_colour;

namespace
{
constexpr uint32_t k_Side = 256;

/// A 256 by 256 RGBA8 texture, each texel's colour from `at`
template <typename At>
std::vector<uint8_t> TextureOf(At at)
{
	std::vector<uint8_t> rgba(static_cast<size_t>(k_Side) * k_Side * 4);
	for (uint32_t y = 0; y < k_Side; ++y)
	{
		for (uint32_t x = 0; x < k_Side; ++x)
		{
			const std::array<uint8_t, 3> colour = at(x, y);
			const size_t i = ((static_cast<size_t>(y) * k_Side) + x) * 4;
			rgba[i + 0] = colour[0];
			rgba[i + 1] = colour[1];
			rgba[i + 2] = colour[2];
			rgba[i + 3] = 255;
		}
	}
	return rgba;
}
} // namespace

TEST(ModGroundColour, EachColourHasItsClass)
{
	EXPECT_EQ(ClassOf(0.0f, 1.0f, 0.0f), ColourClass::Green);
	EXPECT_EQ(ClassOf(1.0f, 1.0f, 1.0f), ColourClass::Pale);
	EXPECT_EQ(ClassOf(0.4f, 0.4f, 0.4f), ColourClass::Grey);
	// hue 60 x (0.75 - 0.45) / 0.45 = 40, saturation 0.5, value 0.9: sand
	EXPECT_EQ(ClassOf(0.9f, 0.75f, 0.45f), ColourClass::Sandy);
	// the same hue darker (value 0.4): earth
	EXPECT_EQ(ClassOf(0.4f, 0.25f, 0.1f), ColourClass::Brown);
	// a green too dark to count (value 0.1): neither green nor grey (saturation 1), so brown
	EXPECT_EQ(ClassOf(0.0f, 0.1f, 0.0f), ColourClass::Brown);
}

TEST(ModGroundColour, TheSharesCountTheAveragedBlocks)
{
	// the left half green, the right half white: 32 of the 64 blocks a row each
	const auto halves = TextureOf([](uint32_t x, uint32_t /*y*/) {
		return x < k_Side / 2 ? std::array<uint8_t, 3> {0, 255, 0} : std::array<uint8_t, 3> {255, 255, 255};
	});
	const auto shares = SharesOf(halves, k_Side, k_Side);
	EXPECT_FLOAT_EQ(shares.green, 0.5f);
	EXPECT_FLOAT_EQ(shares.pale, 0.5f);
	EXPECT_FLOAT_EQ(FertilityOf(shares), 0.5f);
	// white and black texels in turn: each 4 by 4 block's mean is 127.5, rounded to 128 (value 0.502): grey, not pale
	const auto checker = TextureOf([](uint32_t x, uint32_t y) {
		return ((x + y) % 2) == 0 ? std::array<uint8_t, 3> {255, 255, 255} : std::array<uint8_t, 3> {0, 0, 0};
	});
	EXPECT_FLOAT_EQ(SharesOf(checker, k_Side, k_Side).grey, 1.0f);
	EXPECT_FLOAT_EQ(FertilityOf(SharesOf(checker, k_Side, k_Side)), 0.0f);
}

TEST(ModGroundColour, BrownCountsHalfAndAMalformedTextureIsAllBrown)
{
	const auto earth = TextureOf([](uint32_t /*x*/, uint32_t /*y*/) { return std::array<uint8_t, 3> {102, 64, 26}; });
	EXPECT_FLOAT_EQ(SharesOf(earth, k_Side, k_Side).brown, 1.0f);
	EXPECT_FLOAT_EQ(FertilityOf(SharesOf(earth, k_Side, k_Side)), k_BrownFertility);
	const std::vector<uint8_t> tooShort(16, 0);
	EXPECT_FLOAT_EQ(SharesOf(tooShort, k_Side, k_Side).brown, 1.0f);
}
