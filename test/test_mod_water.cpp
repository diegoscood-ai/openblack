/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <algorithm>
#include <vector>

#include <gtest/gtest.h>

#include "ModWater.h"

using namespace openblack::mod_water;

namespace
{
constexpr int k_Side = 60;

/// A land of 60 by 60 cells: the open sea along its west edge (x below 8); an inlet joined to it, short and narrow; a
/// wide strait across the land, joined to it; a long narrow river from it to the east edge's land; an enclosed lake;
/// a pond of one cell; and a land cell of the fresh-water ambient type
std::vector<Cell> SyntheticLand()
{
	std::vector<Cell> cells(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	const auto low = [&cells](int x, int z) {
		cells.at((static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z)).low = true;
	};
	for (int x = 0; x < 8; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			low(x, z);
		}
	}
	// the inlet: 7 cells long, 3 wide
	for (int x = 8; x < 15; ++x)
	{
		for (int z = 3; z < 6; ++z)
		{
			low(x, z);
		}
	}
	// the wide strait: 12 wide, 48 long
	for (int x = 8; x < 56; ++x)
	{
		for (int z = 14; z < 26; ++z)
		{
			low(x, z);
		}
	}
	// the river: 2 wide, 50 long, from the sea to the land near the east edge
	for (int x = 8; x < 58; ++x)
	{
		for (int z = 45; z < 47; ++z)
		{
			low(x, z);
		}
	}
	// the lake, 5 by 5, and the pond
	for (int x = 30; x < 35; ++x)
	{
		for (int z = 30; z < 35; ++z)
		{
			low(x, z);
		}
	}
	low(50, 55);
	cells.at((static_cast<size_t>(20) * k_Side) + 52).freshAmbient = true;
	return cells;
}

bool FreshAt(const std::vector<bool>& fresh, int x, int z)
{
	return fresh.at((static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z));
}
} // namespace

TEST(ModWater, TheBodiesCutOffFromTheSeaAndTheLongNarrowRiversAreFresh)
{
	const auto cells = SyntheticLand();
	const auto fresh = FreshWaterOf(cells, k_Side, {.width = 5, .length = 40, .lengthToWidth = 10.0f});
	// the open sea, the inlet joined to it and the wide strait: salt
	EXPECT_FALSE(FreshAt(fresh, 2, 30));
	EXPECT_FALSE(FreshAt(fresh, 12, 4));
	EXPECT_FALSE(FreshAt(fresh, 30, 20));
	EXPECT_FALSE(FreshAt(fresh, 30, 14));
	// the river, from its mouth on the sea to its end: fresh
	EXPECT_TRUE(FreshAt(fresh, 8, 45));
	EXPECT_TRUE(FreshAt(fresh, 30, 46));
	EXPECT_TRUE(FreshAt(fresh, 57, 45));
	// the enclosed lake and the pond: fresh
	EXPECT_TRUE(FreshAt(fresh, 32, 32));
	EXPECT_TRUE(FreshAt(fresh, 50, 55));
	// the land: not water, nor the cell of the fresh-water ambient type above the water (it only marks a lake by it)
	EXPECT_FALSE(FreshAt(fresh, 40, 40));
	EXPECT_FALSE(FreshAt(fresh, 20, 52));
}

TEST(ModWater, ALowCellIsFreshWhenALakesMarkedCellIsNearerThanTheSea)
{
	// the open sea along the west edge (x below 4); a channel one cell wide along z = 30 from it to a pond of 5 by 5
	// (x 20 to 24, z 28 to 32) whose middle cell has the fresh-water ambient type; and a lake of 3 by 3 cut off from both
	// (x 40 to 42, z 10 to 12), unmarked
	std::vector<Cell> cells(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	const auto low = [&cells](int x, int z) {
		cells.at((static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z)).low = true;
	};
	for (int x = 0; x < 4; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			low(x, z);
		}
	}
	for (int x = 4; x < 20; ++x)
	{
		low(x, 30);
	}
	for (int x = 20; x < 25; ++x)
	{
		for (int z = 28; z < 33; ++z)
		{
			low(x, z);
		}
	}
	for (int x = 40; x < 43; ++x)
	{
		for (int z = 10; z < 13; ++z)
		{
			low(x, z);
		}
	}
	cells.at((static_cast<size_t>(22) * k_Side) + 30).freshAmbient = true;
	// rules under which the channel and the pond (21 cells long, from x 4 to 24) are no river (at least 40 long), so
	// only the fill decides them
	const Rules noRiver {.width = 5, .length = 40, .lengthToWidth = 10.0f};
	const auto fresh = FreshWaterOf(cells, k_Side, noRiver);
	// the pond, all of it: nearer its marked cell than the sea
	EXPECT_TRUE(FreshAt(fresh, 22, 30));
	EXPECT_TRUE(FreshAt(fresh, 20, 28));
	EXPECT_TRUE(FreshAt(fresh, 24, 32));
	// along the channel a cell x steps from the map's edge (the sea's cell at x = 0) is 22 - x from the marked cell:
	// fresh from x = 12 (10 against 12), the sea's at x = 11 (11 against 11: as near to both, the sea's) and below
	EXPECT_TRUE(FreshAt(fresh, 19, 30));
	EXPECT_TRUE(FreshAt(fresh, 12, 30));
	EXPECT_FALSE(FreshAt(fresh, 11, 30));
	EXPECT_FALSE(FreshAt(fresh, 5, 30));
	EXPECT_FALSE(FreshAt(fresh, 2, 30));
	// the lake no sea and no mark reaches: fresh
	EXPECT_TRUE(FreshAt(fresh, 41, 11));
	EXPECT_TRUE(FreshAt(fresh, 40, 12));
	// the land between: no water
	EXPECT_FALSE(FreshAt(fresh, 30, 30));
	EXPECT_FALSE(FreshAt(fresh, 12, 31));
}

TEST(ModWater, ALakeMarkedOnlyOnItsBankIsFreshAboutItsMarks)
{
	// the same sea, channel and pond, the pond's mark on the bank above it (x 22, z 33: land, not low) and none in it
	std::vector<Cell> cells(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	const auto low = [&cells](int x, int z) {
		cells.at((static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z)).low = true;
	};
	for (int x = 0; x < 4; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			low(x, z);
		}
	}
	for (int x = 4; x < 20; ++x)
	{
		low(x, 30);
	}
	for (int x = 20; x < 25; ++x)
	{
		for (int z = 28; z < 33; ++z)
		{
			low(x, z);
		}
	}
	cells.at((static_cast<size_t>(22) * k_Side) + 33).freshAmbient = true;
	const Rules noRiver {.width = 5, .length = 40, .lengthToWidth = 10.0f};
	const auto fresh = FreshWaterOf(cells, k_Side, noRiver);
	// the pond, all of it: the low cell beside the mark one step from it, the rest on from there
	EXPECT_TRUE(FreshAt(fresh, 22, 32));
	EXPECT_TRUE(FreshAt(fresh, 22, 30));
	EXPECT_TRUE(FreshAt(fresh, 20, 28));
	EXPECT_TRUE(FreshAt(fresh, 24, 28));
	// along the channel a cell x steps from the sea is 25 - x from the mark (1 to the pond, 2 across it, 22 - x along):
	// fresh from x = 13 (12 against 13), the sea's at x = 12 (13 against 12)
	EXPECT_TRUE(FreshAt(fresh, 13, 30));
	EXPECT_FALSE(FreshAt(fresh, 12, 30));
	EXPECT_FALSE(FreshAt(fresh, 2, 30));
	// the mark's own cell, above the water: no water
	EXPECT_FALSE(FreshAt(fresh, 22, 33));
}

TEST(ModWater, AMarkedCellOnTheSeasEdgeIsTheSeas)
{
	// a marked low cell beside the map's edge is as near to the sea as to itself: the sea's, and so is the sea
	std::vector<Cell> cells(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	for (int z = 0; z < k_Side; ++z)
	{
		cells.at(static_cast<size_t>(z)).low = true;
	}
	cells.at(10).freshAmbient = true;
	const auto fresh = FreshWaterOf(cells, k_Side, {});
	EXPECT_FALSE(FreshAt(fresh, 0, 10));
	EXPECT_FALSE(FreshAt(fresh, 0, 11));
}

TEST(ModWater, ARiverTooShortOrTooWideForItsLengthStaysSalt)
{
	const auto cells = SyntheticLand();
	// longer than the river (50 cells): it is the sea's
	EXPECT_FALSE(FreshAt(FreshWaterOf(cells, k_Side, {.width = 5, .length = 60, .lengthToWidth = 10.0f}), 30, 46));
	// 50 long, 2 wide: 25 times; asked 30 times, it is the sea's
	EXPECT_FALSE(FreshAt(FreshWaterOf(cells, k_Side, {.width = 5, .length = 40, .lengthToWidth = 30.0f}), 30, 46));
	// the enclosed lake stays fresh whatever the rules
	EXPECT_TRUE(FreshAt(FreshWaterOf(cells, k_Side, {.width = 1, .length = 200, .lengthToWidth = 30.0f}), 32, 32));
}

TEST(ModWater, AMapTooSmallForItsSideHasNoFreshWater)
{
	const std::vector<Cell> few(4, Cell {.onLand = true, .low = true});
	const auto fresh = FreshWaterOf(few, k_Side, {});
	ASSERT_EQ(fresh.size(), static_cast<size_t>(k_Side) * k_Side);
	EXPECT_TRUE(std::ranges::none_of(fresh, [](bool cell) { return cell; }));
}

TEST(ModWater, ARiverBedsCellsAreFreshWater)
{
	// a bed 10 m wide along z = 205, from x = 100 to 300 (two triangles), over a land with no water
	std::vector<Cell> cells(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	const std::vector<glm::vec2> bed = {{100.0f, 200.0f}, {300.0f, 200.0f}, {300.0f, 210.0f},
	                                    {100.0f, 200.0f}, {300.0f, 210.0f}, {100.0f, 210.0f}};
	MarkRiverBeds(cells, k_Side, bed, 10.0f);
	const auto fresh = FreshWaterOf(cells, k_Side, {});
	EXPECT_TRUE(FreshAt(fresh, 10, 20));
	EXPECT_TRUE(FreshAt(fresh, 20, 20));
	EXPECT_TRUE(FreshAt(fresh, 29, 20));
	// beside it, and past its ends: not
	EXPECT_FALSE(FreshAt(fresh, 20, 19));
	EXPECT_FALSE(FreshAt(fresh, 20, 21));
	EXPECT_FALSE(FreshAt(fresh, 9, 20));
	EXPECT_FALSE(FreshAt(fresh, 30, 20));
	// a bed off the map marks nothing
	const std::vector<glm::vec2> away = {{-50.0f, -50.0f}, {-40.0f, -50.0f}, {-40.0f, -40.0f}};
	std::vector<Cell> none(static_cast<size_t>(k_Side) * k_Side, Cell {.onLand = true});
	MarkRiverBeds(none, k_Side, away, 10.0f);
	EXPECT_TRUE(std::ranges::none_of(none, [](const Cell& cell) { return cell.riverBed; }));
}
