/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "Input/GamePacketSession.h"
#include "Input/GamePackets.h"
#include "Online/HostedSession.h"
#include "Online/StartData.h"
#include "Server/LockstepHost.h"

using namespace openblack;
using game_packets::Packet;
using game_packets::Type;
using server::ClientId;
using server::LockstepHost;

namespace
{
Packet Tap(int32_t value, PlayerNames player = PlayerNames::PLAYER_ONE)
{
	return {.type = Type::Tap, .value = value, .player = player};
}

std::vector<int32_t> ValuesOf(std::span<const Packet> packets)
{
	std::vector<int32_t> values;
	for (const auto& packet : packets)
	{
		values.push_back(packet.value);
	}
	return values;
}

std::vector<PlayerNames> PlayersOf(std::span<const Packet> packets)
{
	std::vector<PlayerNames> players;
	for (const auto& packet : packets)
	{
		players.push_back(packet.player);
	}
	return players;
}

/// The superpackets one client got, in order
std::vector<server::SuperPacket> SuperPacketsTo(const std::vector<server::Outgoing>& outgoing, ClientId client)
{
	std::vector<server::SuperPacket> superPackets;
	for (const auto& message : outgoing)
	{
		if (const auto* superPacket = std::get_if<server::SuperPacket>(&message.message);
		    superPacket != nullptr && message.to == client)
		{
			superPackets.push_back(*superPacket);
		}
	}
	return superPackets;
}

template <typename T>
size_t CountTo(const std::vector<server::Outgoing>& outgoing, ClientId client)
{
	size_t count = 0;
	for (const auto& message : outgoing)
	{
		count += message.to == client && std::holds_alternative<T>(message.message) ? 1 : 0;
	}
	return count;
}

constexpr server::HostSettings k_TwoPlayers {
    .expectedPlayers = 2, .turnMilliseconds = 100, .waitForPlayersMilliseconds = 20000};

/// A host with both players in at its start and the turns running from time 1000: turn n is due at 1100 + 100 n
LockstepHost StartedHost()
{
	LockstepHost host(k_TwoPlayers, 0);
	EXPECT_TRUE(host.Join(1, PlayerNames::PLAYER_ONE, 0));
	EXPECT_TRUE(host.Join(2, PlayerNames::PLAYER_TWO, 0));
	host.RestartLoop(1000);
	(void)host.TakeOutgoing();
	return host;
}

/// The host and two players' sessions joined by a fake network that holds every message until it is delivered, as a
/// network would hold it on the way
struct FakeNetwork
{
	LockstepHost host {k_TwoPlayers, 0};
	std::map<ClientId, std::unique_ptr<online::HostedSession>> sessions;
	std::vector<std::pair<ClientId, std::vector<Packet>>> toHost;
	std::vector<server::Outgoing> toClients;

	online::HostedSession& Add(ClientId client)
	{
		auto session = std::make_unique<online::HostedSession>([this, client](std::span<const Packet> packets) {
			toHost.emplace_back(client, std::vector<Packet>(packets.begin(), packets.end()));
		});
		auto& added = *session;
		sessions[client] = std::move(session);
		return added;
	}

	/// Every message on the way arrives: the blocks at the host, then the host's messages at the players
	void Deliver()
	{
		for (const auto& [client, packets] : toHost)
		{
			host.Receive(client, packets);
		}
		toHost.clear();
		DeliverToClients();
	}

	void DeliverToClients()
	{
		auto outgoing = host.TakeOutgoing();
		toClients.insert(toClients.end(), outgoing.begin(), outgoing.end());
		for (const auto& message : toClients)
		{
			if (const auto* superPacket = std::get_if<server::SuperPacket>(&message.message); superPacket != nullptr)
			{
				sessions.at(message.to)->ReceiveSuperPacket(superPacket->turn, superPacket->packets);
			}
			else if (const auto* choices = std::get_if<server::StartChoices>(&message.message); choices != nullptr)
			{
				sessions.at(message.to)->ReceiveStartData(choices->start);
			}
		}
		toClients.clear();
	}
};
} // namespace

TEST(LockstepHost, TheGameStartsAtTheLastExpectedJoinAndTheTurnsWaitForTheLoads)
{
	LockstepHost host(k_TwoPlayers, 0);
	EXPECT_TRUE(host.Join(1, PlayerNames::PLAYER_ONE, 10));
	EXPECT_FALSE(host.Started());
	EXPECT_FALSE(host.Join(1, PlayerNames::PLAYER_THREE, 20)); // a client already in
	EXPECT_FALSE(host.Join(3, PlayerNames::PLAYER_ONE, 20));   // a player already taken
	EXPECT_TRUE(host.Join(2, PlayerNames::PLAYER_TWO, 30));
	EXPECT_TRUE(host.Started());
	EXPECT_FALSE(host.Join(3, PlayerNames::PLAYER_THREE, 40)); // the host takes no player after the start
	const auto outgoing = host.TakeOutgoing();
	EXPECT_EQ(CountTo<server::GameLoopStarted>(outgoing, 1), 1U);
	EXPECT_EQ(CountTo<server::GameLoopStarted>(outgoing, 2), 1U);
	EXPECT_EQ(CountTo<server::PlayerListChange>(outgoing, 1), 2U); // its own join and the other's
	// No turn until a game asks for them, however long it takes
	host.Advance(100000);
	EXPECT_TRUE(SuperPacketsTo(host.TakeOutgoing(), 1).empty());
	host.RestartLoop(100000);
	host.Advance(100250);
	const auto superPackets = SuperPacketsTo(host.TakeOutgoing(), 1);
	ASSERT_EQ(superPackets.size(), 2U);
	EXPECT_EQ(superPackets[0].turn, 0U);
	EXPECT_EQ(superPackets[1].turn, 1U);
}

TEST(LockstepHost, AfterTheWaitTheGameStartsWithThePlayersThatCame)
{
	LockstepHost host({.expectedPlayers = 3, .turnMilliseconds = 100, .waitForPlayersMilliseconds = 20000}, 0);
	EXPECT_TRUE(host.Join(1, PlayerNames::PLAYER_ONE, 0));
	host.Advance(20000);
	EXPECT_FALSE(host.Started()); // the wait is not over at its last millisecond
	host.Advance(20100);
	EXPECT_TRUE(host.Started());
	const auto outgoing = host.TakeOutgoing();
	EXPECT_EQ(CountTo<server::GameLoopStarted>(outgoing, 1), 1U);
	// Its own join, and one leave for each of the two expected players who never came
	EXPECT_EQ(CountTo<server::PlayerListChange>(outgoing, 1), 3U);
	const auto& last = std::get<server::PlayerListChange>(outgoing.back().message);
	EXPECT_TRUE(last.left);
	EXPECT_FALSE(last.client.has_value());
}

TEST(LockstepHost, ATurnHoldsTheBlocksInTheOrderTheyCameStampedWithTheirSender)
{
	auto host = StartedHost();
	const std::vector<Packet> first {Tap(1), Tap(2)};
	const std::vector<Packet> second {Tap(3, PlayerNames::PLAYER_ONE)}; // a packet naming another player than its sender
	const std::vector<Packet> third {Tap(4)};
	host.Receive(1, first);
	host.Receive(2, second);
	host.Receive(1, third);
	host.Receive(9, third); // a client that is not in
	host.Advance(1100);
	const auto outgoing = host.TakeOutgoing();
	for (const ClientId client : {ClientId {1}, ClientId {2}})
	{
		const auto superPackets = SuperPacketsTo(outgoing, client);
		ASSERT_EQ(superPackets.size(), 1U);
		EXPECT_EQ(ValuesOf(superPackets[0].packets), (std::vector<int32_t> {1, 2, 3, 4}));
		EXPECT_EQ(PlayersOf(superPackets[0].packets),
		          (std::vector<PlayerNames> {PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_TWO,
		                                     PlayerNames::PLAYER_ONE}));
	}
}

TEST(LockstepHost, ATurnGoesEveryTurnTimeAndALateHostSendsEachTurnItOwes)
{
	auto host = StartedHost();
	host.Advance(1099);
	EXPECT_TRUE(SuperPacketsTo(host.TakeOutgoing(), 1).empty());
	host.Advance(1100);
	EXPECT_EQ(SuperPacketsTo(host.TakeOutgoing(), 1).size(), 1U);
	host.Advance(1550); // four turns late: every one goes, empty ones too
	const auto superPackets = SuperPacketsTo(host.TakeOutgoing(), 1);
	ASSERT_EQ(superPackets.size(), 4U);
	EXPECT_EQ(superPackets.back().turn, 4U);
	EXPECT_TRUE(superPackets.back().packets.empty());
	EXPECT_EQ(host.Turn(), 5U);
}

TEST(LockstepHost, ALeaveDropsTheBlocksWaitingForTheNextTurn)
{
	auto host = StartedHost();
	const std::vector<Packet> block {Tap(1)};
	host.Receive(1, block);
	host.Receive(2, block);
	host.Leave(2);
	const auto leaves = host.TakeOutgoing();
	EXPECT_EQ(CountTo<server::PlayerListChange>(leaves, 1), 1U);
	EXPECT_EQ(CountTo<server::PlayerListChange>(leaves, 2), 0U);
	host.Advance(1100);
	const auto superPackets = SuperPacketsTo(host.TakeOutgoing(), 1);
	ASSERT_EQ(superPackets.size(), 1U);
	EXPECT_TRUE(superPackets[0].packets.empty());
}

TEST(LockstepHost, AStopHoldsTheTurnsAndTheClockUntilARestart)
{
	auto host = StartedHost();
	host.Advance(1150); // turn 0 at 1100
	host.StopLoop(1150);
	host.StopLoop(1160); // told once
	host.Advance(9000);
	auto outgoing = host.TakeOutgoing();
	EXPECT_EQ(SuperPacketsTo(outgoing, 1).size(), 1U);
	EXPECT_EQ(CountTo<server::GameLoopStopped>(outgoing, 1), 1U);
	// The clock stood at 150 after the start; the next turn is due at 200, 50 after the restart
	host.RestartLoop(9000);
	host.Advance(9049);
	outgoing = host.TakeOutgoing();
	EXPECT_EQ(CountTo<server::GameLoopRestarted>(outgoing, 1), 1U);
	EXPECT_TRUE(SuperPacketsTo(outgoing, 1).empty());
	host.Advance(9050);
	EXPECT_EQ(SuperPacketsTo(host.TakeOutgoing(), 1).size(), 1U);
}

TEST(HostedSession, ATurnTakesTheNextSuperPacketOnlyOnceItIsIn)
{
	std::vector<std::vector<int32_t>> sent;
	online::HostedSession session([&sent](std::span<const Packet> packets) { sent.push_back(ValuesOf(packets)); });
	const std::vector<Packet> block {Tap(1), Tap(2)};
	session.Write(block);
	session.Write({}); // an empty flush sends nothing
	EXPECT_EQ(sent, (std::vector<std::vector<int32_t>> {{1, 2}}));
	EXPECT_FALSE(session.HasTurn());
	EXPECT_TRUE(session.TakeTurn().empty());
	EXPECT_EQ(session.NextTurn(), 0U);
	const std::vector<Packet> turn0 {Tap(10), Tap(11)};
	const std::vector<Packet> turn1 {Tap(12)};
	session.ReceiveSuperPacket(1, turn1); // a gap: not applied
	session.ReceiveSuperPacket(0, turn0);
	session.ReceiveSuperPacket(0, turn0); // a repeat: not applied
	session.ReceiveSuperPacket(1, turn1);
	EXPECT_EQ(session.Waiting().size(), 3U);
	session.Clear(); // the map's clear keeps the turns in
	EXPECT_EQ(ValuesOf(session.TakeTurn()), (std::vector<int32_t> {10, 11}));
	EXPECT_EQ(ValuesOf(session.TakeTurn()), (std::vector<int32_t> {12}));
	EXPECT_FALSE(session.HasTurn());
	EXPECT_EQ(session.NextTurn(), 2U);
}

// Two players' computers send their blocks through the host and each applies the same packets in the same order, turn
// by turn, whatever order the blocks took on the way
TEST(HostedSession, EveryComputerAppliesTheSameTurns)
{
	FakeNetwork network;
	auto& one = network.Add(1);
	auto& two = network.Add(2);
	ASSERT_TRUE(network.host.Join(1, PlayerNames::PLAYER_ONE, 0));
	ASSERT_TRUE(network.host.Join(2, PlayerNames::PLAYER_TWO, 0));
	network.host.RestartLoop(0);
	const std::vector<Packet> fromTwo {Tap(20), Tap(21)};
	const std::vector<Packet> fromOne {Tap(10)};
	two.Write(fromTwo);
	one.Write(fromOne);
	network.Deliver();
	network.host.Advance(100);
	network.DeliverToClients();
	one.Write(fromOne);
	network.Deliver();
	network.host.Advance(200);
	network.DeliverToClients();
	for (auto* session : {&one, &two})
	{
		ASSERT_TRUE(session->HasTurn());
		const auto turn0 = session->TakeTurn();
		EXPECT_EQ(ValuesOf(turn0), (std::vector<int32_t> {20, 21, 10}));
		EXPECT_EQ(PlayersOf(turn0),
		          (std::vector<PlayerNames> {PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE}));
		EXPECT_EQ(ValuesOf(session->TakeTurn()), (std::vector<int32_t> {10}));
		EXPECT_FALSE(session->HasTurn());
	}
}

// The game's packet path with a hosted session put in place: the flush goes to the host as one block and the turn
// applies the host's superpacket, the other player's packets with it
TEST(HostedSession, TheGamesPacketsGoThroughTheHost)
{
	game_packets::Reset();
	FakeNetwork network;
	ASSERT_TRUE(network.host.Join(1, PlayerNames::PLAYER_ONE, 0));
	ASSERT_TRUE(network.host.Join(2, PlayerNames::PLAYER_TWO, 0));
	network.host.RestartLoop(0);
	auto& other = network.Add(2);
	std::vector<std::vector<int32_t>> sentByThisComputer;
	auto own = std::make_unique<online::HostedSession>([&network, &sentByThisComputer](std::span<const Packet> packets) {
		sentByThisComputer.push_back(ValuesOf(packets));
		network.toHost.emplace_back(1, std::vector<Packet>(packets.begin(), packets.end()));
	});
	auto* ownSession = own.get();
	game_packets::SetSession(std::move(own));

	static std::vector<std::pair<int32_t, PlayerNames>> applied;
	applied.clear();
	game_packets::SetHandler(Type::Tap, [](const Packet& packet) { applied.emplace_back(packet.value, packet.player); });
	game_packets::Push(Tap(1));
	game_packets::Push(Tap(2));
	game_packets::Flush();
	const std::vector<Packet> fromOther {Tap(7)};
	other.Write(fromOther);
	game_packets::DispatchQueuedPackets(); // nothing from the host yet
	EXPECT_TRUE(applied.empty());
	network.Deliver();
	network.host.Advance(100);
	auto outgoing = network.host.TakeOutgoing();
	for (const auto& superPacket : SuperPacketsTo(outgoing, 1))
	{
		ownSession->ReceiveSuperPacket(superPacket.turn, superPacket.packets);
	}
	game_packets::DispatchQueuedPackets();
	EXPECT_EQ(sentByThisComputer, (std::vector<std::vector<int32_t>> {{1, 2}}));
	EXPECT_EQ(applied, (std::vector<std::pair<int32_t, PlayerNames>> {
	                       {1, PlayerNames::PLAYER_ONE}, {2, PlayerNames::PLAYER_ONE}, {7, PlayerNames::PLAYER_TWO}}));
	game_packets::ClearHandlers();
	game_packets::SetSession(nullptr);
	game_packets::Reset();
}

namespace
{
/// A lobby's choices: a map, an hour's time limit, and two of the conditions ticked
online::StartData TwoConditions()
{
	online::StartData start {.map = "Nemesis_Battle", .timeLimitMinutes = 60};
	start.targets.at(static_cast<size_t>(ecs::win_conditions::Type::GrowTrees)) = 50;
	start.targets.at(static_cast<size_t>(ecs::win_conditions::Type::KillVillagers)) = 20;
	return start;
}
} // namespace

// The conditions every player gets are those the host ticked, in the order of the conditions, each with its target; the
// map is the one the lobby named in the Online Maps folder, else the default map
TEST(StartData, TheTickedConditionsAndTheMapsFile)
{
	using ecs::win_conditions::Type;
	const auto start = TwoConditions();
	EXPECT_EQ(online::ConditionPicks(start),
	          (std::vector<std::pair<Type, int32_t>> {{Type::KillVillagers, 20}, {Type::GrowTrees, 50}}));
	EXPECT_TRUE(online::ConditionPicks(online::StartData {}).empty());
	EXPECT_EQ(online::MapFile(start), std::filesystem::path("Online Maps") / "Nemesis_Battle.map");
	EXPECT_EQ(online::MapFile(online::StartData {}), std::filesystem::path("Online Maps") / "mpm_2p_1.map");
	EXPECT_EQ(online::StartData {}.timeLimitMinutes, 30U);
}

// The host tells the lobby's choices to every player in, and to a player that joins later before its join; a host given
// none tells none
TEST(LockstepHost, TheLobbysChoicesReachEveryPlayerAndEachLaterJoin)
{
	LockstepHost host(k_TwoPlayers, 0);
	ASSERT_TRUE(host.Join(1, PlayerNames::PLAYER_ONE, 0));
	EXPECT_EQ(CountTo<server::StartChoices>(host.TakeOutgoing(), 1), 0U);
	host.SetStartData(TwoConditions());
	ASSERT_TRUE(host.Join(2, PlayerNames::PLAYER_TWO, 0));
	const auto outgoing = host.TakeOutgoing();
	EXPECT_EQ(CountTo<server::StartChoices>(outgoing, 1), 1U);
	EXPECT_EQ(CountTo<server::StartChoices>(outgoing, 2), 1U);
	ASSERT_FALSE(outgoing.empty());
	EXPECT_EQ(outgoing.at(1).to, 2U);
	EXPECT_TRUE(std::holds_alternative<server::StartChoices>(outgoing.at(1).message));
	EXPECT_TRUE(std::holds_alternative<server::PlayerListChange>(outgoing.at(2).message));
}

// Each player's session keeps the lobby's choices the host sent, the last ones in
TEST(HostedSession, KeepsTheLobbysChoices)
{
	FakeNetwork network;
	auto& one = network.Add(1);
	auto& two = network.Add(2);
	EXPECT_FALSE(one.Start().has_value());
	ASSERT_TRUE(network.host.Join(1, PlayerNames::PLAYER_ONE, 0));
	network.host.SetStartData(online::StartData {});
	network.host.SetStartData(TwoConditions());
	ASSERT_TRUE(network.host.Join(2, PlayerNames::PLAYER_TWO, 0));
	network.DeliverToClients();
	for (const auto* session : {&one, &two})
	{
		ASSERT_TRUE(session->Start().has_value());
		EXPECT_EQ(*session->Start(), TwoConditions());
	}
}

// The game is a network game while a hosted session carries its packets, and a single player game with the local one
TEST(HostedSession, MakesTheGameANetworkGame)
{
	game_packets::Reset();
	EXPECT_FALSE(game_packets::IsNetworkGame());
	EXPECT_TRUE(game_packets::LocalSession {}.IsSinglePlayer());
	game_packets::SetSession(std::make_unique<online::HostedSession>([](std::span<const Packet> /*packets*/) {}));
	EXPECT_TRUE(game_packets::IsNetworkGame());
	game_packets::SetSession(nullptr);
	EXPECT_FALSE(game_packets::IsNetworkGame());
}
