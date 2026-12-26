/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/RowMap.h"

using openblack::graphics::RowMap;

TEST(RowMap, EntriesAreWalkedByIndexWhateverTheirOrder)
{
	RowMap<int> map;
	map.insert_or_assign(9, 90);
	map.insert_or_assign(2, 20);
	map.insert_or_assign(5, 50);
	std::vector<std::pair<uint32_t, int>> walked(map.begin(), map.end());
	EXPECT_EQ(walked, (std::vector<std::pair<uint32_t, int>> {{2, 20}, {5, 50}, {9, 90}}));
	ASSERT_NE(map.find(5), map.end());
	EXPECT_EQ(map.find(5)->second, 50);
	EXPECT_EQ(map.find(4), map.end());
	EXPECT_TRUE(map.contains(9));
	map.insert_or_assign(5, 55);
	EXPECT_EQ(map.find(5)->second, 55);
	EXPECT_EQ(map.size(), 3u);
	map.erase(2);
	EXPECT_FALSE(map.contains(2));
}

TEST(RowMap, SealSortsTheAppendedEntriesAndKeepsTheLastOfARow)
{
	RowMap<int> map;
	map.Append(7, 1);
	map.Append(3, 2);
	map.Append(7, 3);
	map.Append(1, 4);
	map.Seal();
	std::vector<std::pair<uint32_t, int>> walked(map.begin(), map.end());
	EXPECT_EQ(walked, (std::vector<std::pair<uint32_t, int>> {{1, 4}, {3, 2}, {7, 3}}));
}

TEST(RowMap, TheSameEntriesInAnotherOrderMakeTheSameMap)
{
	RowMap<int> a;
	RowMap<int> b;
	for (const uint32_t row : {4u, 1u, 8u, 2u})
	{
		a.Append(row, static_cast<int>(row) * 10);
	}
	for (const uint32_t row : {8u, 2u, 1u, 4u})
	{
		b.Append(row, static_cast<int>(row) * 10);
	}
	a.Seal();
	b.Seal();
	EXPECT_TRUE(std::equal(a.begin(), a.end(), b.begin(), b.end()));
}

TEST(RowMap, APatchGivesTheMapRebuiltFromScratch)
{
	RowMap<int> map {{1, 10}, {4, 40}, {6, 60}, {9, 90}};
	// rows 4 and 9 written again: 4 has no entry now, 9 a new one; row 7 gains one, row 1 a new value
	EXPECT_TRUE(map.Patch({4, 9, 7, 1}, {{9, 91}, {7, 70}, {1, 11}}));
	const RowMap<int> rebuilt {{1, 11}, {6, 60}, {7, 70}, {9, 91}};
	EXPECT_TRUE(std::equal(map.begin(), map.end(), rebuilt.begin(), rebuilt.end()));
}

TEST(RowMap, APatchWithNothingToTakeOutOrPutInDoesNothing)
{
	RowMap<int> map {{2, 20}, {3, 30}};
	EXPECT_FALSE(map.Patch({}, {}));
	const RowMap<int> same {{2, 20}, {3, 30}};
	EXPECT_TRUE(std::equal(map.begin(), map.end(), same.begin(), same.end()));
}
