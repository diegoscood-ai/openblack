/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/ECS/Systems/PropRows.h: the carried props' spare room, the first block walked again, and a range's fit, and a prop's
// destroy that moves another thing's walk place.

#include <cstddef>

#include <vector>

#include <gtest/gtest.h>

#include "ECS/Systems/PropRows.h"

using namespace openblack::ecs::systems::prop_rows;

// A quarter more, at least eight
TEST(PropRows, aPropMeshsRangeKeepsAQuarterMoreAndAtLeastEight)
{
	// 0 + max(8, 0) = 8; 10 + max(8, 2) = 18; 32 + max(8, 8) = 40; 100 + max(8, 25) = 125
	EXPECT_EQ(Capacity(0), 8u);
	EXPECT_EQ(Capacity(10), 18u);
	EXPECT_EQ(Capacity(32), 40u);
	EXPECT_EQ(Capacity(100), 125u);
}

// The block that holds the first prop's place starts the rows walked again
TEST(PropRows, theFirstBlockWalkedAgainHoldsTheFirstProp)
{
	// 1000 / 256 = 3 (whole), 3 x 256 = 768; 256 -> 256; 255 -> 0; 0 -> 0
	EXPECT_EQ(FirstBlockRow(1000, 256), 768u);
	EXPECT_EQ(FirstBlockRow(256, 256), 256u);
	EXPECT_EQ(FirstBlockRow(255, 256), 0u);
	EXPECT_EQ(FirstBlockRow(0, 256), 0u);
	// no block size: from the start
	EXPECT_EQ(FirstBlockRow(1000, 0), 0u);
}

// An exact range fits only filled to its count; a spare one while it holds a carried prop, up to its room
TEST(PropRows, aRangeFitsItsCountOrItsRoom)
{
	// exact (no spare room): filled == count, whatever its props
	EXPECT_TRUE(Fits(5, 0, 5, 5, false));
	EXPECT_FALSE(Fits(4, 0, 5, 5, false));
	EXPECT_FALSE(Fits(6, 0, 5, 6, false));
	// spare (count 5, room 13), one prop among the rows: 1..13 rows fit, 14 do not
	EXPECT_TRUE(Fits(5, 1, 5, 13, true));
	EXPECT_TRUE(Fits(13, 1, 5, 13, true));
	EXPECT_TRUE(Fits(1, 1, 5, 13, true));
	EXPECT_FALSE(Fits(14, 1, 5, 13, true));
	// no row at all: a layout made now has no range for the mesh
	EXPECT_FALSE(Fits(0, 0, 5, 13, true));
}

// A spare range whose last carried prop went does not fit, though its other things fill it: a layout made now gives
// that mesh no spare room, so every range after it would start elsewhere
TEST(PropRows, aSpareRangeWithNoPropLeftDoesNotFit)
{
	// 4 rows (a pot on the ground, say), none a prop: 4 <= 13, but props 0
	EXPECT_FALSE(Fits(4, 0, 5, 13, true));
	// the same rows with one prop among them fit
	EXPECT_TRUE(Fits(4, 1, 5, 13, true));
	// all props: 13 of 13
	EXPECT_TRUE(Fits(13, 13, 5, 13, true));
}

// A range of a mesh with carried props keeps the environment map's drawing it was laid out with only while its rows
// agree: all mapped for a mapped layout, at least one not for an unmapped one
TEST(PropRows, aPropComeOrGoneThatTurnsTheEnvironmentMapDoesNotFit)
{
	// laid out mapped: 0 unmapped rows -> (0 == 0) == true, fits; 1 unmapped (a prop with no map came) -> false == true
	EXPECT_TRUE(KeepsEnvironmentMap(0, true));
	EXPECT_FALSE(KeepsEnvironmentMap(1, true));
	// laid out unmapped: 2 unmapped rows -> (2 == 0) == false, i.e. false == false, fits; 0 unmapped (the last unmapped
	// prop went) -> true == false, does not
	EXPECT_TRUE(KeepsEnvironmentMap(2, false));
	EXPECT_FALSE(KeepsEnvironmentMap(0, false));
}

namespace
{

// A storage's entries as ids, a carried prop's negative; destroying the entry at `place` fills the gap with the last
// entry, as the registry's storages do
std::vector<int> DestroyAt(std::vector<int> packed, size_t place)
{
	packed[place] = packed.back();
	packed.pop_back();
	return packed;
}

// The walk of the things that are not props: newest first (from the storage's end), as the rows' walk visits them
std::vector<int> WalkOthers(const std::vector<int>& packed)
{
	std::vector<int> walk;
	for (auto it = packed.rbegin(); it != packed.rend(); ++it)
	{
		if (*it > 0)
		{
			walk.push_back(*it);
		}
	}
	return walk;
}

} // namespace

// A prop's destroy keeps the other things' walk exactly when the gap takes a prop, or the prop was the last entry
TEST(PropRows, aPropsDestroyKeepsTheOthersWalkOnlyWhenTheGapTakesAPropOrNothing)
{
	struct Case
	{
		std::vector<int> packed;
		size_t place;
	};
	const std::vector<Case> cases = {
	    // [1, -2, 3, 4], prop -2 at 1 goes: 4 fills it, [1, 4, 3]; the others walked 4 3 1 before, 3 4 1 after: moved
	    {.packed = {1, -2, 3, 4}, .place = 1},
	    // [1, -2, 3, -4]: the prop -4 fills it, [1, -4, 3]; the others 3 1 before and after: kept
	    {.packed = {1, -2, 3, -4}, .place = 1},
	    // [1, 3, -2], the last entry goes: [1, 3]; 3 1 before and after: kept
	    {.packed = {1, 3, -2}, .place = 2},
	    // [-2] alone: [], no other thing: kept
	    {.packed = {-2}, .place = 0},
	    // [-2, 5, 6], the first goes: 6 fills it, [6, 5]; 6 5 before, 5 6 after: moved
	    {.packed = {-2, 5, 6}, .place = 0},
	};
	// expected, by the workings above: moved, kept, kept, kept, moved
	const std::vector<bool> kept = {false, true, true, true, false};
	for (size_t i = 0; i < cases.size(); ++i)
	{
		const auto& [packed, place] = cases[i];
		const bool walkKept = WalkOthers(packed) == WalkOthers(DestroyAt(packed, place));
		EXPECT_EQ(walkKept, kept[i]) << "case " << i;
		EXPECT_EQ(DestroyKeepsOtherPlaces(place, packed.size(), packed.back() < 0), kept[i]) << "case " << i;
	}
}
