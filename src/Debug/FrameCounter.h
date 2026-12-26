/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <optional>

// The frame counter in the screen's corner: when it shows. A pure rule, so that it is tested without a game.

namespace openblack::debug::frame_counter
{

/// A run of the checks rather than a person playing: the real input is ignored (OPENBLACK_IGNORE_REAL_INPUT=1, which
/// every check script sets), the game starts on the testbed or a testbed scenario, or a set number of frames is
/// simulated (-n). Such a run never draws the counter, so that its screenshots stay as they were
[[nodiscard]] constexpr bool IsCheckRun(bool ignoreRealInput, bool testbed, uint32_t framesToSimulate) noexcept
{
	return ignoreRealInput || testbed || framesToSimulate != 0;
}

/// The counter shows in debug mode while its setting is on (the View menu's switch, on by default), and never in a
/// check run. A mod's choice (the display mod's `frame_counter`, sdk.define.display), when it gives one, decides instead, in
/// either mode
[[nodiscard]] constexpr bool IsVisible(bool setting, bool checkRun, bool debugMode,
                                       std::optional<bool> modChoice = std::nullopt) noexcept
{
	if (checkRun)
	{
		return false;
	}
	return modChoice.has_value() ? *modChoice : debugMode && setting;
}

/// A display option's choice in the display mod's settings (sdk.define.display), by its index: 0 the game's own (none), 1 on, 2
/// off
[[nodiscard]] constexpr std::optional<bool> DisplayChoice(int64_t index) noexcept
{
	if (index == 1)
	{
		return true;
	}
	if (index == 2)
	{
		return false;
	}
	return std::nullopt;
}

/// openblack's own debug bar, menus, windows and on-screen readouts are drawn only in debug mode (--debug); without
/// it the game plays as the original
[[nodiscard]] constexpr bool ShowsDebugGui(bool debugMode) noexcept
{
	return debugMode;
}

} // namespace openblack::debug::frame_counter
