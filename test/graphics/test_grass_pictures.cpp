/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/Graphics/GrassPictures.h: the grass's pictures' drawn texels and their order from the sparsest to the fullest.
// Synthetic pictures

#include <cstdint>

#include <algorithm>
#include <array>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/GrassPictures.h"

using namespace openblack::graphics;

// A picture's drawn texels: their mean colour and their share of it times its width over its height
TEST(GrassPictures, APicturesDrawnTexelsAreItsMeanColourAndArea)
{
	// 4 wide, 2 tall: two texels drawn (alpha 255 and 128), one under the cut (127), the rest clear
	std::vector<uint8_t> rgba(4 * 2 * 4, 0);
	const std::array<uint8_t, 4> red {255, 0, 0, 255};
	const std::array<uint8_t, 4> blue {0, 0, 255, 128};
	const std::array<uint8_t, 4> under {0, 255, 0, 127};
	std::copy(red.begin(), red.end(), rgba.begin());
	std::copy(blue.begin(), blue.end(), rgba.begin() + 4);
	std::copy(under.begin(), under.end(), rgba.begin() + 8);
	const auto drawn = grass_pictures::DrawnOf(rgba, 4, 2);
	EXPECT_FLOAT_EQ(drawn.colour.r, 0.5f);
	EXPECT_FLOAT_EQ(drawn.colour.g, 0.0f);
	EXPECT_FLOAT_EQ(drawn.colour.b, 0.5f);
	// 2 of 8 texels drawn, the picture twice as wide as it is tall: 0.25 x 2
	EXPECT_FLOAT_EQ(drawn.area, 0.5f);
	// none drawn: nothing
	EXPECT_EQ(grass_pictures::DrawnOf(std::vector<uint8_t>(16, 0), 2, 2), grass_pictures::Drawn {});
}

// The pictures go from the sparsest to the fullest by their drawn area, equal ones in their own order
TEST(GrassPictures, ThePicturesGoFromTheSparsestToTheFullest)
{
	const std::array pictures {grass_pictures::Drawn {.area = 0.3f}, grass_pictures::Drawn {.area = 0.1f},
	                           grass_pictures::Drawn {.area = 0.3f}, grass_pictures::Drawn {.area = 0.2f}};
	EXPECT_EQ(grass_pictures::FullnessOrder(pictures), (std::vector<size_t> {1, 3, 0, 2}));
	EXPECT_TRUE(grass_pictures::FullnessOrder({}).empty());
}

