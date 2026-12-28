/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LocalHost.h"

#include <utility>

namespace openblack::online
{

class LocalHost::Link final: public HostLinkInterface
{
public:
	Link(LocalHost& host, server::ClientId client)
	    : _host(host)
	    , _client(client)
	{
	}

	void SendBlock(std::span<const game_packets::Packet> packets) override { _host._host.Receive(_client, packets); }
	void AskForTurns() override { _host._host.RestartLoop(_host._now); }
	void Leave() override { _host._host.Leave(_client); }
	[[nodiscard]] std::vector<server::HostMessage> TakeMessages() override
	{
		_host.Deliver();
		return std::exchange(_host._inboxes[_client], {});
	}

private:
	LocalHost& _host;
	server::ClientId _client;
};

LocalHost::LocalHost(server::HostSettings settings, uint64_t nowMilliseconds)
    : _host(settings, nowMilliseconds)
    , _now(nowMilliseconds)
{
}

LocalHost::~LocalHost() = default;

std::unique_ptr<HostLinkInterface> LocalHost::LinkFor(server::ClientId client)
{
	return std::make_unique<Link>(*this, client);
}

void LocalHost::Advance(uint64_t nowMilliseconds)
{
	_now = nowMilliseconds;
	_host.Advance(nowMilliseconds);
	Deliver();
}

void LocalHost::Deliver()
{
	for (auto& outgoing : _host.TakeOutgoing())
	{
		_inboxes[outgoing.to].push_back(std::move(outgoing.message));
	}
}

} // namespace openblack::online
