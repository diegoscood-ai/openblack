/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "ModGround.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

TEST(ModGround, APointsCellIsTheGamesOnTheMapOnly)
{
	glm::u16vec2 cell {};
	ASSERT_TRUE(mod_ground::CellOf(1905.0f, 2600.0f, cell));
	EXPECT_EQ(cell.x, 190);
	EXPECT_EQ(cell.y, 260);
	EXPECT_TRUE(mod_ground::CellOf(0.0f, 0.0f, cell));
	EXPECT_FALSE(mod_ground::CellOf(-1.0f, 10.0f, cell));
	EXPECT_FALSE(mod_ground::CellOf(10.0f, 5120.0f, cell));
}

TEST(ModGround, ACellsFlagsAreItsWaterItsCoastAndItsAmbientType)
{
	lnd::LNDCell cell {};
	EXPECT_EQ(mod_ground::FlagsOf(cell), 0u);
	cell.properties.hasWater = 1;
	cell.properties.coastLine = 1;
	// ambient type 3, coastal, in bits 2 to 5, beside the full water bit
	cell.flags = static_cast<uint8_t>((3u << 2) | lnd::LNDCell::k_FullWaterFlag);
	const auto flags = mod_ground::FlagsOf(cell);
	EXPECT_NE(flags & k_ModSdkGroundWater, 0u);
	EXPECT_NE(flags & k_ModSdkGroundCoast, 0u);
	EXPECT_EQ((flags >> k_ModSdkAmbientShift) & 0xFu, 3u);
	EXPECT_STREQ(k_ModSdkAmbients.at(3), "coastal");
	EXPECT_STREQ(k_ModSdkGrounds.at(18), "grass");
	EXPECT_STREQ(k_ModSdkGrounds.at(27), "snow");
	EXPECT_STREQ(k_ModSdkGrounds.at(42), "jungle_floor");
}
