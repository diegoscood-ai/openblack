/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>
#include <cstdlib>

#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/Trees.h"
#include "ECS/Villager/VillagerBirth.h"
#include "ECS/Villager/VillagerDisciple.h"
#include "ECS/WinConditions.h"
#include "Locator.h"
#include "support/GameEndFakes.h"
#include "support/RestoreService.h"

using namespace openblack;
using namespace openblack::ecs::win_conditions;

namespace
{
const char* GamePath()
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	return game != nullptr ? game : std::getenv("OPENBLACK_TEST_GAME_PATH");
}

Condition Counting(Type type, int32_t current, int32_t target)
{
	Condition condition {.type = type, .current = 0, .target = target};
	condition.Set(current);
	return condition;
}

Standing PlayerWith(PlayerNames player, std::vector<Condition> conditions, float influence = 0.0f)
{
	Standing standing {.player = player, .relativeInfluence = influence};
	for (const auto& condition : conditions)
	{
		standing.conditions.emplace(condition.type, condition);
	}
	return standing;
}
} // namespace

TEST(WinConditions, AConditionStaysDoneOnceItsCountReachesTheTarget)
{
	Condition condition {.type = Type::HousesBuilt, .target = 3};
	condition.Add(2);
	EXPECT_FALSE(condition.completed);
	condition.Add(1);
	EXPECT_TRUE(condition.completed);
	condition.Set(0); // food used up after the target was reached
	EXPECT_TRUE(condition.completed);
	EXPECT_EQ(condition.current, 0);
}

TEST(WinConditions, AConditionLineGivesItsTargetLimitsAndSteps)
{
	const auto [type, settings] = ParseConditionLine("WC_FOOD_IN_PITS:\t\t\t\t9000\t\t9000\t\t250000\t\t1000\t\t\t\t10000");
	EXPECT_EQ(type, Type::FoodInStores);
	EXPECT_EQ(settings, (Settings {.target = 9000, .least = 9000, .most = 250000, .leftStep = 1000, .rightStep = 10000}));
	// A missing number keeps its value; a word that is no number reads as 0 and stops the reading
	EXPECT_EQ(ParseConditionLine("WC_GROW_TREES: 1 2 3 4").second,
	          (Settings {.target = 1, .least = 2, .most = 3, .leftStep = 4, .rightStep = -1}));
	EXPECT_EQ(ParseConditionLine("WC_GROW_TREES: 1 x 3 4 5").second,
	          (Settings {.target = 1, .least = 0, .most = 0, .leftStep = 0, .rightStep = -1}));
	EXPECT_FALSE(ParseConditionLine("WC_UNKNOWN: 1 1 1 1 1").first.has_value());
}

TEST(WinConditions, TheTemplateHasABlockForEachMapAndSkipsCommentLines)
{
	const auto templates = ParseTemplate("WC_HOUSES_BUILT: 5 5 5 5 5\r\n"
	                                     "FORMAP one.txt\r\n"
	                                     "//\tDefaultValue\tMinValue\r\n"
	                                     "WC_HOUSES_BUILT: 1 1 150 1 10\r\n"
	                                     "WC_HOUSES_BUILT: 2 2 2 2 2\r\n"
	                                     "WC_WONDERS_BUILT: 1 1 20 1 5 // a comment hides the whole line\r\n"
	                                     "\r\n"
	                                     "FORMAP two.txt\n"
	                                     "WC_GROW_TREES: 1 1 1000 1 100");
	ASSERT_EQ(templates.size(), 2U);
	EXPECT_EQ(templates[0].mapName, "one.txt");
	ASSERT_EQ(templates[0].conditions.size(), 1U);                      // the line before the first map is dropped
	EXPECT_EQ(templates[0].conditions.at(Type::HousesBuilt).most, 150); // the first line of a type is kept
	EXPECT_EQ(templates[1].mapName, "two.txt");
	EXPECT_EQ(templates[1].conditions.at(Type::GrowTrees).rightStep, 100);
}

TEST(WinConditions, AMapTakesTheBlocksWhoseNameHoldsItsFileName)
{
	const auto templates = ParseTemplate("FORMAP mpm_2p_1.txt\nWC_HOUSES_BUILT: 7 2 150 1 10\n"
	                                     "FORMAP mpm_3p_1.txt\nWC_HOUSES_BUILT: 9 3 100 1 10\n");
	const auto limits = LimitsForMap(templates, "mpm_2p_1", DefaultLimits());
	const auto houses = static_cast<size_t>(Type::HousesBuilt);
	EXPECT_EQ(limits.targets[houses], 7);
	EXPECT_EQ(limits.least[houses], 2);
	EXPECT_EQ(limits.most[houses], 150);
	EXPECT_EQ(limits.leftSteps[houses], 1);
	EXPECT_EQ(limits.rightSteps[houses], 10);
	// A condition the block does not name keeps the limits it had
	const auto trees = static_cast<size_t>(Type::GrowTrees);
	EXPECT_EQ(limits.least[trees], k_DefaultMinTarget);
	EXPECT_EQ(limits.most[trees], k_DefaultMaxTarget);
	EXPECT_EQ(limits.targets[trees], 0);
}

TEST(WinConditions, TheHostsButtonsStayWithinTheLimits)
{
	EXPECT_EQ(AdjustTarget(10, 25, 1, 500), 35);
	EXPECT_EQ(AdjustTarget(490, 25, 1, 500), 490);
	EXPECT_EQ(AdjustTarget(1, -1, 1, 500), 1);
	EXPECT_EQ(AdjustTimeLimit(k_DefaultTimeLimitMinutes, k_TimeLimitLargeStep), 90U);
	EXPECT_EQ(AdjustTimeLimit(10, -k_TimeLimitSmallStep), 10U);
	EXPECT_EQ(AdjustTimeLimit(1400, k_TimeLimitLargeStep), 1400U);
	EXPECT_EQ(AdjustTimeLimit(1380, k_TimeLimitLargeStep), 1440U);
	EXPECT_EQ(TimeLimitTurn(k_DefaultTimeLimitMinutes), 18000U);
}

TEST(WinConditions, WithNoConditionsAndNoTimeLimitTheCheckDoesNotRun)
{
	const std::vector<Standing> standings {PlayerWith(PlayerNames::PLAYER_ONE, {})};
	const auto result = CheckTurn(standings, 0, 100, 18000, false);
	EXPECT_FALSE(result.ran);
	EXPECT_TRUE(result.checkLosers);
	EXPECT_FALSE(result.gameOver);
	// A skirmish has no time limit
	EXPECT_FALSE(CheckTurn(standings, 0, 18000, 18000, true).ran);
}

TEST(WinConditions, TheScoreIsTheShareOfTheConditionsDone)
{
	const std::vector<Standing> standings {
	    PlayerWith(PlayerNames::PLAYER_ONE, {Counting(Type::HousesBuilt, 1, 4), Counting(Type::WondersBuilt, 1, 1)}),
	    PlayerWith(PlayerNames::PLAYER_TWO, {Counting(Type::HousesBuilt, 2, 4), Counting(Type::WondersBuilt, 0, 1)}),
	};
	const auto result = CheckTurn(standings, 2, 100, 18000, false);
	ASSERT_TRUE(result.ran);
	EXPECT_FALSE(result.gameOver);
	ASSERT_EQ(result.scores.size(), 2U);
	EXPECT_FLOAT_EQ(result.scores[0], 0.25f * 0.5f + 0.5f);
	EXPECT_FLOAT_EQ(result.scores[1], 0.5f * 0.5f);
	EXPECT_TRUE(result.ranking.empty());
}

TEST(WinConditions, ThePlayerWithEveryConditionDoneWinsAndTheOthersAreRanked)
{
	const std::vector<Standing> standings {
	    PlayerWith(PlayerNames::PLAYER_ONE, {Counting(Type::HousesBuilt, 1, 4)}, 0.5f),
	    PlayerWith(PlayerNames::PLAYER_TWO, {Counting(Type::HousesBuilt, 4, 4)}, 0.1f),
	    PlayerWith(PlayerNames::PLAYER_THREE, {Counting(Type::HousesBuilt, 1, 4)}, 0.4f),
	};
	const auto result = CheckTurn(standings, 1, 100, 18000, false);
	ASSERT_TRUE(result.gameOver);
	EXPECT_FLOAT_EQ(result.scores[1], 1.0f);
	// A tie goes to the larger share of the influence
	EXPECT_EQ(result.ranking,
	          (std::vector<PlayerNames> {PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_THREE}));
}

TEST(WinConditions, TheTimeLimitEndsTheGameWithTheHighestShareFirst)
{
	std::vector<Standing> standings {
	    PlayerWith(PlayerNames::PLAYER_ONE, {Counting(Type::HousesBuilt, 1, 4)}),
	    PlayerWith(PlayerNames::PLAYER_TWO, {Counting(Type::HousesBuilt, 3, 4)}),
	};
	standings[0].hasCitadel = false; // a player with no citadel makes the game check who lost
	const auto result = CheckTurn(standings, 1, 18000, 18000, false);
	EXPECT_TRUE(result.gameOver);
	EXPECT_TRUE(result.checkLosers);
	EXPECT_EQ(result.ranking, (std::vector<PlayerNames> {PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE}));
	// With no conditions at the time limit, every player has every condition done: the influence decides
	const std::vector<Standing> none {PlayerWith(PlayerNames::PLAYER_ONE, {}, 0.2f),
	                                  PlayerWith(PlayerNames::PLAYER_TWO, {}, 0.7f)};
	const auto ended = CheckTurn(none, 0, 18000, 18000, false);
	EXPECT_TRUE(ended.gameOver);
	EXPECT_EQ(ended.ranking, (std::vector<PlayerNames> {PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE}));
}

TEST(WinConditions, APlayerWhoLostBeforeIsNotRanked)
{
	std::vector<Standing> standings {
	    PlayerWith(PlayerNames::PLAYER_ONE, {Counting(Type::HousesBuilt, 4, 4)}),
	    PlayerWith(PlayerNames::PLAYER_TWO, {Counting(Type::HousesBuilt, 3, 4)}),
	};
	standings[1].hasLost = true;
	const auto result = CheckTurn(standings, 1, 100, 18000, false);
	EXPECT_EQ(result.ranking, (std::vector<PlayerNames> {PlayerNames::PLAYER_ONE}));
}

// The game's own condition template: every block of the shipped network maps reads, each with every condition
TEST(WinConditions, TheGamesTemplateGivesEveryShippedMapItsConditions)
{
	const char* game = GamePath();
	if (game == nullptr)
	{
		GTEST_SKIP() << "no game data (OPENBLACK_GAME_PATH or OPENBLACK_TEST_GAME_PATH)";
	}
	const auto path = std::filesystem::path(game) / "Online Maps" / "ConditionTemplate.txt";
	std::ifstream file(path, std::ios::binary);
	if (!file)
	{
		GTEST_SKIP() << "no " << path.string();
	}
	const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	const auto templates = ParseTemplate(text);
	ASSERT_EQ(templates.size(), 6U);
	EXPECT_EQ(templates[0].mapName, "mpm_2p_1.txt");
	for (const auto& block : templates)
	{
		EXPECT_EQ(block.conditions.size(), k_TypeCount) << block.mapName;
	}
	const auto limits = LimitsForMap(templates, "mpm_2p_1", DefaultLimits());
	const auto food = static_cast<size_t>(Type::FoodInStores);
	EXPECT_EQ(limits.targets[food], 9000);
	EXPECT_EQ(limits.most[food], 250000);
	EXPECT_EQ(limits.leftSteps[food], 1000);
	EXPECT_EQ(limits.rightSteps[food], 10000);
}

// A count over its target is the exact quotient rounded once: a count past 2 to the 24th is not rounded first
TEST(WinConditions, ACountOverItsTargetIsTheExactQuotientRoundedOnce)
{
	const std::vector<Standing> standings {
	    PlayerWith(PlayerNames::PLAYER_ONE, {Counting(Type::PrayerPowerGenerated, 16777217, 16777219)}),
	    PlayerWith(PlayerNames::PLAYER_TWO, {Counting(Type::PrayerPowerGenerated, 16777217, 50000003)}),
	};
	const auto result = CheckTurn(standings, 1, 100, 18000, false);
	ASSERT_EQ(result.scores.size(), 2U);
	// The quotients rounded once (the floats of the counts first would give 0x3F7FFFFC and 0x3EABCC76)
	EXPECT_EQ(std::bit_cast<uint32_t>(result.scores[0]), 0x3F7FFFFEU);
	EXPECT_EQ(std::bit_cast<uint32_t>(result.scores[1]), 0x3EABCC77U);
}

// A death counts as killed for its killer but for no reason, starving, an animal, a chant, exhaustion and old age
TEST(WinConditions, ADeathCountsAsKilledButForTheNaturalReasons)
{
	EXPECT_FALSE(CountsAsKilled(DeathReason::None));
	EXPECT_FALSE(CountsAsKilled(DeathReason::Starving));
	EXPECT_TRUE(CountsAsKilled(DeathReason::Spell));
	EXPECT_FALSE(CountsAsKilled(DeathReason::Animal));
	EXPECT_FALSE(CountsAsKilled(DeathReason::Chant));
	EXPECT_TRUE(CountsAsKilled(DeathReason::PlayerInteraction));
	EXPECT_TRUE(CountsAsKilled(DeathReason::PlayerInteractionDrown));
	EXPECT_TRUE(CountsAsKilled(DeathReason::Sacrifice));
	EXPECT_FALSE(CountsAsKilled(DeathReason::Exhaustion));
	EXPECT_FALSE(CountsAsKilled(DeathReason::OldAge));
}

// A disciple that changes house is counted as converted by its player after the move, only when that player differs
TEST(WinConditions, AVillagerMovedToAnotherPlayersTownIsConvertedByTheNewPlayer)
{
	EXPECT_EQ(ConvertingPlayer(PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_TWO), PlayerNames::PLAYER_TWO);
	EXPECT_EQ(ConvertingPlayer(std::nullopt, PlayerNames::PLAYER_TWO), PlayerNames::PLAYER_TWO);
	EXPECT_EQ(ConvertingPlayer(PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE), std::nullopt);
	EXPECT_EQ(ConvertingPlayer(PlayerNames::PLAYER_ONE, std::nullopt), std::nullopt);
}

// A player's conditions count only those the host gave it: with none (any game that is not a network game) nothing
// counts, and a given one counts from 0 to its target and stays done (raffclar's AddToCondition, test_game_end_conditions)
TEST(WinConditions, OnlyAConditionThePlayerWasGivenCounts)
{
	Conditions conditions {};
	AddToCondition(conditions, Type::BuildingsCreatureSmashed, 1);
	EXPECT_FALSE(HasCondition(conditions, Type::BuildingsCreatureSmashed));
	const std::array<std::pair<Type, int32_t>, 1> picks {{{Type::BuildingsCreatureSmashed, 2}}};
	GiveConditions(conditions, picks);
	ASSERT_TRUE(HasCondition(conditions, Type::BuildingsCreatureSmashed));
	EXPECT_FALSE(HasCondition(conditions, Type::BuildingsPlayerSmashed));
	AddToCondition(conditions, Type::BuildingsPlayerSmashed, 5);
	EXPECT_FALSE(HasCondition(conditions, Type::BuildingsPlayerSmashed));
	AddToCondition(conditions, Type::BuildingsCreatureSmashed, 1);
	EXPECT_EQ(conditions.at(static_cast<size_t>(Type::BuildingsCreatureSmashed))->current, 1);
	EXPECT_FALSE(conditions.at(static_cast<size_t>(Type::BuildingsCreatureSmashed))->completed);
	AddToCondition(conditions, Type::BuildingsCreatureSmashed, 1);
	EXPECT_TRUE(conditions.at(static_cast<size_t>(Type::BuildingsCreatureSmashed))->completed);
	SetCondition(conditions, Type::BuildingsCreatureSmashed, 0);
	EXPECT_TRUE(conditions.at(static_cast<size_t>(Type::BuildingsCreatureSmashed))->completed);
}

// The world's counts go to the game end: a disciple converted by a new player, a tree a water spell grows for its player,
// a child born for its mother's player;
// no tree made, or a disciple that stays with its player, counts nothing
TEST(WinConditionCounts, TheWorldsCountsReachTheGameEndOnlyForAThingThatCounts)
{
	const test::RestoreService<Locator::gameEndSystem> keepEnd;
	auto& end = static_cast<test::CountingGameEnd&>(Locator::gameEndSystem::emplace<test::CountingGameEnd>());
	ecs::villager::CountConverted(PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE);
	ecs::CountTreeGrown(entt::null);
	ecs::villager::CountBorn(std::nullopt);
	EXPECT_TRUE(end.counts.empty());
	ecs::villager::CountConverted(PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_TWO);
	ecs::CountTreeGrownBy(PlayerNames::PLAYER_THREE);
	ecs::villager::CountBorn(PlayerNames::PLAYER_ONE);
	using Count = test::CountingGameEnd::Count;
	EXPECT_EQ(end.counts,
	          (std::vector {Count {.player = PlayerNames::PLAYER_TWO, .type = Type::VillagersConverted, .amount = 1},
	                        Count {.player = PlayerNames::PLAYER_THREE, .type = Type::GrowTrees, .amount = 1},
	                        Count {.player = PlayerNames::PLAYER_ONE, .type = Type::VillagersBornInTown, .amount = 1}}));
}
