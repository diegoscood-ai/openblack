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

#include <map>
#include <memory>
#include <vector>

#include "Online/HostLinkInterface.h"
#include "Server/LockstepHost.h"

// The host of a network game on the computer that hosts it, beside its own game, as the original's host runs the
// message server in its own process: the host's own player reaches it through a link in this process, and the other
// players through links of a transport, which is not here. Wiki: docs/wiki/online/README.md#openblack.
namespace openblack::online
{

class LocalHost
{
public:
	LocalHost(server::HostSettings settings, uint64_t nowMilliseconds);
	LocalHost(const LocalHost&) = delete;
	LocalHost& operator=(const LocalHost&) = delete;
	LocalHost(LocalHost&&) = delete;
	LocalHost& operator=(LocalHost&&) = delete;
	~LocalHost();

	[[nodiscard]] server::LockstepHost& Host() noexcept { return _host; }
	/// A link in this process for a client of the host; the host must outlive it
	[[nodiscard]] std::unique_ptr<HostLinkInterface> LinkFor(server::ClientId client);
	/// The host's clock moves on: the steps due are done and their messages wait for their links
	void Advance(uint64_t nowMilliseconds);

private:
	class Link;
	/// The host's messages so far go to their clients' inboxes
	void Deliver();

	server::LockstepHost _host;
	uint64_t _now {0};
	std::map<server::ClientId, std::vector<server::HostMessage>> _inboxes;
};

} // namespace openblack::online
