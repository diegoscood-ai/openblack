/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GamePackets.h"

#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ECS/Registry.h"
#include "ECS/Systems/InputStateInterface.h"
#include "GamePacketSession.h"
#include "Locator.h"

namespace openblack::game_packets
{
namespace
{
struct GamePacketsState
{
	std::vector<Packet> buffer;  ///< The game's packet buffer
	/// The session between the flush and the turn: the local one unless a network game put its own
	std::unique_ptr<SessionInterface> session = std::make_unique<LocalSession>();
	std::unordered_map<uint8_t, Handler> handlers;
};

/// This module's state (Locator::inputState)
GamePacketsState& Get()
{
	if (!Locator::inputState::has_value())
	{
		std::fputs("game_packets: no input state in the locator (Locator::inputState)\n", stderr);
		std::abort();
	}
	return Locator::inputState::value().Get<GamePacketsState>();
}

constexpr size_t k_AutoFlush = 6; ///< Push flushes once the buffer holds 6 packets
} // namespace

void Push(const Packet& packet)
{
	auto& state = Get();
	state.buffer.push_back(packet);
	if (state.buffer.size() >= k_AutoFlush)
	{
		Flush();
	}
}

void Flush()
{
	auto& state = Get();
	state.session->Write(state.buffer);
	state.buffer.clear();
}

void DispatchQueuedPackets()
{
	auto& state = Get();
	// the whole list, in the order it was sent; a handler may send new packets: they wait in the buffer for the next flush
	auto packets = state.session->TakeTurn();
	for (auto packet : packets)
	{
		// The index and its unique id must still match (an entity's version); otherwise the handler gets null
		if (packet.object != entt::null &&
		    (!Locator::entitiesRegistry::has_value() || !Locator::entitiesRegistry::value().Valid(packet.object)))
		{
			packet.object = entt::null;
		}
		if (const auto handler = state.handlers.find(static_cast<uint8_t>(packet.type)); handler != state.handlers.end())
		{
			handler->second(packet);
		}
	}
}

void SetHandler(Type type, Handler handler)
{
	Get().handlers[static_cast<uint8_t>(type)] = std::move(handler);
}

size_t Pending()
{
	const auto& state = Get();
	return state.buffer.size() + state.session->Waiting().size();
}

bool IsPending(Type type, PlayerNames player)
{
	const auto& state = Get();
	const auto same = [type, player](const Packet& packet) { return packet.type == type && packet.player == player; };
	return std::ranges::any_of(state.buffer, same) || std::ranges::any_of(state.session->Waiting(), same);
}

void Reset()
{
	auto& state = Get();
	state.buffer.clear();
	state.session->Clear();
}

void ClearSession()
{
	Get().session->Clear();
}

void SetSession(std::unique_ptr<SessionInterface> session)
{
	Get().session = session != nullptr ? std::move(session) : std::make_unique<LocalSession>();
}

bool IsNetworkGame()
{
	return Locator::inputState::has_value() && !Get().session->IsSinglePlayer();
}

void ClearHandlers()
{
	Get().handlers.clear();
}

} // namespace openblack::game_packets
