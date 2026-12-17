/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The frame cap of normal play (Common/FramePace.h): when it holds the frames, and when the next frame may start

#include <algorithm>
#include <chrono>
#include <optional>

#include <gtest/gtest.h>

#include "Common/FramePace.h"

namespace frame_pace = openblack::frame_pace;
using namespace std::chrono_literals;

TEST(FramePace, TheCapHoldsNormalPlayAndTheDebugModeOnlyWithItsSwitch)
{
	// normal play
	EXPECT_TRUE(frame_pace::CapsFrames(false, false, false, false));
	EXPECT_TRUE(frame_pace::CapsFrames(false, false, false, true));
	// the debug mode: only with its switch
	EXPECT_FALSE(frame_pace::CapsFrames(true, false, false, false));
	EXPECT_TRUE(frame_pace::CapsFrames(true, false, false, true));
	// never in a run of the checks, nor with a fixed frame time, whatever the rest
	for (const bool debugMode : {false, true})
	{
		for (const bool debugSwitch : {false, true})
		{
			EXPECT_FALSE(frame_pace::CapsFrames(debugMode, true, false, debugSwitch));
			EXPECT_FALSE(frame_pace::CapsFrames(debugMode, false, true, debugSwitch));
			EXPECT_FALSE(frame_pace::CapsFrames(debugMode, true, true, debugSwitch));
		}
	}
}

TEST(FramePace, ThePeriodIsASixtiethOfASecond)
{
	EXPECT_NEAR(std::chrono::duration<double>(frame_pace::k_Period).count(), 1.0 / 60.0, 1e-9);
}

TEST(FramePace, FramesAreDueAPeriodApartFromWhenTheLastWasDue)
{
	const frame_pace::Clock::time_point start {};
	const auto period = 16ms;
	// the first frame: a period from its end
	const auto first = frame_pace::NextDue(std::nullopt, start + 5ms, period);
	EXPECT_EQ(first, start + 21ms);
	// a frame that ends early or a little late is due a period after the last was due, not after it ended: a steady
	// rate does not drift
	EXPECT_EQ(frame_pace::NextDue(first, first + 4ms, period), first + 16ms);
	EXPECT_EQ(frame_pace::NextDue(first, first + 20ms, period), first + 16ms);
	// one that ends up to a period past its next time keeps it (the next frame does not wait)
	EXPECT_EQ(frame_pace::NextDue(first, first + 32ms, period), first + 16ms);
	// more than a period past: it starts again from now, with no frames to catch up
	EXPECT_EQ(frame_pace::NextDue(first, first + 33ms, period), first + 33ms);
	EXPECT_EQ(frame_pace::NextDue(first, first + 500ms, period), first + 500ms);
}

TEST(FramePace, ASteadyFrameOfAnyWorkKeepsSixtyFramesASecond)
{
	// frames of 3 ms of work each, waiting until their time: after a second of them the next is due a second on
	const auto period = frame_pace::k_Period;
	frame_pace::Clock::time_point now {};
	std::optional<frame_pace::Clock::time_point> due;
	for (int frame = 0; frame < 60; ++frame)
	{
		now += 3ms;
		due = frame_pace::NextDue(due, now, period);
		now = std::max(now, *due);
	}
	EXPECT_EQ(*due - frame_pace::Clock::time_point {}, 3ms + 60 * period);
}

TEST(FramePace, TheReadoutsWaitIsARunningMean)
{
	EXPECT_FLOAT_EQ(frame_pace::AverageWait(0.0f, 10.0f), 1.0f);
	EXPECT_FLOAT_EQ(frame_pace::AverageWait(10.0f, 10.0f), 10.0f);
	float average = 0.0f;
	for (int frame = 0; frame < 200; ++frame)
	{
		average = frame_pace::AverageWait(average, 12.0f);
	}
	EXPECT_NEAR(average, 12.0f, 1e-3f);
}
