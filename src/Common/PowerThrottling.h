/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <string_view>

/// (openblack engine) The game's threads keep their full speed while its window is in the background. Windows may
/// otherwise run a process whose window is not in front at a lower speed (power throttling) and ignore its timer
/// resolution while the window is hidden. The game's logic and drawing do not change; only how the system schedules
/// the process does
namespace openblack::power_throttling
{

/// Asks the system, once at start-up before any thread is made (the threads made later follow the process), to never
/// slow the process down. True when the system took it; false where there is no such setting (other systems, older
/// Windows) or the call failed
[[nodiscard]] bool KeepFullSpeed() noexcept;

/// The debug readout's and the log's words for the answer
[[nodiscard]] constexpr std::string_view Describe(bool off) noexcept
{
	return off ? "off" : "not available";
}

} // namespace openblack::power_throttling
