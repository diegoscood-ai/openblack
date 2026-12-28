/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// The rules of the box in which the player chooses the connection of a network game, the first of the multiplayer
/// screens after Join Online Game. These rules keep no state, so that the game and the tests use them both.
/// Wiki: docs/wiki/online/README.md#the-multiplayer-screens.
namespace openblack::gui::connection_box
{

/// The lines of the list: the local network, numbered from 1 as "1." and the network's text with no space, when the
/// computer has a network address other than its own loopback one. The modem and dial-up connections the original also
/// lists come from the system's dial-up entries, which openblack does not read, so none is listed
[[nodiscard]] std::vector<std::u16string> Lines(bool hasNetworkAddress, std::u16string_view lanText);

/// The line picked as the box opens: the local network's, the first, when the list has it; none when the list is empty
[[nodiscard]] constexpr std::optional<size_t> FirstPick(size_t lines) noexcept
{
	return lines > 0 ? std::optional<size_t>(0) : std::nullopt;
}

/// Continue shows only while a line of the list is picked
[[nodiscard]] constexpr bool ContinueShows(std::optional<size_t> pick, size_t lines) noexcept
{
	return pick.has_value() && *pick < lines;
}

} // namespace openblack::gui::connection_box
