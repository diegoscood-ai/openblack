/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <array>
#include <map>
#include <memory>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include <gtest/gtest.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "ECS/GameEndRules.h"
#include "ECS/Systems/Implementations/GameEndSystem.h"
#include "ECS/Trees.h"
#include "ECS/Villager/VillagerBirth.h"
#include "ECS/Villager/VillagerDisciple.h"
#include "ECS/WinConditions.h"
#include "Locator.h"
#include "Online/HostedSession.h"
#include "Online/StartData.h"
#include "Server/LockstepHost.h"
#include "support/RestoreService.h"

using namespace openblack;
using namespace openblack::game_end;
using openblack::ecs::components::GameStanding;

namespace
{
struct FakeGod
{
	bool human {false};
	bool computer {false};
	bool temple {true};
	bool creature {true};
	bool mind {false};
	uint32_t godsDefeated {0};
	/// Its place in the order of the gods that left, 0 for none
	uint32_t place {0};
	float influence {0.0f};
	GameStanding standing;
};

class FakeWorld final: public World
{
public:
	std::map<PlayerNames, FakeGod> gods;
	uint32_t placesCounted {0};

	[[nodiscard]] std::vector<PlayerNames> ActiveGods() const override
	{
		std::vector<PlayerNames> active;
		for (const auto& [player, god] : gods)
		{
			if (god.human || god.computer)
			{
				active.push_back(player);
			}
		}
		return active;
	}
	[[nodiscard]] bool IsHuman(PlayerNames player) const override { return gods.at(player).human; }
	[[nodiscard]] bool HasTemple(PlayerNames player) const override { return gods.at(player).temple; }
	[[nodiscard]] float InfluencePower(PlayerNames player) const override { return gods.at(player).influence; }
	[[nodiscard]] GameStanding& Standing(PlayerNames player) override { return gods.at(player).standing; }
	[[nodiscard]] GameStanding* FindStanding(PlayerNames player) override
	{
		const auto found = gods.find(player);
		return found != gods.end() ? &found->second.standing : nullptr;
	}
	void RemoveCreature(PlayerNames player) override { gods.at(player).creature = false; }
	void CountGodDefeated(PlayerNames player) override { ++gods.at(player).godsDefeated; }
	void TakeNextPlace(PlayerNames player) override { gods.at(player).place = ++placesCounted; }
	void StopMind(PlayerNames player) override { gods.at(player).mind = false; }
};

constexpr auto k_One = PlayerNames::PLAYER_ONE;
constexpr auto k_Two = PlayerNames::PLAYER_TWO;
constexpr auto k_Three = PlayerNames::PLAYER_THREE;
constexpr auto k_Five = PlayerNames::PLAYER_FIVE;

/// The player and computer gods, each with its mind going
FakeWorld PlayerAndComputers(size_t computers)
{
	FakeWorld world;
	world.gods[k_One] = {.human = true};
	for (size_t i = 1; i <= computers; ++i)
	{
		world.gods[static_cast<PlayerNames>(i)] = {.computer = true, .mind = true};
	}
	return world;
}
} // namespace

TEST(GameEnd, NothingEndsAGameThatIsNotASkirmish)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_Two].temple = false;
	State state;
	const auto events = ProcessTurn(world, false, state, 1);
	EXPECT_TRUE(events.empty());
	EXPECT_FALSE(world.gods[k_Two].standing.out);
	EXPECT_TRUE(world.gods[k_Two].creature);
	EXPECT_FALSE(state.decided);
}

TEST(GameEnd, AGodWithATempleStaysIn)
{
	auto world = PlayerAndComputers(2);
	State state;
	EXPECT_TRUE(ProcessTurn(world, true, state, 1).empty());
	EXPECT_FALSE(world.gods[k_Two].standing.out);
	EXPECT_TRUE(world.gods[k_Two].mind);
}

TEST(GameEnd, TheLastComputerGodWithoutATempleDecidesTheGame)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_Two].temple = false;
	State state;
	const auto events = ProcessTurn(world, true, state, 1);
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[0].god, k_Two);
	EXPECT_TRUE(state.decided);
	// out, its creature gone, counted out once and its mind stopped
	EXPECT_TRUE(world.gods[k_Two].standing.out);
	EXPECT_TRUE(world.gods[k_Two].standing.finished);
	EXPECT_FALSE(world.gods[k_Two].creature);
	EXPECT_FALSE(world.gods[k_Two].mind);
	// in a skirmish the player counts a computer god defeated, and as the last god in takes the first place
	EXPECT_EQ(world.gods[k_One].godsDefeated, 1u);
	EXPECT_EQ(world.gods[k_One].place, 1u);
	// a computer god takes no place
	EXPECT_EQ(world.gods[k_Two].place, 0u);
}

TEST(GameEnd, WithThreeGodsTheGameGoesOnAfterTheFirstIsOut)
{
	auto world = PlayerAndComputers(2);
	world.gods[k_Three].temple = false;
	State state;
	auto events = ProcessTurn(world, true, state, 1);
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOut);
	EXPECT_EQ(events[0].god, k_Three);
	EXPECT_FALSE(state.decided);
	EXPECT_EQ(world.gods[k_One].godsDefeated, 1u);
	EXPECT_EQ(world.gods[k_One].place, 0u);
	// a god is counted out once only
	EXPECT_TRUE(ProcessTurn(world, true, state, 1).empty());
	EXPECT_EQ(world.gods[k_One].godsDefeated, 1u);
	// then the second computer god goes
	world.gods[k_Two].temple = false;
	events = ProcessTurn(world, true, state, 1);
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[0].god, k_Two);
	EXPECT_EQ(world.gods[k_One].godsDefeated, 2u);
	EXPECT_EQ(world.gods[k_One].place, 1u);
}

TEST(GameEnd, ThePlayerOutWithTwoGodsLeftLetsTheGameGoOn)
{
	auto world = PlayerAndComputers(2);
	world.gods[k_One].temple = false;
	State state;
	const auto events = ProcessTurn(world, true, state, 1);
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOut);
	EXPECT_EQ(events[0].god, k_One);
	EXPECT_FALSE(state.decided);
	// the player takes the first place out; no human is left in to count it
	EXPECT_EQ(world.gods[k_One].place, 1u);
	EXPECT_TRUE(world.gods[k_Two].mind);
}

TEST(GameEnd, ThePlayerOutAgainstOneGodDecidesTheGame)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_One].temple = false;
	State state;
	const auto events = ProcessTurn(world, true, state, 1);
	ASSERT_EQ(events.size(), 1u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[0].god, k_One);
	EXPECT_TRUE(state.decided);
	EXPECT_EQ(world.gods[k_One].place, 1u);
}

TEST(GameEnd, TheLastTwoGodsFallingInOneTurnBothDecideTheGame)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_One].temple = false;
	world.gods[k_Two].temple = false;
	State state;
	const auto events = ProcessTurn(world, true, state, 1);
	// each is counted in player order, and with one god at most left each one's fall decides the game
	ASSERT_EQ(events.size(), 2u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[0].god, k_One);
	EXPECT_EQ(events[1].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[1].god, k_Two);
	EXPECT_TRUE(state.decided);
}

TEST(GameEnd, NothingRunsOnceTheGameIsDecided)
{
	auto world = PlayerAndComputers(2);
	world.gods[k_Two].temple = false;
	world.gods[k_Three].temple = false;
	State state;
	const auto events = ProcessTurn(world, true, state, 1);
	// both are out in the same turn, so each is counted out with one god left
	ASSERT_EQ(events.size(), 2u);
	EXPECT_EQ(events[0].kind, Event::Kind::GodOutAndDecided);
	EXPECT_EQ(events[1].kind, Event::Kind::GodOutAndDecided);
	world.gods[k_One].temple = false;
	EXPECT_TRUE(ProcessTurn(world, true, state, 1).empty());
	EXPECT_FALSE(world.gods[k_One].standing.out);
}

TEST(GameEnd, PlayersFiveToSevenNeverLoseByTheTempleRule)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_Five] = {.computer = true, .temple = false, .mind = true};
	State state;
	EXPECT_TRUE(ProcessTurn(world, true, state, 1).empty());
	EXPECT_FALSE(world.gods[k_Five].standing.out);
	EXPECT_TRUE(world.gods[k_Five].creature);
}

TEST(GameEnd, AnUnplayedPlayerTakesNoPart)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_Three] = {.temple = false};
	State state;
	EXPECT_TRUE(ProcessTurn(world, true, state, 1).empty());
	EXPECT_FALSE(world.gods[k_Three].standing.out);
}

TEST(GameEnd, OutsideASkirmishAComputerGodOutCountsForNoHuman)
{
	auto world = PlayerAndComputers(2);
	CountOut(world, k_Three, false);
	EXPECT_EQ(world.gods[k_One].godsDefeated, 0u);
	CountOut(world, k_Three, true);
	EXPECT_EQ(world.gods[k_One].godsDefeated, 1u);
}

TEST(GameEndSystem, KeepsTheEventsUntilTakenAndForgetsThemOnANewLand)
{
	// each god out is logged to the game's log
	if (spdlog::get("game") == nullptr)
	{
		spdlog::create<spdlog::sinks::null_sink_mt>("game");
	}
	auto owned = std::make_unique<FakeWorld>(PlayerAndComputers(2));
	auto& world = *owned;
	ecs::systems::GameEndSystem system(std::move(owned), true);
	world.gods[k_Three].temple = false;
	system.ProcessTurn(1);
	world.gods[k_Two].temple = false;
	system.ProcessTurn(1);
	EXPECT_TRUE(system.IsDecided());
	const auto events = system.TakeEvents();
	ASSERT_EQ(events.size(), 2u);
	EXPECT_EQ(events[0].god, k_Three);
	EXPECT_EQ(events[1].god, k_Two);
	EXPECT_TRUE(system.TakeEvents().empty());
	system.Reset();
	EXPECT_FALSE(system.IsDecided());
}

// Every ten turns each god keeps its share of the influence of all the gods, from the second place of its history on
TEST(GameEnd, EveryTenTurnsEachGodKeepsItsShareOfTheInfluence)
{
	auto world = PlayerAndComputers(2);
	world.gods[k_One].influence = 1.0f;
	world.gods[k_Two].influence = 3.0f;
	world.gods[k_Three].influence = 4.0f;
	State state;
	EXPECT_TRUE(ProcessTurn(world, true, state, 9).empty());
	EXPECT_EQ(world.gods[k_One].standing.scoreHistoryIndex, 0);
	EXPECT_TRUE(ProcessTurn(world, true, state, 10).empty());
	EXPECT_TRUE(ProcessTurn(world, true, state, 11).empty());
	world.gods[k_One].influence = 4.0f;
	EXPECT_TRUE(ProcessTurn(world, true, state, 20).empty());
	const auto& one = world.gods[k_One].standing;
	EXPECT_EQ(one.scoreHistoryIndex, 2);
	EXPECT_EQ(one.scoreHistory[0], 0.0f);
	EXPECT_EQ(one.scoreHistory[1], 1.0f / 8.0f);
	EXPECT_EQ(one.scoreHistory[2], 4.0f / 11.0f);
	EXPECT_EQ(world.gods[k_Three].standing.scoreHistory[1], 4.0f / 8.0f);
}

TEST(GameEnd, NoScoreIsKeptOutsideASkirmishOrOnceTheGameIsDecided)
{
	auto world = PlayerAndComputers(1);
	world.gods[k_One].influence = 1.0f;
	State state;
	EXPECT_TRUE(ProcessTurn(world, false, state, 10).empty());
	EXPECT_EQ(world.gods[k_One].standing.scoreHistoryIndex, 0);
	state.decided = true;
	EXPECT_TRUE(ProcessTurn(world, true, state, 20).empty());
	EXPECT_EQ(world.gods[k_One].standing.scoreHistoryIndex, 0);
}

// Once the last place is written, every score moves down one place for the next
TEST(GameEnd, AFullScoreHistoryMovesDownForTheNextScore)
{
	GameStanding standing;
	for (int i = 1; i < static_cast<int>(GameStanding::k_ScoreHistoryCount); ++i)
	{
		AddScore(standing, static_cast<float>(i));
	}
	EXPECT_EQ(standing.scoreHistoryIndex, 499);
	EXPECT_EQ(standing.scoreHistory[499], 499.0f);
	AddScore(standing, 500.0f);
	EXPECT_EQ(standing.scoreHistoryIndex, 499);
	EXPECT_EQ(standing.scoreHistory[0], 1.0f);
	EXPECT_EQ(standing.scoreHistory[498], 499.0f);
	EXPECT_EQ(standing.scoreHistory[499], 500.0f);
}

namespace
{
using openblack::ecs::win_conditions::Type;

/// The game's log, which the game end writes to
void MakeGameLog()
{
	if (spdlog::get("game") == nullptr)
	{
		spdlog::create<spdlog::sinks::null_sink_mt>("game");
	}
}

/// A condition of a god, which the test expects it has
const ecs::win_conditions::Condition& ConditionOf(const FakeWorld& world, PlayerNames god, Type type)
{
	const auto& condition = world.gods.at(god).standing.conditions.at(static_cast<size_t>(type));
	EXPECT_TRUE(condition.has_value());
	static const ecs::win_conditions::Condition k_None {};
	return condition.has_value() ? *condition : k_None;
}
} // namespace

// A network game's start gives every active player each picked condition with its target, counting from 0, and the
// time limit becomes a turn, 600 a minute; a god nobody plays gets none, and a new land forgets the time limit
TEST(GameEndSystem, ANetworkGamesStartGivesEveryActivePlayerTheConditionsAndTheTimeLimit)
{
	MakeGameLog();
	auto owned = std::make_unique<FakeWorld>(PlayerAndComputers(1));
	auto& world = *owned;
	world.gods[k_Three] = {};
	ecs::systems::GameEndSystem system(std::move(owned), false);
	EXPECT_FALSE(system.TimeLimitTurn().has_value());
	const std::array<std::pair<Type, int32_t>, 2> picks {{{Type::HousesBuilt, 4}, {Type::GrowTrees, 30}}};
	system.StartNetworkGame(picks, 45);
	ASSERT_TRUE(system.TimeLimitTurn().has_value());
	EXPECT_EQ(*system.TimeLimitTurn(), 45U * 600U);
	for (const auto god : {k_One, k_Two})
	{
		EXPECT_EQ(ConditionOf(world, god, Type::HousesBuilt),
		          (ecs::win_conditions::Condition {.type = Type::HousesBuilt, .current = 0, .target = 4, .completed = false}));
		EXPECT_EQ(ConditionOf(world, god, Type::GrowTrees).target, 30);
		EXPECT_FALSE(world.gods[god].standing.conditions.at(static_cast<size_t>(Type::KillVillagers)).has_value());
	}
	for (const auto& condition : world.gods[k_Three].standing.conditions)
	{
		EXPECT_FALSE(condition.has_value());
	}
	system.AddToCondition(k_Two, Type::HousesBuilt, 1);
	EXPECT_EQ(ConditionOf(world, k_Two, Type::HousesBuilt).current, 1);
	EXPECT_EQ(ConditionOf(world, k_One, Type::HousesBuilt).current, 0);
	system.Reset();
	EXPECT_FALSE(system.TimeLimitTurn().has_value());
}

// Two computers play a network game through the host, in memory: the host's lobby choices reach both players' sessions,
// each computer's game end gives both gods the same conditions and time limit from them, and each count the world gives
// reaches its player's condition once
TEST(GameEndSystem, ATwoPlayerNetworkGameGivesBothComputersTheHostsConditions)
{
	MakeGameLog();
	online::StartData start {.map = "mpm_2p_1", .timeLimitMinutes = 20};
	start.targets.at(static_cast<size_t>(Type::VillagersConverted)) = 3;
	start.targets.at(static_cast<size_t>(Type::VillagersBornInTown)) = 5;
	start.targets.at(static_cast<size_t>(Type::GrowTrees)) = 10;

	server::LockstepHost host({.expectedPlayers = 2, .turnMilliseconds = 100, .waitForPlayersMilliseconds = 20000}, 0);
	std::map<server::ClientId, std::unique_ptr<online::HostedSession>> sessions;
	for (const server::ClientId client : {1U, 2U})
	{
		sessions[client] = std::make_unique<online::HostedSession>([](std::span<const game_packets::Packet>) {});
	}
	host.SetStartData(start);
	ASSERT_TRUE(host.Join(1, k_One, 0));
	ASSERT_TRUE(host.Join(2, k_Two, 0));
	EXPECT_TRUE(host.Started());
	for (const auto& message : host.TakeOutgoing())
	{
		if (const auto* choices = std::get_if<server::StartChoices>(&message.message); choices != nullptr)
		{
			sessions.at(message.to)->ReceiveStartData(choices->start);
		}
	}

	const test::RestoreService<Locator::gameEndSystem> keepEnd;
	for (const server::ClientId client : {1U, 2U})
	{
		const auto& received = sessions.at(client)->Start();
		ASSERT_TRUE(received.has_value());
		// Each computer runs the whole world: both gods, a human each
		auto owned = std::make_unique<FakeWorld>();
		auto& world = *owned;
		world.gods[k_One] = {.human = true};
		world.gods[k_Two] = {.human = true};
		auto& end = Locator::gameEndSystem::emplace<ecs::systems::GameEndSystem>(std::move(owned), false);
		const auto picks = online::ConditionPicks(*received);
		end.StartNetworkGame(picks, received->timeLimitMinutes);
		ASSERT_TRUE(end.TimeLimitTurn().has_value());
		EXPECT_EQ(*end.TimeLimitTurn(), 20U * 600U);

		ecs::villager::CountConverted(k_One, k_Two);
		ecs::villager::CountBorn(k_One);
		ecs::CountTreeGrownBy(k_Two);
		for (const auto god : {k_One, k_Two})
		{
			EXPECT_EQ(ConditionOf(world, god, Type::VillagersConverted).target, 3);
			EXPECT_EQ(ConditionOf(world, god, Type::VillagersBornInTown).target, 5);
			EXPECT_EQ(ConditionOf(world, god, Type::GrowTrees).target, 10);
		}
		EXPECT_EQ(ConditionOf(world, k_Two, Type::VillagersConverted).current, 1);
		EXPECT_EQ(ConditionOf(world, k_One, Type::VillagersConverted).current, 0);
		EXPECT_EQ(ConditionOf(world, k_One, Type::VillagersBornInTown).current, 1);
		EXPECT_EQ(ConditionOf(world, k_Two, Type::VillagersBornInTown).current, 0);
		EXPECT_EQ(ConditionOf(world, k_Two, Type::GrowTrees).current, 1);
		EXPECT_EQ(ConditionOf(world, k_One, Type::GrowTrees).current, 0);
		Locator::gameEndSystem::reset();
	}
}
