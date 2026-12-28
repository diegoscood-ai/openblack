/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <chrono>
#include <optional>

/// The frame cap of normal play (a chosen difference, 2026-12-17): drawing is held to 60 frames a second outside the
/// debug mode, and never in a run of the checks (docs/wiki/engine/loop.md#the-frame-cap-in-openblack)
namespace openblack::frame_pace
{

using Clock = std::chrono::steady_clock;

/// The time a frame takes at 60 frames a second
inline constexpr Clock::duration k_Period = std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds {16'666'667});

/// Whether the frames are held to the cap: in normal play, or in the debug mode with its switch on (off by default);
/// never in a run of the checks or with a fixed frame time
[[nodiscard]] constexpr bool CapsFrames(bool debugMode, bool checkRun, bool fixedFrameTime, bool debugSwitch) noexcept
{
	return !checkRun && !fixedFrameTime && (!debugMode || debugSwitch);
}

/// When the next frame may start, as a frame ends `now`: a period after the time this frame was due to start (so a
/// steady 60 does not drift below it), a period from now for the first frame, and now when the frame ran more than a
/// period late (it starts again from there, with no burst of frames to catch up)
[[nodiscard]] Clock::time_point NextDue(std::optional<Clock::time_point> due, Clock::time_point now,
                                        Clock::duration period = k_Period) noexcept;

/// (debug readout) Whether the cap held the last frame, and the time it waited, averaged
struct Readout
{
	bool capping {false};
	float waitedMs {0.0f};
};

/// The readout's average after a frame that waited `waitedMs`: a running mean weighting the last frame by a tenth
[[nodiscard]] float AverageWait(float average, float waitedMs) noexcept;

} // namespace openblack::frame_pace
