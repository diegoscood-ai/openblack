/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GamePacketSession.h"

#include <utility>

namespace openblack::game_packets
{

void LocalSession::Write(std::span<const Packet> packets)
{
	_list.insert(_list.end(), packets.begin(), packets.end());
}

std::vector<Packet> LocalSession::TakeTurn()
{
	auto packets = std::move(_list);
	_list.clear();
	return packets;
}

std::span<const Packet> LocalSession::Waiting() const
{
	return _list;
}

void LocalSession::Clear()
{
	_list.clear();
}

} // namespace openblack::game_packets
