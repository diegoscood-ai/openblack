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
	// the land: not water, but the cell of the fresh-water ambient type
	EXPECT_FALSE(FreshAt(fresh, 40, 40));
	EXPECT_TRUE(FreshAt(fresh, 20, 52));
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
