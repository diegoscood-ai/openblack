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

#include "Online/LanLobbyInterface.h"

/// The rules of the box that lists the games of the local network. These rules keep no state, so that the game and the
/// tests use them both. Wiki: docs/wiki/online/README.md#the-multiplayer-screens.
namespace openblack::gui::channel_selector
{

/// The texts a game's line adds after its name and players
struct LineTexts
{
	std::u16string_view playing;
	std::u16string_view otherVersion;
	std::u16string_view needsPassword;
};

/// A game's line: its name, its players in brackets after a space, then with no space the text of a game that has
/// started, of a game of another version and of a game that needs a password, each when it is so
[[nodiscard]] std::u16string Line(const online::LanGame& game, const LineTexts& texts);

/// On the local network Next shows only while a game of the list is picked
[[nodiscard]] constexpr bool NextShows(std::optional<size_t> pick, size_t games) noexcept
{
	return pick.has_value() && *pick < games;
}

} // namespace openblack::gui::channel_selector
