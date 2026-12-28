/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <vector>

#include <gtest/gtest.h>

#include "Graphics/ModTextureMips.h"

using namespace openblack::graphics::mod_texture_mips;

namespace
{
/// A picture of `width` by `height`, transparent and black, with an opaque green square of `side` in its middle
std::vector<uint8_t> GreenSquare(uint16_t width, uint16_t height, uint16_t side)
{
	std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4, 0);
	for (int y = (height - side) / 2; y < (height + side) / 2; ++y)
	{
		for (int x = (width - side) / 2; x < (width + side) / 2; ++x)
		{
			auto* texel = &rgba[((static_cast<size_t>(y) * width) + x) * 4];
			texel[1] = 200;
			texel[3] = 255;
		}
	}
	return rgba;
}
} // namespace

TEST(ModTextureMips, TheTransparentTexelsNextToThePictureTakeItsColour)
{
	Level level {.width = 8, .height = 8, .rgba = GreenSquare(8, 8, 4)};
	Dilate(level, 1);
	// the ring round the square is green now, still transparent; the corners two away are not reached by one pass
	const auto* ring = &level.rgba[((1 * 8) + 2) * 4];
	EXPECT_EQ(ring[1], 200);
	EXPECT_EQ(ring[3], 0);
	EXPECT_EQ(level.rgba[1], 0);
	Dilate(level, 4);
	EXPECT_EQ(level.rgba[1], 200);
	EXPECT_EQ(level.rgba[3], 0);
}

TEST(ModTextureMips, EveryLevelDownToOneTexelKeepsTheCutOutsCoverage)
{
	const auto levels = Chain(GreenSquare(16, 12, 8), 16, 12);
	ASSERT_EQ(levels.size(), 5U);
	EXPECT_EQ(levels[1].width, 8);
	EXPECT_EQ(levels[1].height, 6);
	EXPECT_EQ(levels[4].width, 1);
	EXPECT_EQ(levels[4].height, 1);
	// no dark fringe: every texel of every level is green
	for (const auto& level : levels)
	{
		ASSERT_EQ(level.rgba.size(), static_cast<size_t>(level.width) * level.height * 4);
		for (size_t t = 0; t < level.rgba.size(); t += 4)
		{
			EXPECT_EQ(level.rgba[t + 1], 200);
		}
	}
	// a third of level 0 is drawn (64 of 192 texels): the 2 by 1 level, whose texels average below the cut-out, has its
	// alpha raised until both are drawn
	size_t drawn = 0;
	for (size_t t = 3; t < levels[3].rgba.size(); t += 4)
	{
		drawn += levels[3].rgba[t] >= k_Cutout ? 1U : 0U;
	}
	EXPECT_EQ(drawn, 2U);
	EXPECT_TRUE(Chain({}, 0, 0).empty());
}
