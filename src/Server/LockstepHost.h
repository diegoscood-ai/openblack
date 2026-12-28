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

#include <optional>
#include <span>
#include <variant>
#include <vector>

#include "Enums.h"
#include "Input/GamePackets.h"
#include "Online/StartData.h"

// The host of a network game: the message server that orders every player's packets into one block a turn, the
// superpacket, and sends it to every player, while each player's computer runs the whole world (input lockstep). It
// holds no world and opens no connection: what reaches it is given to it, and what it sends is taken from it, so the
// computer that hosts can run it beside its own game and a test can run it with no network. Wiki:
// docs/wiki/online/README.md#the-turn-loop-and-lockstep.
namespace openblack::server
{

/// A player's connection to the host
using ClientId = uint32_t;

/// A player came into the game or went. A player the start expected and who never came goes with no client
struct PlayerListChange
{
	std::optional<ClientId> client;
	std::optional<PlayerNames> player;
	bool left {false};
	bool operator==(const PlayerListChange&) const = default;
};

/// Every expected player is in, or the wait for them is over: the players load the game
struct GameLoopStarted
{
	/// The time between two turns
	uint32_t turnMilliseconds {0};
	bool operator==(const GameLoopStarted&) const = default;
};

/// The turns start again after the players loaded, or after a stop
struct GameLoopRestarted
{
	bool operator==(const GameLoopRestarted&) const = default;
};

/// The turns stop until a player asks for them again
struct GameLoopStopped
{
	bool operator==(const GameLoopStopped&) const = default;
};

/// One turn: the blocks of packets the players sent since the turn before, in the order they reached the host, each
/// packet stamped with its sender's player
struct SuperPacket
{
	uint32_t turn {0};
	std::vector<game_packets::Packet> packets;
};

/// The lobby's choices for the game: the map, the time limit and the winning conditions, as the host chose them
struct StartChoices
{
	online::StartData start;
	bool operator==(const StartChoices&) const = default;
};

using HostMessage =
    std::variant<PlayerListChange, GameLoopStarted, GameLoopRestarted, GameLoopStopped, SuperPacket, StartChoices>;

/// A message the host sends to one player
struct Outgoing
{
	ClientId to {0};
	HostMessage message;
};

struct HostSettings
{
	/// The players the game waits for before it starts
	uint32_t expectedPlayers {0};
	/// The time between two turns
	uint32_t turnMilliseconds {100};
	/// After this long the game starts with the players that came
	uint32_t waitForPlayersMilliseconds {20000};
};

class LockstepHost
{
public:
	LockstepHost(HostSettings settings, uint64_t nowMilliseconds);

	/// A player connects as one of the land's players. False after the start, or for a client or a player already in.
	/// The last expected player's join starts the game at once
	[[nodiscard]] bool Join(ClientId client, PlayerNames player, uint64_t nowMilliseconds);
	/// The lobby's choices: told at once to every player in, and to each player that joins later, before its join. A host
	/// given none tells none
	void SetStartData(online::StartData start);
	/// A player's connection goes. The blocks every player sent for the next turn go with it
	void Leave(ClientId client);
	/// A block of a player's packets, one flush of its game. It goes into the next superpacket, behind the blocks that
	/// came before it; a block from a client that is not in is dropped
	void Receive(ClientId client, std::span<const game_packets::Packet> packets);
	/// A player's game asks the turns to start again (after its load) or to stop. Each is told to every player, once
	void RestartLoop(uint64_t nowMilliseconds);
	void StopLoop(uint64_t nowMilliseconds);
	/// Does every step that is due by this time: before the start, the check that the players are in; after it, a
	/// superpacket for each turn that is due
	void Advance(uint64_t nowMilliseconds);
	/// The messages sent since the last call, in the order they were sent
	[[nodiscard]] std::vector<Outgoing> TakeOutgoing();

	[[nodiscard]] bool Started() const noexcept { return _started; }
	/// The turn of the next superpacket
	[[nodiscard]] uint32_t Turn() const noexcept { return _turn; }

private:
	struct Client
	{
		ClientId id {0};
		PlayerNames player {PlayerNames::PLAYER_ONE};
	};

	/// The host's clock, which counts only while the turns run, as a stopwatch does
	[[nodiscard]] uint64_t Elapsed(uint64_t nowMilliseconds) const noexcept;
	void StartClock(uint64_t nowMilliseconds);
	void StopClock(uint64_t nowMilliseconds);
	void Step(uint64_t nowMilliseconds);
	void CheckReadyToGo(uint64_t nowMilliseconds);
	void SendToAll(const HostMessage& message);
	void SendToAllBut(ClientId client, const HostMessage& message);
	[[nodiscard]] const Client* Find(ClientId client) const;

	HostSettings _settings;
	std::vector<Client> _clients;
	std::vector<game_packets::Packet> _queue;
	std::vector<Outgoing> _outgoing;
	std::optional<online::StartData> _start;
	uint64_t _clockCounted {0};
	std::optional<uint64_t> _clockRunningSince;
	uint64_t _lastStep {0};
	uint32_t _turn {0};
	bool _started {false};
	bool _listening {true};
};

} // namespace openblack::server
