/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "HostedSession.h"

#include <iterator>
#include <utility>

namespace openblack::online
{

HostedSession::HostedSession(SendBlock send)
    : _send(std::move(send))
{
}

void HostedSession::Write(std::span<const game_packets::Packet> packets)
{
	if (!packets.empty() && _send)
	{
		_send(packets);
	}
}

std::vector<game_packets::Packet> HostedSession::TakeTurn()
{
	if (_turnSizes.empty())
	{
		return {};
	}
	const auto size = static_cast<std::ptrdiff_t>(_turnSizes.front());
	_turnSizes.pop_front();
	std::vector<game_packets::Packet> turn(_waiting.begin(), _waiting.begin() + size);
	_waiting.erase(_waiting.begin(), _waiting.begin() + size);
	++_nextTurn;
	return turn;
}

std::span<const game_packets::Packet> HostedSession::Waiting() const
{
	return _waiting;
}

void HostedSession::Clear()
{
	// Every computer clears its map at the same turn, but the superpackets in by then depend on each one's network:
	// dropping them would part the worlds. The turns the host sent all stay, to be applied in their order
}

void HostedSession::ReceiveSuperPacket(uint32_t turn, std::span<const game_packets::Packet> packets)
{
	// A superpacket for a turn already in or taken is a repeat, and one past the next expected leaves a gap: neither is
	// applied, so every computer applies the same turns in the same order
	if (turn != _nextTurn + static_cast<uint32_t>(_turnSizes.size()))
	{
		return;
	}
	_waiting.insert(_waiting.end(), packets.begin(), packets.end());
	_turnSizes.push_back(packets.size());
}

void HostedSession::ReceiveStartData(StartData start)
{
	_start = std::move(start);
}

} // namespace openblack::online
