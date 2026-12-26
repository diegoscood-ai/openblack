/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The frame counter's corner readout: it shows while its setting is on, and never in a run of the checks.

#include <gtest/gtest.h>

#include "Debug/FrameCounter.h"

using openblack::debug::frame_counter::IsCheckRun;
using openblack::debug::frame_counter::IsVisible;

TEST(FrameCounter, APersonPlayingIsNotACheckRun)
{
	EXPECT_FALSE(IsCheckRun(false, false, 0));
}

TEST(FrameCounter, EachCheckSignMakesACheckRun)
{
	EXPECT_TRUE(IsCheckRun(true, false, 0));
	EXPECT_TRUE(IsCheckRun(false, true, 0));
	EXPECT_TRUE(IsCheckRun(false, false, 900));
	EXPECT_TRUE(IsCheckRun(true, true, 900));
}

TEST(FrameCounter, ShowsOnlyWithTheSettingOutsideTheChecks)
{
	EXPECT_TRUE(IsVisible(true, false, true));
	EXPECT_FALSE(IsVisible(false, false, true));
	EXPECT_FALSE(IsVisible(true, true, true));
	EXPECT_FALSE(IsVisible(false, true, true));
}

// The two modes: in the normal mode the game plays as the original, with no frame counter and none of openblack's own
// debug bar, menus, windows or readouts; debug mode (--debug), which every check runs in, opens them
TEST(FrameCounter, OnlyDebugModeShowsTheCounterAndTheDebugGui)
{
	EXPECT_FALSE(IsVisible(true, false, false));
	EXPECT_TRUE(IsVisible(true, false, true));
	EXPECT_FALSE(openblack::debug::frame_counter::ShowsDebugGui(false));
	EXPECT_TRUE(openblack::debug::frame_counter::ShowsDebugGui(true));
}

// The display mod's choice (the mod of the display role) decides in either mode, never in a check run; its first value keeps
// the game's own
TEST(FrameCounter, AModsChoiceShowsOrHidesTheCounterOutsideTheChecks)
{
	using openblack::debug::frame_counter::DisplayChoice;
	EXPECT_TRUE(IsVisible(false, false, false, true));
	EXPECT_FALSE(IsVisible(true, false, true, false));
	EXPECT_FALSE(IsVisible(true, true, true, true));
	EXPECT_TRUE(IsVisible(true, false, true, std::nullopt));
	EXPECT_EQ(DisplayChoice(0), std::nullopt);
	EXPECT_EQ(DisplayChoice(1), true);
	EXPECT_EQ(DisplayChoice(2), false);
}

static_assert(IsVisible(true, IsCheckRun(false, false, 0), true));
static_assert(!IsVisible(true, IsCheckRun(true, false, 0), true));
