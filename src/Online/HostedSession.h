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

#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "Input/GamePacketSession.h"
#include "Online/StartData.h"

// A network game's packet session on a player's computer: the loop's flush goes to the host as one block, and each
// turn applies the next superpacket the host sent, which holds every player's blocks for that turn. A turn runs only
// once its superpacket is in. The session knows no connection: it is given a function that sends a block, and is
// given each superpacket that arrives. Wiki: docs/wiki/online/README.md#the-turn-loop-and-lockstep.
namespace openblack::online
{

class HostedSession final: public game_packets::SessionInterface
{
public:
	/// Sends one block of this computer's packets to the host
	using SendBlock = std::function<void(std::span<const game_packets::Packet> packets)>;

	explicit HostedSession(SendBlock send);

	/// A flush with no packets sends nothing
	void Write(std::span<const game_packets::Packet> packets) override;
	/// The next superpacket's packets; none when no superpacket is in (the turn must wait, see HasTurn)
	[[nodiscard]] std::vector<game_packets::Packet> TakeTurn() override;
	/// The packets of the superpackets that are in and not yet taken, in order
	[[nodiscard]] std::span<const game_packets::Packet> Waiting() const override;
	/// The map's clear keeps every superpacket that is in: each computer has a different number in by then
	void Clear() override;
	/// A network game's session: other computers play
	[[nodiscard]] bool IsSinglePlayer() const override { return false; }

	/// A superpacket from the host, for the turns after the ones already in
	void ReceiveSuperPacket(uint32_t turn, std::span<const game_packets::Packet> packets);
	/// Whether the next turn's superpacket is in
	[[nodiscard]] bool HasTurn() const noexcept { return !_turnSizes.empty(); }
	/// The host's turn of the next superpacket to take
	[[nodiscard]] uint32_t NextTurn() const noexcept { return _nextTurn; }
	/// The lobby's choices the host sent, the last ones in
	void ReceiveStartData(StartData start);
	/// None until the host sent them
	[[nodiscard]] const std::optional<StartData>& Start() const noexcept { return _start; }

private:
	SendBlock _send;
	/// Every packet of the superpackets in, one after another, and how many each superpacket holds
	std::vector<game_packets::Packet> _waiting;
	std::deque<size_t> _turnSizes;
	uint32_t _nextTurn {0};
	std::optional<StartData> _start;
};

} // namespace openblack::online
