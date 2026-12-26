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

#include <string>
#include <string_view>
#include <vector>

// The games of the local network that the multiplayer screens list: each computer of the network keeps a lobby of its
// own, which the others find. The lobby is reached only through this interface; the transport behind it is not here,
// and no implementation opens a connection, so without one the list is empty. Wiki:
// docs/wiki/online/README.md#the-multiplayer-screens.
namespace openblack::online
{

/// A game of the local network
struct LanGame
{
	/// The name of its lobby, its computer's
	std::u16string name;
	/// The players in its room
	uint32_t players {0};
	/// Its game has started
	bool started {false};
	/// Its game is of another version of the game
	bool otherVersion {false};
	/// Joining it needs a password
	bool hasPassword {false};
	/// The lobby is this computer's own: its player hosts the game
	bool ownComputer {false};
	bool operator==(const LanGame&) const = default;
};

class LanLobbyInterface
{
public:
	virtual ~LanLobbyInterface() = default;
	/// The games found on the local network, in the order the lobby lists them
	[[nodiscard]] virtual std::vector<LanGame> Games() = 0;
	/// The names of the players in a game's room
	[[nodiscard]] virtual std::vector<std::u16string> PlayersOf(std::u16string_view game) = 0;
};

} // namespace openblack::online
