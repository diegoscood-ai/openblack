/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Input/DoubleClickBox.h"

using namespace openblack::input::double_click;

TEST(DoubleClickBox, TheSystemsDefaultBoxIsARadiusOfTwoPixels)
{
	// Windows' default box, 4 by 4: a second press up to 2 pixels off on each axis is a double click
	EXPECT_EQ(RadiusForBox(k_DefaultBoxSize, k_DefaultBoxSize), 2);
}

TEST(DoubleClickBox, ABoxOfOtherSidesTakesHalfItsWiderSide)
{
	EXPECT_EQ(RadiusForBox(8, 8), 4);
	EXPECT_EQ(RadiusForBox(10, 6), 5);
	EXPECT_EQ(RadiusForBox(5, 5), 2);
	// a system with no box makes every second press too far
	EXPECT_EQ(RadiusForBox(0, 0), 0);
	EXPECT_EQ(RadiusForBox(-1, 4), 0);
}

TEST(DoubleClickBox, AQuickRowsPressesArePairedTwoByTwo)
{
	// a row of quick presses as SDL counts it: the second of each pair is the system's double click
	EXPECT_FALSE(IsDoubleClick(1));
	EXPECT_TRUE(IsDoubleClick(2));
	EXPECT_FALSE(IsDoubleClick(3));
	EXPECT_TRUE(IsDoubleClick(4));
	EXPECT_FALSE(IsDoubleClick(5));
	EXPECT_TRUE(IsDoubleClick(6));
}

TEST(DoubleClickBox, AnEventWithNoClickCountIsNoDoubleClick)
{
	EXPECT_FALSE(IsDoubleClick(0));
}

// Windows' 4 by 4 box, as real clicks on a window of the system's own show it: a second press from 2 pixels left or up
// to 1 pixel right or down of the first is a double click, 2 pixels right or down and 3 pixels left or up are not
TEST(DoubleClickBox, TheBoxReachesTwoPixelsBeforeThePressAndOneAfter)
{
	EXPECT_TRUE(InsideBox(0, 0, 4, 4));
	EXPECT_TRUE(InsideBox(1, 0, 4, 4));
	EXPECT_TRUE(InsideBox(-2, 0, 4, 4));
	EXPECT_TRUE(InsideBox(0, -2, 4, 4));
	EXPECT_FALSE(InsideBox(2, 0, 4, 4));
	EXPECT_FALSE(InsideBox(0, 2, 4, 4));
	EXPECT_FALSE(InsideBox(-3, 0, 4, 4));
	EXPECT_FALSE(InsideBox(0, -3, 4, 4));
	EXPECT_FALSE(InsideBox(2, 2, 4, 4));
}

// SDL's row of presses goes on only inside the system's box round the press before: a second press 2 pixels right,
// which SDL's radius of 2 counts on, starts a new row, so it is no double click
TEST(DoubleClickBox, APressSdlCountsOnOutsideTheBoxStartsANewRow)
{
	constexpr std::uint8_t k_Left = 1;
	const auto first = NextRow({}, k_Left, 100, 100, 1, 4, 4);
	EXPECT_EQ(first.count, 1);
	EXPECT_EQ(NextRow(first, k_Left, 99, 100, 2, 4, 4).count, 2);
	EXPECT_EQ(NextRow(first, k_Left, 102, 100, 2, 4, 4).count, 1);
	EXPECT_FALSE(IsDoubleClick(NextRow(first, k_Left, 102, 100, 2, 4, 4).count));
	// SDL's own new row, past its time or its radius, and another button start a new row too
	EXPECT_EQ(NextRow(first, k_Left, 100, 100, 1, 4, 4).count, 1);
	EXPECT_EQ(NextRow(first, 3, 100, 100, 2, 4, 4).count, 1);
	// a quick row of four presses in the box pairs two by two
	auto row = first;
	for (std::uint8_t clicks = 2; clicks <= 4; ++clicks)
	{
		row = NextRow(row, k_Left, 100, 100, clicks, 4, 4);
	}
	EXPECT_EQ(row.count, 4);
	EXPECT_TRUE(IsDoubleClick(row.count));
}
