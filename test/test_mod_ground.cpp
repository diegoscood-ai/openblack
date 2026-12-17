/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <functional>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/LandIslandInterface.h"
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

TEST(ModGround, TheOverlayDrawsEachGroundInItsFamilysColour)
{
	EXPECT_EQ(mod_ground::FamilyOf(18).name, "meadow");
	EXPECT_EQ(mod_ground::FamilyOf(19).name, "meadow");
	EXPECT_EQ(mod_ground::FamilyOf(42).name, "jungle");
	EXPECT_EQ(mod_ground::FamilyOf(7).name, "beach");
	EXPECT_EQ(mod_ground::FamilyOf(8).name, "beach");
	EXPECT_EQ(mod_ground::FamilyOf(15).name, "rock");
	EXPECT_EQ(mod_ground::FamilyOf(27).name, "snow");
	EXPECT_EQ(mod_ground::FamilyOf(5).name, "earth");
	EXPECT_EQ(mod_ground::FamilyOf(2).name, "water");
	EXPECT_EQ(mod_ground::FamilyOf(0).name, "other");
	EXPECT_EQ(mod_ground::FamilyOf(99).name, "other");
	// every family its own colour, each half seen through
	EXPECT_NE(mod_ground::FamilyOf(18).colour, mod_ground::FamilyOf(5).colour);
	EXPECT_EQ(mod_ground::FamilyOf(18).colour >> 24U, mod_ground::FamilyOf(7).colour >> 24U);
	EXPECT_GT(mod_ground::FamilyOf(18).colour >> 24U, 0u);
}

TEST(ModGround, ACellIsDrawnWithItsCountrysTwoMaterialsAtItsAltitude)
{
	std::vector<lnd::LNDCountry> countries(2);
	// the second country, at altitude 40: the first material weighing 64 of 256, the second the rest
	countries[1].materials.at(40) = {.indices = {0, 1}, .coefficient = 64};
	std::vector<LandMaterialInfo> materials(2);
	materials[0] = {.type = 5, .colour = {0.3f, 0.32f, 0.1f}};
	materials[1] = {.type = 18, .colour = {0.35f, 0.4f, 0.1f}};
	lnd::LNDCell cell {};
	cell.properties.country = 1;
	const auto drawn = mod_ground::DrawnOf(cell, 40, countries, materials);
	EXPECT_EQ(drawn.first, 5u);
	EXPECT_EQ(drawn.second, 18u);
	EXPECT_FLOAT_EQ(drawn.firstShare, 0.25f);
	EXPECT_FLOAT_EQ(drawn.firstColour.y, 0.32f);
	EXPECT_FLOAT_EQ(drawn.secondColour.y, 0.4f);
	// past the tables: nothing drawn
	cell.properties.country = 2;
	EXPECT_EQ(mod_ground::DrawnOf(cell, 40, countries, materials).second, 0u);
	cell.properties.country = 1;
	countries[1].materials.at(41) = {.indices = {7, 9}, .coefficient = 0};
	EXPECT_EQ(mod_ground::DrawnOf(cell, 41, countries, materials).first, 0u);
}

// The entry a cell is drawn with, as the land's blocks pick it: its altitude scaled by 255 / 256 plus the land's
// noise there, at most the last
TEST(ModGround, ACellsMaterialEntryIsItsAltitudeScaledPlusTheLandsNoise)
{
	EXPECT_EQ(mod_ground::DrawnEntry(0, 0), 0);
	EXPECT_EQ(mod_ground::DrawnEntry(40, 0), 39);
	EXPECT_EQ(mod_ground::DrawnEntry(40, 25), 64);
	EXPECT_EQ(mod_ground::DrawnEntry(256, 0), 255);
	EXPECT_EQ(mod_ground::DrawnEntry(200, 200), 255);
	EXPECT_EQ(mod_ground::DrawnEntry(1000, 0), 255);
}

TEST(ModGround, FreshWaterIsALakesOrARiversCellNotTheSeas)
{
	const auto ambient = [](uint32_t type) { return type << k_ModSdkAmbientShift; };
	EXPECT_TRUE(mod_ground::IsFreshWater(ambient(2)));
	EXPECT_TRUE(mod_ground::IsFreshWater(ambient(9) | k_ModSdkGroundCoast));
	EXPECT_FALSE(mod_ground::IsFreshWater(ambient(1) | k_ModSdkGroundWater));
	EXPECT_FALSE(mod_ground::IsFreshWater(ambient(3) | k_ModSdkGroundCoast));
	EXPECT_FALSE(mod_ground::IsFreshWater(0));
	EXPECT_STREQ(k_ModSdkAmbients.at(2), "fresh_water");
	EXPECT_STREQ(k_ModSdkAmbients.at(9), "running_water");
}

TEST(ModGround, ACellsDistanceToFreshWaterIsToTheNearestFreshCellsCentreWithinReach)
{
	// a lake cell two cells along x from the cell, and the sea one along z
	const auto flagsAt = [](int dx, int dz) -> uint32_t {
		if (dx == 2 && dz == 0)
		{
			return 2U << k_ModSdkAmbientShift;
		}
		return dz == 1 ? (1U << k_ModSdkAmbientShift) | k_ModSdkGroundWater : 0U;
	};
	constexpr float k_Far = 1000.0f;
	const auto distances = mod_ground::FreshWaterAround(flagsAt, 2, k_Far);
	// the cell 20 m away, its neighbour along x 10 m, the one back along x out of reach, and one across a corner
	EXPECT_FLOAT_EQ(distances[4], 20.0f);
	EXPECT_FLOAT_EQ(distances[5], 10.0f);
	EXPECT_FLOAT_EQ(distances[3], k_Far);
	EXPECT_NEAR(distances[8], 10.0f * std::sqrt(2.0f), 1e-4f);
	// within no reach, only a fresh cell itself
	EXPECT_FLOAT_EQ(mod_ground::FreshWaterAround(flagsAt, 0, k_Far)[4], k_Far);
	EXPECT_FLOAT_EQ(mod_ground::FreshWaterAround([](int, int) { return 2U << k_ModSdkAmbientShift; }, 0, k_Far)[4], 0.0f);
}

TEST(ModGround, AMaterialsColourAboutAPlaceIsItsBoxAtThePlaceInItsBlock)
{
	std::vector<uint8_t> small(32 * 32 * 3, 0);
	// the box of row 3 (x from 15 to 20 within the block) and column 5 (z from 25 to 30) white
	const size_t at = ((3 * 32) + 5) * 3;
	small[at] = small[at + 1] = small[at + 2] = 255;
	EXPECT_FLOAT_EQ(mod_ground::MaterialColourAt(small, {17.0f, 27.0f}).g, 1.0f);
	// the same place in the next block along x, and in the one before along z
	EXPECT_FLOAT_EQ(mod_ground::MaterialColourAt(small, {177.0f, 27.0f}).g, 1.0f);
	EXPECT_FLOAT_EQ(mod_ground::MaterialColourAt(small, {17.0f, 27.0f - 160.0f}).g, 1.0f);
	// x and z not swapped
	EXPECT_FLOAT_EQ(mod_ground::MaterialColourAt(small, {27.0f, 17.0f}).g, 0.0f);
	EXPECT_FLOAT_EQ(mod_ground::MaterialColourAt({}, {17.0f, 27.0f}).g, 0.0f);
}

namespace
{
/// A material's small picture (32 by 32 boxes, rgb) of a green, with the boxes `pale` says drawn near white
std::vector<uint8_t> SmallPicture(const std::function<bool(int, int)>& pale)
{
	std::vector<uint8_t> small(32 * 32 * 3);
	for (int row = 0; row < 32; ++row)
	{
		for (int column = 0; column < 32; ++column)
		{
			const auto at = static_cast<size_t>((row * 32) + column) * 3;
			const bool white = pale(row, column);
			small[at] = white ? 220 : 70;
			small[at + 1] = white ? 222 : 110;
			small[at + 2] = white ? 210 : 40;
		}
	}
	return small;
}
} // namespace

TEST(ModGround, AFigurePaintedInAMaterialIsFoundByItsBoxesAndSnowyStreaksAreNot)
{
	// a figure: thick pale strokes, two bands 3 boxes wide (about 18% of the boxes)
	const auto figure =
	    SmallPicture([](int row, int column) { return (row >= 8 && row < 11) || (column >= 20 && column < 23); });
	const auto boxes = mod_ground::FigureBoxesOf(figure);
	ASSERT_EQ(boxes.size(), 1024u);
	EXPECT_TRUE(boxes[(9 * 32) + 2]);
	EXPECT_FALSE(boxes[(2 * 32) + 2]);
	// snowy streaks: a pale box every 24th, under the figure share
	EXPECT_TRUE(
	    mod_ground::FigureBoxesOf(SmallPicture([](int row, int column) { return ((row * 32) + column) % 24 == 0; })).empty());
	// a plain green: none
	EXPECT_TRUE(mod_ground::FigureBoxesOf(SmallPicture([](int, int) { return false; })).empty());
	// too small a picture: none
	EXPECT_TRUE(mod_ground::FigureBoxesOf(std::vector<uint8_t>(12, 255)).empty());
}

TEST(ModGround, APlaceFallsOnTheFigureBoxAsItsColourIsRead)
{
	const auto figure =
	    SmallPicture([](int row, int column) { return (row >= 8 && row < 11) || (column >= 20 && column < 23); });
	const auto boxes = mod_ground::FigureBoxesOf(figure);
	ASSERT_FALSE(boxes.empty());
	// rows run along x: x 9 boxes in (45 m into its block), z 2 boxes in (12 m), as MaterialColourAt reads it
	const glm::vec2 onIt(160.0f + 47.0f, 320.0f + 12.0f);
	EXPECT_TRUE(mod_ground::OnFigure(boxes, onIt));
	EXPECT_NEAR(mod_ground::MaterialColourAt(figure, onIt).r, 220.0f / 255.0f, 1e-5f);
	const glm::vec2 off(160.0f + 12.0f, 320.0f + 12.0f);
	EXPECT_FALSE(mod_ground::OnFigure(boxes, off));
	EXPECT_FALSE(mod_ground::OnFigure({}, onIt));
}

TEST(ModGround, ThePlaceDrawnColourIsItsTwoMaterialsBoxesMixedByTheirShares)
{
	std::vector<LandMaterialInfo> materials(2);
	materials[0].small.assign(32 * 32 * 3, 0);
	materials[1].small.assign(32 * 32 * 3, 255);
	// the first material a quarter of the cell, the second the rest
	mod_ground::DrawnMaterials drawn;
	drawn.firstIndex = 0;
	drawn.secondIndex = 1;
	drawn.firstShare = 0.25f;
	const auto colour = mod_ground::DrawnColourAt(drawn, materials, {12.0f, 34.0f});
	ASSERT_TRUE(colour.has_value());
	EXPECT_FLOAT_EQ(colour->r, 0.75f);
	// a material past the land's: nothing
	drawn.secondIndex = 5;
	EXPECT_FALSE(mod_ground::DrawnColourAt(drawn, materials, {12.0f, 34.0f}).has_value());
	drawn.secondIndex.reset();
	EXPECT_FALSE(mod_ground::DrawnColourAt(drawn, materials, {12.0f, 34.0f}).has_value());
}
