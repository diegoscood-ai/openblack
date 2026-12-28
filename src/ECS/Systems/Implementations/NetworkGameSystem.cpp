/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "NetworkGameSystem.h"

#include <utility>
#include <variant>

#include "Input/GamePacketSession.h"
#include "Input/GamePackets.h"

using namespace openblack::ecs::systems;

namespace
{
/// The game's packet session while a network game plays: the player's hosted session, which the network game keeps
/// too, to give it the host's turns
class SharedSession final: public openblack::game_packets::SessionInterface
{
public:
	explicit SharedSession(std::shared_ptr<openblack::online::HostedSession> session)
	    : _session(std::move(session))
	{
	}

	void Write(std::span<const openblack::game_packets::Packet> packets) override { _session->Write(packets); }
	[[nodiscard]] std::vector<openblack::game_packets::Packet> TakeTurn() override { return _session->TakeTurn(); }
	[[nodiscard]] std::span<const openblack::game_packets::Packet> Waiting() const override { return _session->Waiting(); }
	void Clear() override { _session->Clear(); }
	[[nodiscard]] bool IsSinglePlayer() const override { return _session->IsSinglePlayer(); }

private:
	std::shared_ptr<openblack::online::HostedSession> _session;
};
} // namespace

void NetworkGameSystem::Join(std::unique_ptr<online::HostLinkInterface> link)
{
	Leave();
	_link = std::move(link);
	auto* sender = _link.get();
	_session = std::make_shared<online::HostedSession>(
	    [sender](std::span<const game_packets::Packet> packets) { sender->SendBlock(packets); });
}

void NetworkGameSystem::Update()
{
	if (_link == nullptr)
	{
		return;
	}
	for (const auto& message : _link->TakeMessages())
	{
		if (const auto* choices = std::get_if<server::StartChoices>(&message); choices != nullptr)
		{
			_session->ReceiveStartData(choices->start);
		}
		else if (const auto* superPacket = std::get_if<server::SuperPacket>(&message); superPacket != nullptr)
		{
			_session->ReceiveSuperPacket(superPacket->turn, superPacket->packets);
		}
		else if (std::holds_alternative<server::GameLoopStarted>(message) && !_playing)
		{
			// Every expected player is in, or the wait is over: the players load the game
			_startDue = true;
		}
	}
}

std::optional<openblack::online::StartData> NetworkGameSystem::TakeStart()
{
	if (!std::exchange(_startDue, false) || _session == nullptr || _playing)
	{
		return std::nullopt;
	}
	// The game is a network game from its start: the land loads with the hosted session in place
	_playing = true;
	game_packets::SetSession(std::make_unique<SharedSession>(_session));
	return _session->Start();
}

void NetworkGameSystem::BeginPlay()
{
	if (_link == nullptr || !_playing)
	{
		return;
	}
	_link->AskForTurns();
}

void NetworkGameSystem::Leave()
{
	if (_link == nullptr)
	{
		return;
	}
	_link->Leave();
	if (_playing)
	{
		game_packets::SetSession(nullptr);
	}
	_link.reset();
	_session.reset();
	_startDue = false;
	_playing = false;
}
