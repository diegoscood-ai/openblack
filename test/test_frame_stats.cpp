/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <array>
#include <numeric>
#include <optional>
#include <vector>

#include <Common/FrameStats.h>
#include <gtest/gtest.h>

using namespace openblack::frame_stats;

TEST(FrameStats, EmptyRunIsEmpty)
{
	const auto summary = Summarise({});
	EXPECT_EQ(summary.count, 0u);
	EXPECT_FLOAT_EQ(summary.average, 0.0f);
	EXPECT_FLOAT_EQ(summary.p95, 0.0f);
	EXPECT_FLOAT_EQ(summary.max, 0.0f);
}

TEST(FrameStats, OneFrame)
{
	constexpr std::array k_Times {7.5f};
	const auto summary = Summarise(k_Times);
	EXPECT_EQ(summary.count, 1u);
	EXPECT_FLOAT_EQ(summary.average, 7.5f);
	EXPECT_FLOAT_EQ(summary.p95, 7.5f);
	EXPECT_FLOAT_EQ(summary.max, 7.5f);
}

TEST(FrameStats, HundredFramesTakeTheNinetyFifth)
{
	// 1 ms to 100 ms, shuffled out of order
	std::vector<float> times(100);
	std::iota(times.rbegin(), times.rend(), 1.0f);
	const auto summary = Summarise(times);
	EXPECT_EQ(summary.count, 100u);
	EXPECT_FLOAT_EQ(summary.average, 50.5f);
	EXPECT_FLOAT_EQ(summary.p95, 95.0f);
	EXPECT_FLOAT_EQ(summary.max, 100.0f);
}

TEST(FrameStats, OneSlowFrameInTwentyIsOutsideTheNinetyFifth)
{
	std::vector<float> times(20, 10.0f);
	times.at(3) = 50.0f;
	const auto summary = Summarise(times);
	EXPECT_FLOAT_EQ(summary.p95, 10.0f);
	EXPECT_FLOAT_EQ(summary.max, 50.0f);
	EXPECT_FLOAT_EQ(summary.average, 12.0f);
	// the slow frame is the run's fourth (index 3); the next longest is one of the 10 ms ones
	EXPECT_EQ(summary.maxIndex, 3u);
	EXPECT_FLOAT_EQ(summary.second, 10.0f);
}

// The slowest frame by its place in the run, the first of a tie; the second-longest; none for one frame
TEST(FrameStats, TheSlowestFrameIsToldByItsPlaceAndTheSecondByItsTime)
{
	// 5, 30, 12, 30, 8: the longest 30 first at index 1; sorted 5 8 12 30 30, so the second is the other 30
	constexpr std::array k_Times {5.0f, 30.0f, 12.0f, 30.0f, 8.0f};
	const auto tie = Summarise(k_Times);
	EXPECT_EQ(tie.maxIndex, 1u);
	EXPECT_FLOAT_EQ(tie.second, 30.0f);
	// 460 at index 0 (a land's first frame), then 20 and 9: the second is 20
	constexpr std::array k_First {460.0f, 9.0f, 20.0f};
	const auto first = Summarise(k_First);
	EXPECT_EQ(first.maxIndex, 0u);
	EXPECT_FLOAT_EQ(first.second, 20.0f);
	// one frame: no second
	constexpr std::array k_One {7.5f};
	EXPECT_FLOAT_EQ(Summarise(k_One).second, 0.0f);
}

TEST(FrameStats, WindowStartsAgainAfterTaking)
{
	Window window;
	window.Add(4.0f);
	window.Add(6.0f);
	EXPECT_EQ(window.Count(), 2u);
	const auto first = window.Take();
	EXPECT_FLOAT_EQ(first.average, 5.0f);
	EXPECT_EQ(window.Count(), 0u);
	window.Add(9.0f);
	const auto second = window.Take();
	EXPECT_EQ(second.count, 1u);
	EXPECT_FLOAT_EQ(second.max, 9.0f);
}

TEST(FrameStats, HundredFramesTakeTheNinetyNinthAndCountTheSlowOnes)
{
	// 1 ms to 100 ms: the frames of 10 ms and more are slow
	std::vector<float> times(100);
	std::iota(times.begin(), times.end(), 1.0f);
	const auto summary = Summarise(times);
	EXPECT_FLOAT_EQ(summary.p99, 99.0f);
	EXPECT_EQ(summary.slow, 91u);
}

TEST(FrameStats, PeekKeepsTheFrames)
{
	Window window;
	window.Add(12.0f);
	window.Add(2.0f);
	const auto peeked = window.Peek();
	EXPECT_EQ(peeked.count, 2u);
	EXPECT_EQ(peeked.slow, 1u);
	EXPECT_EQ(window.Count(), 2u);
}

TEST(FrameStats, AFrameThatOnlyWaitsIsNoSpike)
{
	// A frame of 20 ms with 6 ms of work (the rest the frame cap's wait) is not slow
	EXPECT_FALSE(IsSpike(6.0f));
	EXPECT_FALSE(IsSpike(k_SlowMilliseconds - 0.01f));
	EXPECT_TRUE(IsSpike(k_SlowMilliseconds));
	EXPECT_TRUE(IsSpike(25.0f));
	static_assert(IsSpike(k_SlowMilliseconds) && !IsSpike(0.0f));
}

TEST(FrameStats, TheSpikeLineShowsItsOwnWait)
{
	SpikeHold hold;
	// Frame 5 is slow. Its line waits for the next frame.
	EXPECT_FALSE(hold.Exchange(SpikeText {.head = "frame 5 wait ", .tail = "; done"}).has_value());
	// The next frame is not slow: the held line comes out, with the wait that this frame read
	const auto line = hold.Exchange(std::nullopt);
	ASSERT_TRUE(line.has_value());
	EXPECT_EQ(line->Complete(12.5), "frame 5 wait 12.50; done");
	// Nothing is held any more
	EXPECT_FALSE(hold.Exchange(std::nullopt).has_value());
}

TEST(FrameStats, TwoSlowFramesInARowEachKeepTheirOwnLine)
{
	SpikeHold hold;
	EXPECT_FALSE(hold.Exchange(SpikeText {.head = "a ", .tail = "."}).has_value());
	const auto first = hold.Exchange(SpikeText {.head = "b ", .tail = "."});
	ASSERT_TRUE(first.has_value());
	EXPECT_EQ(first->Complete(1.0), "a 1.00.");
	const auto second = hold.Exchange(std::nullopt);
	ASSERT_TRUE(second.has_value());
	EXPECT_EQ(second->Complete(2.0), "b 2.00.");
}

TEST(FrameStats, AnUnknownWaitShowsAsUnknown)
{
	EXPECT_EQ((SpikeText {.head = "wait ", .tail = "."}).Complete(std::nullopt), "wait unknown.");
}
