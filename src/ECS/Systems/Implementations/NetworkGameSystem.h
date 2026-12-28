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

#include "ECS/Systems/NetworkGameSystemInterface.h"
#include "Online/HostedSession.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{

class NetworkGameSystem final: public NetworkGameSystemInterface
{
public:
	void Join(std::unique_ptr<online::HostLinkInterface> link) override;
	void Update() override;
	[[nodiscard]] std::optional<online::StartData> TakeStart() override;
	void BeginPlay() override;
	void Leave() override;
	[[nodiscard]] bool InGame() const override { return _link != nullptr; }

private:
	std::unique_ptr<online::HostLinkInterface> _link;
	/// The player's session, shared with the game's packets once play begins
	std::shared_ptr<online::HostedSession> _session;
	/// The host started the game and the game has not taken the start yet
	bool _startDue {false};
	bool _playing {false};
};

} // namespace openblack::ecs::systems
