/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "Input/GamePacketSession.h"
#include "Input/GamePackets.h"

using namespace openblack;
using game_packets::Packet;
using game_packets::Type;

namespace
{
Packet Tap(int32_t value)
{
	return {.type = Type::Tap, .value = value};
}

std::vector<int32_t> ValuesOf(const std::vector<Packet>& packets)
{
	std::vector<int32_t> values;
	for (const auto& packet : packets)
	{
		values.push_back(packet.value);
	}
	return values;
}

/// A session that keeps what it is given as the local one does and writes each call into a log, so a test sees what
/// the packet path asks of the session
class RecordingSession final: public game_packets::SessionInterface
{
public:
	explicit RecordingSession(std::vector<std::string>& log)
	    : _log(log)
	{
	}

	void Write(std::span<const Packet> packets) override
	{
		std::string line = "write";
		for (const auto& packet : packets)
		{
			line += " " + std::to_string(packet.value);
		}
		_log.push_back(line);
		_local.Write(packets);
	}

	std::vector<Packet> TakeTurn() override
	{
		_log.emplace_back("take");
		return _local.TakeTurn();
	}

	[[nodiscard]] std::span<const Packet> Waiting() const override { return _local.Waiting(); }
	[[nodiscard]] bool IsSinglePlayer() const override { return true; }

	void Clear() override
	{
		_log.emplace_back("clear");
		_local.Clear();
	}

private:
	std::vector<std::string>& _log;
	game_packets::LocalSession _local;
};

/// The same sends, flushes, turns and map clear as the game makes them, with the values each turn applied
std::vector<std::vector<int32_t>> RunTodaysFlow()
{
	static std::vector<int32_t> applied;
	applied.clear();
	game_packets::SetHandler(Type::Tap, [](const Packet& packet) {
		applied.push_back(packet.value);
		// A handler's packet waits for the next flush
		if (packet.value == 3)
		{
			game_packets::Push(Tap(30));
		}
	});
	std::vector<std::vector<int32_t>> turns;
	const auto turn = [&turns]() {
		applied.clear();
		game_packets::DispatchQueuedPackets();
		turns.push_back(applied);
	};
	game_packets::Push(Tap(1));
	game_packets::Push(Tap(2));
	turn(); // nothing flushed yet
	game_packets::Flush();
	game_packets::Push(Tap(3));
	turn(); // the first flush only
	game_packets::Flush();
	turn(); // 3, whose handler sends 30
	for (int32_t i = 10; i < 17; ++i)
	{
		game_packets::Push(Tap(i)); // the buffer flushes by itself at 6, behind 30
	}
	turn();
	game_packets::Flush();
	game_packets::Push(Tap(20));
	game_packets::ClearSession(); // a land load: the flushed 16 go, the buffered 20 stays
	game_packets::Flush();
	turn();
	game_packets::ClearHandlers();
	return turns;
}
} // namespace

TEST(GamePacketSession, TheLocalSessionGivesEveryWrittenPacketToTheNextTurnInOrder)
{
	game_packets::LocalSession session;
	const std::vector<Packet> first {Tap(1), Tap(2)};
	const std::vector<Packet> second {Tap(3)};
	session.Write(first);
	session.Write(second);
	EXPECT_EQ(session.Waiting().size(), 3U);
	EXPECT_EQ(ValuesOf(session.TakeTurn()), (std::vector<int32_t> {1, 2, 3}));
	EXPECT_TRUE(session.Waiting().empty());
	EXPECT_TRUE(session.TakeTurn().empty());
}

TEST(GamePacketSession, TheLocalSessionsClearDropsWhatWaits)
{
	game_packets::LocalSession session;
	const std::vector<Packet> packets {Tap(1)};
	session.Write(packets);
	session.Clear();
	EXPECT_TRUE(session.Waiting().empty());
	session.Write(packets);
	EXPECT_EQ(ValuesOf(session.TakeTurn()), (std::vector<int32_t> {1}));
}

// The packet path through the default session applies each packet on the turn and in the order it did before the
// session: after its flush, a handler's packet a flush later, the flush by itself at 6, the map's clear
TEST(GamePacketSession, TheDefaultSessionKeepsTodaysTurnsAndOrder)
{
	game_packets::Reset();
	const auto turns = RunTodaysFlow();
	const std::vector<std::vector<int32_t>> expected {{}, {1, 2}, {3}, {30, 10, 11, 12, 13, 14}, {20}};
	EXPECT_EQ(turns, expected);
	EXPECT_EQ(game_packets::Pending(), 0U);
}

// A session put in place takes the flushes and gives the turns: the same flow writes and takes in the same steps, and
// the turns are the same
TEST(GamePacketSession, APutSessionTakesTheFlushesAndGivesTheTurns)
{
	game_packets::Reset();
	std::vector<std::string> log;
	game_packets::SetSession(std::make_unique<RecordingSession>(log));
	const auto turns = RunTodaysFlow();
	game_packets::SetSession(nullptr);
	const std::vector<std::vector<int32_t>> expected {{}, {1, 2}, {3}, {30, 10, 11, 12, 13, 14}, {20}};
	EXPECT_EQ(turns, expected);
	const std::vector<std::string> expectedLog {"take", "write 1 2",   "take",  "write 3",  "take", "write 30 10 11 12 13 14",
	                                            "take", "write 15 16", "clear", "write 20", "take"};
	EXPECT_EQ(log, expectedLog);
}

// What waits in the session counts as pending, and the old session's packets go with it when another is put in place
TEST(GamePacketSession, PendingReadsTheSessionAndAPutSessionStartsEmpty)
{
	game_packets::Reset();
	game_packets::Push(Tap(1));
	game_packets::Flush();
	game_packets::Push(Tap(2));
	EXPECT_EQ(game_packets::Pending(), 2U);
	EXPECT_TRUE(game_packets::IsPending(Type::Tap, PlayerNames::PLAYER_ONE));
	std::vector<std::string> log;
	game_packets::SetSession(std::make_unique<RecordingSession>(log));
	EXPECT_EQ(game_packets::Pending(), 1U); // the buffer's packet only
	game_packets::SetSession(nullptr);
	EXPECT_EQ(game_packets::Pending(), 1U);
	game_packets::Reset();
	EXPECT_EQ(game_packets::Pending(), 0U);
}
