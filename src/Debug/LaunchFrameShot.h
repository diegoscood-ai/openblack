/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <filesystem>
#include <optional>

namespace openblack::launch_frame_shot
{

/// (debug) OPENBLACK_SCREENSHOT_AT_LAUNCH_FRAME=<frame>:<path>: one shot at that frame counted from the launch, through
/// every new game the launch starts (a menu's, the skirmish box's) and the start-up screens' frames between them (the
/// skirmish box's own), where --screenshot-frame counts again from each new game. Called once a drawn frame, by the
/// game's frame and by each start-up screen's: it counts the frame whether or not the switch is set, and nothing else
/// changes
[[nodiscard]] std::optional<std::filesystem::path> Due();

} // namespace openblack::launch_frame_shot
