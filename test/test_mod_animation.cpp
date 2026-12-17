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

#include "ModLoader/Animation.h"

using mod_loader::KeyBackground;
using mod_loader::PackFrames;

namespace
{
/// `count` frames of one pixel each, frame f's red f and its alpha `alpha`
std::vector<uint8_t> OnePixelFrames(uint8_t count, uint8_t alpha = 255)
{
	std::vector<uint8_t> frames;
	for (uint8_t f = 0; f < count; ++f)
	{
		frames.insert(frames.end(), {f, 0, 0, alpha});
	}
	return frames;
}
} // namespace

TEST(ModAnimation, NineFramesGoEightAcrossAndOneOnTheNextRow)
{
	const auto frames = OnePixelFrames(9);
	const std::vector<int> delays(9, 40);
	const auto animation = PackFrames(frames, 1, 1, delays);
	EXPECT_EQ(animation.frames, 9u);
	EXPECT_EQ(animation.columns, 8u);
	EXPECT_EQ(animation.atlas.width, 8u);
	EXPECT_EQ(animation.atlas.height, 2u);
	// frame 8 starts the second row; the rest of that row is empty
	EXPECT_EQ(animation.atlas.rgba[(8 * 4) + 0], 8);
	EXPECT_EQ(animation.atlas.rgba[(8 * 4) + 3], 255);
	EXPECT_EQ(animation.atlas.rgba[(9 * 4) + 3], 0);
	EXPECT_EQ(animation.atlas.rgba[(7 * 4) + 0], 7);
	EXPECT_EQ(animation.delays, std::vector<uint32_t>(9, 40));
}

TEST(ModAnimation, FewerFramesThanEightMakeOneRowAndANoDelayIsATenthOfASecond)
{
	const auto frames = OnePixelFrames(3);
	const std::vector<int> delays {20, 0, -5};
	const auto animation = PackFrames(frames, 1, 1, delays);
	EXPECT_EQ(animation.columns, 3u);
	EXPECT_EQ(animation.atlas.width, 3u);
	EXPECT_EQ(animation.atlas.height, 1u);
	EXPECT_EQ(animation.delays, (std::vector<uint32_t> {20, 100, 100}));
	// nothing to pack: no atlas
	EXPECT_EQ(PackFrames({}, 1, 1, delays).frames, 0u);
}

TEST(ModAnimation, TheFirstFramesCornerColourIsSeeThroughUnlessItHasSeeThroughPixelsOfItsOwn)
{
	// two frames of 2 x 1: the corner's colour (10, 20, 30) wherever it is, in both frames, made see-through
	std::vector<uint8_t> frames {10, 20, 30, 255, 99, 0, 0, 255, 99, 0, 0, 255, 10, 20, 30, 255};
	KeyBackground(frames, 2, 1, 2);
	EXPECT_EQ(frames[3], 0);
	EXPECT_EQ(frames[7], 255);
	EXPECT_EQ(frames[11], 255);
	EXPECT_EQ(frames[15], 0);
	// a first frame with a see-through pixel already: left as it is
	std::vector<uint8_t> own {10, 20, 30, 255, 99, 0, 0, 0};
	KeyBackground(own, 2, 1, 1);
	EXPECT_EQ(own[3], 255);
	EXPECT_EQ(own[7], 0);
}
