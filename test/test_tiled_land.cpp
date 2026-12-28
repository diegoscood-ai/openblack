/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/3D/TiledLand.h: a land laid n x n times in memory, each copy moved by whole lands (debug only).

#include <gtest/gtest.h>

#include "3D/TiledLand.h"

using namespace openblack;

namespace
{
LandData TwoBlocks()
{
	LandData land;
	land.blocks.resize(2);
	land.blocks[0].index = 1;
	land.blocks[0].blockX = 1;
	land.blocks[0].blockZ = 2;
	land.blocks[0].mapX = 160.0f;
	land.blocks[0].mapZ = 320.0f;
	land.blocks[0].highestAltitude = 40;
	land.blocks[1].index = 2;
	land.blocks[1].blockX = 31;
	land.blocks[1].blockZ = 0;
	land.blocks[1].mapX = 4960.0f;
	land.blocks[1].mapZ = 0.0f;
	land.countries.resize(3);
	land.noise.assign(16, 7);
	land.blockIndexLookup[(1 << 5) + 2] = 1;
	return land;
}
} // namespace

TEST(TiledLand, OneCopyIsTheLandAsItIs)
{
	const auto land = TwoBlocks();
	const auto same = tiled_land::Tiled(land, 1);
	EXPECT_EQ(same.blocks.size(), 2u);
	EXPECT_EQ(same.blocksPerSide, 32u);
	EXPECT_EQ(same.blocks[1].blockX, 31u);
}

TEST(TiledLand, TwoCopiesASideMakeALandOf64BlocksWithEachCopyMovedByWholeLands)
{
	const auto land = TwoBlocks();
	const auto tiled = tiled_land::Tiled(land, 2);
	// 2 blocks x 2 x 2 copies = 8, 32 x 2 = 64 blocks a side
	ASSERT_EQ(tiled.blocks.size(), 8u);
	EXPECT_EQ(tiled.blocksPerSide, 64u);
	// copy (0, 0) is the land's own blocks, in its order, with their numbers
	EXPECT_EQ(tiled.blocks[0].blockX, 1u);
	EXPECT_EQ(tiled.blocks[0].index, 1u);
	EXPECT_EQ(tiled.blocks[1].blockX, 31u);
	// copy (0, 1), blocks 2 and 3: z moved by 32 blocks and 32 x 160 = 5120 map units; numbers + 1 x 2 blocks
	EXPECT_EQ(tiled.blocks[2].blockX, 1u);
	EXPECT_EQ(tiled.blocks[2].blockZ, 34u);
	EXPECT_FLOAT_EQ(tiled.blocks[2].mapZ, 320.0f + 5120.0f);
	EXPECT_EQ(tiled.blocks[2].index, 3u);
	// copy (1, 0), blocks 4 and 5: x moved by 32; block 31 becomes 63, at 4960 + 5120 = 10080
	EXPECT_EQ(tiled.blocks[5].blockX, 63u);
	EXPECT_EQ(tiled.blocks[5].blockZ, 0u);
	EXPECT_FLOAT_EQ(tiled.blocks[5].mapX, 10080.0f);
	EXPECT_EQ(tiled.blocks[5].index, 2u + 2u * 2u);
	// copy (1, 1), blocks 6 and 7: both moved; the cells and the altitude come with the block
	EXPECT_EQ(tiled.blocks[6].blockX, 33u);
	EXPECT_EQ(tiled.blocks[6].blockZ, 34u);
	EXPECT_EQ(tiled.blocks[6].highestAltitude, 40u);
	// the land's countries and maps are shared, and the file's table keeps the first copy's
	EXPECT_EQ(tiled.countries.size(), 3u);
	EXPECT_EQ(tiled.noise, land.noise);
	EXPECT_EQ(tiled.blockIndexLookup, land.blockIndexLookup);
}
