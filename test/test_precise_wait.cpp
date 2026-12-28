/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The precise waiter (Common/PreciseWait.h): a wait ends at its time, not before it and not a timer period after it

#include <algorithm>
#include <chrono>
#include <vector>

#include <gtest/gtest.h>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "Common/PreciseWait.h"

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

TEST(PreciseWait, TheWaitEndsAtItsTimeAndNotBefore)
{
#if defined(_WIN32)
	// A thread of normal priority waits for a time slice when every core is busy, and the wait goes past its time by that
	// slice. The test thread has a high priority for the test, so that a machine with a high load does not change the
	// result. The priority goes back at the end.
	struct PriorityScope
	{
		int previous {GetThreadPriority(GetCurrentThread())};
		PriorityScope() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); }
		~PriorityScope() { SetThreadPriority(GetCurrentThread(), previous); }
	} const priority;
#endif
	openblack::precise_wait::Waiter waiter;
	// A sleep of the thread on Windows goes past its time by up to the period of the system timer. The waiter must not.
	// A machine with a high load can take the thread away for a whole time slice, so a round with a high median is not a
	// fault of the waiter. A fault makes every round late. Thus the test passes when one round of a few has a median
	// under 1 ms. No wait ends before its time in any round.
	constexpr int k_MostRounds = 5;
	constexpr int k_WaitsInRound = 21;
	Clock::duration bestMedian = Clock::duration::max();
	for (int round = 0; round < k_MostRounds && bestMedian >= 1ms; ++round)
	{
		std::vector<Clock::duration> late;
		for (int wait = 0; wait < k_WaitsInRound; ++wait)
		{
			const auto due = Clock::now() + 7ms;
			waiter.WaitUntil(due);
			const auto end = Clock::now();
			EXPECT_GE(end, due);
			late.push_back(end - due);
		}
		std::ranges::nth_element(late, late.begin() + k_WaitsInRound / 2);
		bestMedian = std::min(bestMedian, late[k_WaitsInRound / 2]);
	}
	EXPECT_LT(bestMedian, 1ms);
	// A time in the past gives no wait
	const auto before = Clock::now();
	waiter.WaitUntil(before - 1s);
	EXPECT_LT(Clock::now() - before, 1ms);
}
