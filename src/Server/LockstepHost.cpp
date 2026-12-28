/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LockstepHost.h"

#include <algorithm>
#include <utility>

namespace openblack::server
{

LockstepHost::LockstepHost(HostSettings settings, uint64_t nowMilliseconds)
    : _settings(settings)
{
	// The host's clock runs from its start, and the first step is due one turn's time later
	StartClock(nowMilliseconds);
}

bool LockstepHost::Join(ClientId client, PlayerNames player, uint64_t nowMilliseconds)
{
	// The host stops taking players once the game starts
	if (!_listening || Find(client) != nullptr ||
	    std::ranges::any_of(_clients, [player](const Client& other) { return other.player == player; }))
	{
		return false;
	}
	_clients.push_back({.id = client, .player = player});
	// A player that joins hears the lobby's choices first, as every player in heard them
	if (_start.has_value())
	{
		_outgoing.push_back({.to = client, .message = StartChoices {.start = *_start}});
	}
	SendToAll(PlayerListChange {.client = client, .player = player, .left = false});
	CheckReadyToGo(nowMilliseconds);
	return true;
}

void LockstepHost::SetStartData(online::StartData start)
{
	_start = std::move(start);
	SendToAll(StartChoices {.start = *_start});
}

void LockstepHost::Leave(ClientId client)
{
	const auto* leaver = Find(client);
	if (leaver == nullptr)
	{
		return;
	}
	const auto player = leaver->player;
	std::erase_if(_clients, [client](const Client& other) { return other.id == client; });
	SendToAllBut(client, PlayerListChange {.client = client, .player = player, .left = true});
	// The blocks that wait for the next superpacket go, every player's
	_queue.clear();
}

void LockstepHost::Receive(ClientId client, std::span<const game_packets::Packet> packets)
{
	const auto* sender = Find(client);
	if (sender == nullptr)
	{
		return;
	}
	for (auto packet : packets)
	{
		// Each packet is applied as its sender's, whatever player it names
		packet.player = sender->player;
		_queue.push_back(packet);
	}
}

void LockstepHost::RestartLoop(uint64_t nowMilliseconds)
{
	if (_clockRunningSince.has_value())
	{
		return;
	}
	StartClock(nowMilliseconds);
	SendToAll(GameLoopRestarted {});
}

void LockstepHost::StopLoop(uint64_t nowMilliseconds)
{
	if (!_clockRunningSince.has_value())
	{
		return;
	}
	SendToAll(GameLoopStopped {});
	StopClock(nowMilliseconds);
}

void LockstepHost::Advance(uint64_t nowMilliseconds)
{
	// Each step is due a turn's time after the one before; a host that is late does every step it owes at once
	while (_clockRunningSince.has_value() && Elapsed(nowMilliseconds) >= _lastStep + _settings.turnMilliseconds)
	{
		_lastStep += _settings.turnMilliseconds;
		Step(nowMilliseconds);
	}
}

std::vector<Outgoing> LockstepHost::TakeOutgoing()
{
	auto outgoing = std::move(_outgoing);
	_outgoing.clear();
	return outgoing;
}

uint64_t LockstepHost::Elapsed(uint64_t nowMilliseconds) const noexcept
{
	const auto running =
	    _clockRunningSince.has_value() && nowMilliseconds > *_clockRunningSince ? nowMilliseconds - *_clockRunningSince : 0;
	return _clockCounted + running;
}

void LockstepHost::StartClock(uint64_t nowMilliseconds)
{
	if (!_clockRunningSince.has_value())
	{
		_clockRunningSince = nowMilliseconds;
	}
}

void LockstepHost::StopClock(uint64_t nowMilliseconds)
{
	_clockCounted = Elapsed(nowMilliseconds);
	_clockRunningSince.reset();
}

void LockstepHost::Step(uint64_t nowMilliseconds)
{
	if (!_started)
	{
		CheckReadyToGo(nowMilliseconds);
		return;
	}
	SuperPacket superPacket {.turn = _turn, .packets = std::move(_queue)};
	_queue.clear();
	SendToAll(superPacket);
	++_turn;
}

void LockstepHost::CheckReadyToGo(uint64_t nowMilliseconds)
{
	const bool everyoneIn = _clients.size() == _settings.expectedPlayers;
	if (!everyoneIn && Elapsed(nowMilliseconds) <= _settings.waitForPlayersMilliseconds)
	{
		return;
	}
	_listening = false;
	// The turns wait for the players' games to load, until one asks for them again
	StopClock(nowMilliseconds);
	SendToAll(GameLoopStarted {.turnMilliseconds = _settings.turnMilliseconds});
	for (auto missing = _clients.size(); missing < _settings.expectedPlayers; ++missing)
	{
		SendToAll(PlayerListChange {.client = std::nullopt, .player = std::nullopt, .left = true});
	}
	_started = true;
}

void LockstepHost::SendToAll(const HostMessage& message)
{
	for (const auto& client : _clients)
	{
		_outgoing.push_back({.to = client.id, .message = message});
	}
}

void LockstepHost::SendToAllBut(ClientId client, const HostMessage& message)
{
	for (const auto& other : _clients)
	{
		if (other.id != client)
		{
			_outgoing.push_back({.to = other.id, .message = message});
		}
	}
}

const LockstepHost::Client* LockstepHost::Find(ClientId client) const
{
	const auto found = std::ranges::find(_clients, client, &Client::id);
	return found != _clients.end() ? &*found : nullptr;
}

} // namespace openblack::server
