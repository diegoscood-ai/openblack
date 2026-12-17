/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A network game's host and its players' links in memory, for the tests: no connection is opened

#pragma once

#include <cstdint>

#include <map>
#include <span>
#include <utility>
#include <vector>

#include "Online/HostLinkInterface.h"
#include "Server/LockstepHost.h"

namespace openblack::test
{

/// The host, its clock and every player's messages on the way
struct InMemoryHost
{
	server::LockstepHost host;
	uint64_t now {0};
	std::map<server::ClientId, std::vector<server::HostMessage>> inboxes;

	explicit InMemoryHost(server::HostSettings settings)
	    : host(settings, 0)
	{
	}

	/// The host's messages so far reach the players' inboxes
	void Deliver()
	{
		for (auto& outgoing : host.TakeOutgoing())
		{
			inboxes[outgoing.to].push_back(std::move(outgoing.message));
		}
	}
	/// The host's clock moves on, and the turns due are sent
	void AdvanceTo(uint64_t milliseconds)
	{
		now = milliseconds;
		host.Advance(now);
		Deliver();
	}
};

/// One player's link to the in-memory host
class InMemoryHostLink final: public online::HostLinkInterface
{
public:
	InMemoryHostLink(InMemoryHost& network, server::ClientId client)
	    : _network(network)
	    , _client(client)
	{
	}

	void SendBlock(std::span<const game_packets::Packet> packets) override { _network.host.Receive(_client, packets); }
	void AskForTurns() override { _network.host.RestartLoop(_network.now); }
	void Leave() override
	{
		_network.host.Leave(_client);
		++leaves;
	}
	[[nodiscard]] std::vector<server::HostMessage> TakeMessages() override
	{
		_network.Deliver();
		return std::exchange(_network.inboxes[_client], {});
	}

	/// How many times the player left
	int leaves {0};

private:
	InMemoryHost& _network;
	server::ClientId _client;
};

} // namespace openblack::test
