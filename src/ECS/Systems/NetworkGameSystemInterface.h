/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <memory>
#include <optional>

#include "Online/HostLinkInterface.h"
#include "Online/StartData.h"

namespace openblack::ecs::systems
{

/// The network game of this computer (raffclar's NetworkGameSystemInterface, refitted to the original's host): a join
/// gives it the link to the host; from then on it keeps the player's session, which holds the lobby's choices the host
/// sent. When the host starts the game the game takes the start (TakeStart), from which the game's packets go through the
/// host, loads the land and gives the conditions, then calls BeginPlay: the host is asked for the turns.
/// Wiki: docs/wiki/online/README.md#openblack.
class NetworkGameSystemInterface
{
public:
	virtual ~NetworkGameSystemInterface() = default;

	/// This computer joins a network game through its link to the host
	virtual void Join(std::unique_ptr<online::HostLinkInterface> link) = 0;
	/// Once a frame: the host's messages that came are taken in
	virtual void Update() = 0;
	/// The host started the game: the lobby's choices, once, for the game to load the land, and from then on the
	/// session carries the game's packets, so the game is a network game as its land loads. None before, and none when
	/// the host started without sending them
	[[nodiscard]] virtual std::optional<online::StartData> TakeStart() = 0;
	/// After the game loaded the start's land: the host is asked for the turns
	virtual void BeginPlay() = 0;
	/// The player leaves: the link goes, and the game's packets go through the single player session again
	virtual void Leave() = 0;
	/// From the join until the player leaves
	[[nodiscard]] virtual bool InGame() const = 0;
};

} // namespace openblack::ecs::systems
