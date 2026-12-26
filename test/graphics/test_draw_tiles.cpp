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

#include "Graphics/DrawTiles.h"

using namespace openblack::graphics;

TEST(DrawTiles, APlaceTakesTheTileOfItsCells)
{
	constexpr float k_Tile = draw_tiles::k_CellSize * draw_tiles::k_TileCells;
	EXPECT_EQ(draw_tiles::TileOf(0.0f, 0.0f), 0u);
	EXPECT_EQ(draw_tiles::TileOf(k_Tile - 0.01f, 0.0f), 0u);
	EXPECT_EQ(draw_tiles::TileOf(k_Tile, 0.0f), 1u);
	EXPECT_EQ(draw_tiles::TileOf(0.0f, k_Tile), 1u << 16u);
	// before the land's corner: the first tile
	EXPECT_EQ(draw_tiles::TileOf(-5.0f, -5.0f), 0u);
}
