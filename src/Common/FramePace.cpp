/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FramePace.h"

namespace openblack::frame_pace
{

Clock::time_point NextDue(std::optional<Clock::time_point> due, Clock::time_point now, Clock::duration period) noexcept
{
	if (!due.has_value())
	{
		return now + period;
	}
	const auto next = *due + period;
	if (now - next > period)
	{
		return now;
	}
	return next;
}

float AverageWait(float average, float waitedMs) noexcept
{
	return average + (waitedMs - average) * 0.1f;
}

} // namespace openblack::frame_pace
