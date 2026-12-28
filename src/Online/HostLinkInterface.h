/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <span>
#include <vector>

#include "Input/GamePackets.h"
#include "Server/LockstepHost.h"

// A player's computer's link to the host of a network game: what this computer sends the host, and the host's messages
// that reached it. The link is the transport; the game knows only this interface, so the network game runs the same
// over any transport, and the tests run it in memory. Wiki: docs/wiki/online/README.md#openblack.
namespace openblack::online
{

class HostLinkInterface
{
public:
	virtual ~HostLinkInterface() = default;

	/// One block of this computer's packets, one flush of its game
	virtual void SendBlock(std::span<const game_packets::Packet> packets) = 0;
	/// This computer's game loaded its land and asks the host for the turns
	virtual void AskForTurns() = 0;
	/// This computer leaves the game
	virtual void Leave() = 0;
	/// The host's messages that reached this computer since the last call, in the order they came
	[[nodiscard]] virtual std::vector<server::HostMessage> TakeMessages() = 0;
};

} // namespace openblack::online
