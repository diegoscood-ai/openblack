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

// The session the game's packets go through between the loop's flush and the turn that applies them. The game has one
// session at a time: a single player game the local one, which keeps the flushed packets in a list and gives the whole
// list to the next turn, as the original's synchronous single player session does; a network game will put its own in
// its place, which sends the flushed packets to the other computers and gives each turn the block of every player's
// packets for that turn. Wiki: docs/wiki/online/README.md#the-turn-loop-and-lockstep.
namespace openblack::game_packets
{

class SessionInterface
{
public:
	virtual ~SessionInterface() = default;

	/// The loop's flush: the buffer's packets, in the order they were sent
	virtual void Write(std::span<const Packet> packets) = 0;
	/// The start of a turn: the packets the turn applies, in order. The session keeps none of them
	[[nodiscard]] virtual std::vector<Packet> TakeTurn() = 0;
	/// The packets written and not yet taken by a turn, in order
	[[nodiscard]] virtual std::span<const Packet> Waiting() const = 0;
	/// The map's clear: the packets written and not yet taken are dropped
	virtual void Clear() = 0;
	/// Whether the session is a single player game's, with no other computer
	[[nodiscard]] virtual bool IsSinglePlayer() const = 0;
};

/// A single player game's session: every packet flushed reaches the next turn, in the order it was sent
class LocalSession final: public SessionInterface
{
public:
	void Write(std::span<const Packet> packets) override;
	[[nodiscard]] std::vector<Packet> TakeTurn() override;
	[[nodiscard]] std::span<const Packet> Waiting() const override;
	void Clear() override;
	[[nodiscard]] bool IsSinglePlayer() const override { return true; }

private:
	std::vector<Packet> _list;
};

} // namespace openblack::game_packets
