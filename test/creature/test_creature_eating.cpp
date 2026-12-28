/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>
#include <cstdint>

#include <bit>
#include <limits>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Creature/CreatureEating.h"
#include "Creature/CreaturePickUpRules.h"

using namespace openblack;
using creature_eating::Eaten;
using creature_eating::MealEnd;

namespace
{
constexpr float k_NaN = std::numeric_limits<float>::quiet_NaN();
} // namespace

TEST(CreatureEatingMealValue, OnlyMeatOrPlantFoodIsWorthItsRowsValue)
{
	EXPECT_FLOAT_EQ(creature_eating::MealValue(250.0f, FoodType::Meat), 250.0f);
	EXPECT_FLOAT_EQ(creature_eating::MealValue(16.0f, FoodType::Vegetable), 16.0f);
	EXPECT_FLOAT_EQ(creature_eating::MealValue(1200.0f, FoodType::MeatVegetable), 1200.0f);
	EXPECT_FLOAT_EQ(creature_eating::MealValue(80.0f, FoodType::VegetableGraze), 80.0f);
	// a special villager's food type is none: worth nothing, so it is spat out; grazing alone is no meal either
	EXPECT_FLOAT_EQ(creature_eating::MealValue(250.0f, FoodType::None), 0.0f);
	EXPECT_FLOAT_EQ(creature_eating::MealValue(80.0f, FoodType::Graze), 0.0f);
}

TEST(CreatureEatingCanBeEaten, AnObjectIsEatenWhenItCanBePickedUp)
{
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = true}));
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = false}));
	// a toy object is still eaten: only a mobile static asks whether it is a toy
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = true, .isToy = true}));
}

// The test a thing answers for the plans that eat it alive or after looking it over: never of a type found not to be
// food, never a computer creature's own villager unless a script controls it, never a toy, only what it can pick up
TEST(CreatureEatingMayEatMe, AThingIsEatenToActOnOnlyAsTheThingAllows)
{
	using creature_eating::CreatureMayEatMe;
	constexpr creature_eating::EatMeCheck k_Clear {.isObject = true, .mayPickUp = true};
	EXPECT_TRUE(CreatureMayEatMe(k_Clear));
	auto check = k_Clear;
	check.typeNotFood = true;
	EXPECT_FALSE(CreatureMayEatMe(check));
	check = k_Clear;
	check.computersOwnCreature = true;
	check.ownPlayersVillager = true;
	EXPECT_FALSE(CreatureMayEatMe(check));
	// a script controls it, or the villager is another player's
	check.computersOwnCreature = false;
	EXPECT_TRUE(CreatureMayEatMe(check));
	check.computersOwnCreature = true;
	check.ownPlayersVillager = false;
	EXPECT_TRUE(CreatureMayEatMe(check));
	check = k_Clear;
	check.isToy = true;
	EXPECT_FALSE(CreatureMayEatMe(check));
	check = k_Clear;
	check.mayPickUp = false;
	EXPECT_FALSE(CreatureMayEatMe(check));
	// a thing that is no object of the game is asked only the toy and the pick-up
	check = {.isObject = false, .typeNotFood = true, .mayPickUp = true};
	EXPECT_TRUE(CreatureMayEatMe(check));
}

TEST(CreatureEatingCanBeEaten, AMobileStaticIsEatenUnlessItIsAToy)
{
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AMobileStatic}));
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::AMobileStatic, .isToy = true}));
	// whether it can be picked up is not asked
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AMobileStatic, .mayPickUp = false}));
}

TEST(CreatureEatingCanBeEaten, NothingElseIsEaten)
{
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::Never, .mayPickUp = true}));
}

// What a creature holds counts as food by the same test, not by a food value: the thing in its own hand is off the map
// and still passes the pick-up test, so a held object is food whenever it is light enough and within reach
TEST(CreatureEatingCanBeEaten, WhatItHoldsIsFoodByTheSameTest)
{
	const creature_pick_up::Check inItsHand {.inMap = false,
	                                         .inThisHand = true,
	                                         .thingRadius = 1.0f,
	                                         .creatureRadius = 2.0f,
	                                         .reach = 10.0f,
	                                         .thingWeight = 50.0f,
	                                         .creatureWeight = 1000.0f,
	                                         .thingAllows = true};
	const bool mayPickUp = creature_pick_up::CreatureMayPickUp(inItsHand);
	EXPECT_TRUE(mayPickUp);
	// a held object with no food value (a mobile object, a tree, the football) is food
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = mayPickUp}));
	// one off the map that is not in its hand fails the pick-up test, so it is not
	auto elsewhere = inItsHand;
	elsewhere.inThisHand = false;
	EXPECT_FALSE(
	    creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = creature_pick_up::CreatureMayPickUp(elsewhere)}));
	// a held object too heavy to lift is not food
	auto heavy = inItsHand;
	heavy.thingWeight = 900.0f;
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::AnObject, .mayPickUp = creature_pick_up::CreatureMayPickUp(heavy)}));
	// a held rock, bonfire or other static is food unless it is a toy, whatever the pick-up test says
	EXPECT_TRUE(creature_eating::CanBeEaten({.as = Eaten::AMobileStatic, .mayPickUp = false}));
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::AMobileStatic, .mayPickUp = true, .isToy = true}));
	// a held creature never is
	EXPECT_FALSE(creature_eating::CanBeEaten({.as = Eaten::Never, .mayPickUp = mayPickUp}));
}

TEST(CreatureEatingPortion, AmountIsAThousandTimesTheDrawnSizeCutTowardsZero)
{
	EXPECT_EQ(creature_eating::PortionAmount(1.0f, 5000), 1000u);
	EXPECT_EQ(creature_eating::PortionAmount(0.37f, 5000), 370u);
	EXPECT_EQ(creature_eating::PortionAmount(0.9999f, 5000), 999u);
	// the product is a float before the cut: 0.051f is a little under 0.051, and its exact product under 51
	EXPECT_EQ(creature_eating::PortionAmount(0.051f, 5000), 51u);
}

TEST(CreatureEatingPortion, AmountIsNoMoreThanTheSourceHolds)
{
	EXPECT_EQ(creature_eating::PortionAmount(1.0f, 600), 600u);
	EXPECT_EQ(creature_eating::PortionAmount(0.6f, 600), 600u);
	EXPECT_EQ(creature_eating::PortionAmount(0.6f, 601), 600u);
	EXPECT_EQ(creature_eating::PortionAmount(1.0f, 0), 0u);
	// a size not a number converts to the integer indefinite, compared unsigned: the source's amount
	EXPECT_EQ(creature_eating::PortionAmount(k_NaN, 2500), 2500u);
	EXPECT_EQ(creature_eating::PortionAmount(k_NaN, 0xFFFFFFFFu), 0x80000000u);
}

TEST(CreatureEatingPortion, ItGoesToWithinOneAndAFifthTheTwoRadiiOfAPile)
{
	EXPECT_EQ(creature_eating::PileApproach(2.0f, 3.0f), 6.0f);
	// the sum is a float before the share: 0.1 + 0.2 rounds up to 0x3E99999A, times 1.2 to 0x3EB851EC
	EXPECT_EQ(std::bit_cast<uint32_t>(creature_eating::PileApproach(0.1f, 0.2f)), 0x3EB851ECu);
}

TEST(CreatureEatingPortion, ScaleIsThreeAndThreeQuartersTheDrawnSize)
{
	EXPECT_EQ(creature_eating::PortionScale(1.2f), 4.5f);
	EXPECT_EQ(creature_eating::PortionScale(1.0f), 3.75f);
}

TEST(CreatureEatingPortion, PointIsNineTenthsAndAHalfOfTheRangeTowardsTheSource)
{
	const glm::vec2 creature {100.0f, 200.0f};
	// far: 50 m away along (3, 4)
	const auto far = creature_eating::PortionPoint(creature, creature + glm::vec2 {30.0f, 40.0f}, 10.0f);
	EXPECT_NEAR(glm::distance(far, creature), 9.5f, 1e-4f);
	EXPECT_NEAR(far.x, 105.7f, 1e-4f);
	EXPECT_NEAR(far.y, 207.6f, 1e-4f);
	// near: a source 1 m away still gives a point 9.5 m away, beyond it
	const auto near = creature_eating::PortionPoint(creature, creature + glm::vec2 {0.0f, -1.0f}, 10.0f);
	EXPECT_EQ(near.x, 100.0f);
	EXPECT_NEAR(near.y, 190.5f, 1e-4f);
}

TEST(CreatureEatingPortion, PointIsTheCreaturesWhenTheSourceIsAtItsPlace)
{
	const glm::vec2 creature {12.0f, -7.0f};
	const auto point = creature_eating::PortionPoint(creature, creature, 10.0f);
	EXPECT_EQ(point, creature);
}

TEST(CreatureEatingPortion, ADifferenceNotANumberCountsAsZero)
{
	const glm::vec2 creature {12.0f, -7.0f};
	// across not a number and along zero: no scaling, the difference is added as it is
	auto point = creature_eating::PortionPoint(creature, {k_NaN, -7.0f}, 10.0f);
	EXPECT_TRUE(std::isnan(point.x));
	EXPECT_EQ(point.y, -7.0f);
	// along it not zero: scaled, and the length is not a number
	point = creature_eating::PortionPoint(creature, {k_NaN, 0.0f}, 10.0f);
	EXPECT_TRUE(std::isnan(point.x));
	EXPECT_TRUE(std::isnan(point.y));
}

// A person eaten dies before it goes: no reason given, put down to the creature's player, with the life it had, and
// nothing dropped; a neutral creature's meal is put down to no one
TEST(CreatureEatingMeal, APersonEatenDiesToTheCreaturesPlayerWithNoReasonAndNoDrop)
{
	const auto death = creature_eating::EatenPersonDeathOf(PlayerNames::PLAYER_TWO, 0.75f);
	EXPECT_EQ(death.reason, DeathReason::None);
	ASSERT_TRUE(death.killer.has_value());
	EXPECT_EQ(*death.killer, PlayerNames::PLAYER_TWO);
	EXPECT_EQ(death.amount, 0.75f);
	EXPECT_EQ(death.drop, 0);
	const auto neutral = creature_eating::EatenPersonDeathOf(PlayerNames::NEUTRAL, 0.0f);
	EXPECT_FALSE(neutral.killer.has_value());
	EXPECT_EQ(neutral.amount, 0.0f);
}

TEST(CreatureEatingMeal, LessThanFiveIsNotFoodAndFiveIsEaten)
{
	EXPECT_EQ(creature_eating::JudgeMeal(4.99f, false, false, false), MealEnd::NotFood);
	EXPECT_EQ(creature_eating::JudgeMeal(std::nextafter(5.0f, 0.0f), false, false, false), MealEnd::NotFood);
	EXPECT_EQ(creature_eating::JudgeMeal(5.0f, false, false, false), MealEnd::Eaten);
	EXPECT_EQ(creature_eating::JudgeMeal(2000.0f, false, false, false), MealEnd::Eaten);
	EXPECT_EQ(creature_eating::JudgeMeal(k_NaN, false, false, false), MealEnd::NotFood);
}

TEST(CreatureEatingMeal, APoisonedThingIsSpatOutWhateverItIsWorth)
{
	EXPECT_EQ(creature_eating::JudgeMeal(100.0f, false, false, true), MealEnd::Poisoned);
	EXPECT_EQ(creature_eating::JudgeMeal(3.0f, false, false, true), MealEnd::Poisoned);
	EXPECT_EQ(creature_eating::JudgeMeal(k_NaN, false, false, true), MealEnd::Poisoned);
}

TEST(CreatureEatingMeal, AThingMarkedIndestructibleOrInAScriptUnderTheWidescreenBarsMayNotBeEaten)
{
	// before anything else is asked of the meal (docs/wiki/creature/plans-and-needs.md)
	EXPECT_TRUE(creature_eating::RefusesMeal(true, false, false));
	EXPECT_TRUE(creature_eating::RefusesMeal(false, true, true));
	EXPECT_FALSE(creature_eating::RefusesMeal(false, true, false));
	EXPECT_FALSE(creature_eating::RefusesMeal(false, false, true));
	EXPECT_FALSE(creature_eating::RefusesMeal(false, false, false));
}

TEST(CreatureEatingMeal, AMushroomOrPileFoodIsAlwaysEaten)
{
	EXPECT_EQ(creature_eating::JudgeMeal(0.0f, true, false, false), MealEnd::Eaten);
	EXPECT_EQ(creature_eating::JudgeMeal(0.0f, false, true, false), MealEnd::Eaten);
	EXPECT_EQ(creature_eating::JudgeMeal(0.0f, true, false, true), MealEnd::Eaten);
	EXPECT_EQ(creature_eating::JudgeMeal(k_NaN, false, true, true), MealEnd::Eaten);
}

TEST(CreatureEatingMeal, HungerGoesDownByTheMealOverTheSizeCappedAtTheLargestMeal)
{
	// a size of 1 counts as 0.8: 400 / (0.8 x 1000)
	EXPECT_FLOAT_EQ(creature_eating::HungerAfterMeal(1.0f, 400.0f, 1.0f, 1000.0f), 0.5f);
	EXPECT_FLOAT_EQ(creature_eating::HungerAfterMeal(1.0f, 400.0f, 0.8f, 1000.0f), 0.5f);
	// a smaller size takes more off: 400 / (0.5 x 1000)
	EXPECT_FLOAT_EQ(creature_eating::HungerAfterMeal(1.0f, 400.0f, 0.5f, 1000.0f), 0.2f);
}

TEST(CreatureEatingMeal, HungerIsKeptWithinZeroAndOne)
{
	EXPECT_EQ(creature_eating::HungerAfterMeal(0.3f, 2000.0f, 1.0f, 1000.0f), 0.0f);
	EXPECT_EQ(creature_eating::HungerAfterMeal(0.9f, -400.0f, 1.0f, 1000.0f), 1.0f);
	EXPECT_EQ(creature_eating::HungerAfterMeal(0.5f, 400.0f, 1.0f, 1000.0f), 0.0f);
	EXPECT_EQ(creature_eating::HungerAfterMeal(1.0f, 0.0f, 1.0f, 1000.0f), 1.0f);
	// no food to energy: the whole hunger goes
	EXPECT_EQ(creature_eating::HungerAfterMeal(0.7f, 400.0f, 1.0f, 0.0f), 0.0f);
}

TEST(CreatureEatingMeal, HungerNotANumberGivesZero)
{
	EXPECT_EQ(creature_eating::HungerAfterMeal(k_NaN, 400.0f, 1.0f, 1000.0f), 0.0f);
	EXPECT_EQ(creature_eating::HungerAfterMeal(1.0f, k_NaN, 1.0f, 1000.0f), 0.0f);
	// a size not a number is kept as the meal size, not the cap
	EXPECT_EQ(creature_eating::HungerAfterMeal(1.0f, 400.0f, k_NaN, 1000.0f), 0.0f);
	// nothing over nothing
	EXPECT_EQ(creature_eating::HungerAfterMeal(1.0f, 0.0f, 1.0f, 0.0f), 0.0f);
}

TEST(CreatureEatingPile, OnlyMagicFoodIsAFoodPileToEatFrom)
{
	EXPECT_FALSE(creature_eating::IsFoodPileOutsideStoragePit(false, std::nullopt, 100.0f));
	EXPECT_FALSE(creature_eating::IsFoodPileOutsideStoragePit(false, 10.0f, 100.0f));
}

TEST(CreatureEatingPile, AMagicFoodPileWithNoStoragePitIsOutside)
{
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, std::nullopt, 0.0f));
}

TEST(CreatureEatingPile, AMagicFoodPileAtThePitsReachIsOutside)
{
	const float reach = 10.0f * creature_eating::k_PitReachPerRadius;
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, reach));
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, std::nextafter(reach, 100.0f)));
	EXPECT_FALSE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, std::nextafter(reach, 0.0f)));
	EXPECT_FALSE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, 0.0f));
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, 25.0f));
}

TEST(CreatureEatingPile, ADistanceOrRadiusNotANumberIsOutside)
{
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, 10.0f, k_NaN));
	EXPECT_TRUE(creature_eating::IsFoodPileOutsideStoragePit(true, k_NaN, 1.0f));
}

TEST(CreatureEatingPit, APitNoWiderThanFifteenTimesTheSizeWithFoodHasFood)
{
	const float limit = 1.2f * creature_eating::k_PitRadiusPerSize;
	EXPECT_TRUE(creature_eating::StoragePitHasFood(limit, 1.2f, true, false, 1));
	EXPECT_TRUE(creature_eating::StoragePitHasFood(std::nextafter(limit, 0.0f), 1.2f, true, false, 2500));
	EXPECT_FALSE(creature_eating::StoragePitHasFood(std::nextafter(limit, 100.0f), 1.2f, true, false, 2500));
	// a radius not a number passes
	EXPECT_TRUE(creature_eating::StoragePitHasFood(k_NaN, 1.2f, true, false, 2500));
}

TEST(CreatureEatingPit, APitWithoutAPileOrWithAnEmptyOrMarkedOneHasNone)
{
	EXPECT_FALSE(creature_eating::StoragePitHasFood(5.0f, 1.0f, false, false, 2500));
	EXPECT_FALSE(creature_eating::StoragePitHasFood(5.0f, 1.0f, true, true, 2500));
	EXPECT_FALSE(creature_eating::StoragePitHasFood(5.0f, 1.0f, true, false, 0));
}

TEST(CreatureEatingPit, TheOriginalsEdgesForTheWidthAndThePile)
{
	// 1.2 x 15 rounds to exactly 18: 18 passes, the next float up does not
	EXPECT_EQ(std::bit_cast<uint32_t>(1.2f * creature_eating::k_PitRadiusPerSize), 0x41900000u);
	EXPECT_TRUE(creature_eating::StoragePitHasFood(std::bit_cast<float>(0x41900000u), 1.2f, true, false, 1));
	EXPECT_FALSE(creature_eating::StoragePitHasFood(std::bit_cast<float>(0x41900001u), 1.2f, true, false, 2500));
	EXPECT_TRUE(creature_eating::StoragePitHasFood(std::bit_cast<float>(0x418FFFFFu), 1.2f, true, false, 2500));
	// a size not a number lets any width pass
	EXPECT_TRUE(creature_eating::StoragePitHasFood(100.0f, k_NaN, true, false, 2500));
	// any amount but none is food, the top bit too
	EXPECT_TRUE(creature_eating::StoragePitHasFood(5.0f, 1.2f, true, false, 0x80000000u));
}

TEST(CreatureEatingPortion, APortionHoldsItsOwnKindsResource)
{
	EXPECT_EQ(creature_eating::PortionResource(ResourceType::Food), ResourceType::Food);
	EXPECT_EQ(creature_eating::PortionResource(ResourceType::Wood), ResourceType::Wood);
	// without its row of the pot table, food
	EXPECT_EQ(creature_eating::PortionResource(std::nullopt), ResourceType::Food);
}

TEST(CreatureEatingField, AFieldHasFoodWhenItsCropHasGrownAndHoldsFood)
{
	EXPECT_TRUE(creature_eating::FieldHasFood(1.0f, 1.0f));
	EXPECT_TRUE(creature_eating::FieldHasFood(std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()));
	// the smallest amounts above nothing count
	EXPECT_TRUE(creature_eating::FieldHasFood(std::bit_cast<float>(1u), std::bit_cast<float>(1u)));
}

TEST(CreatureEatingField, NothingLessOrNotANumberIsNoFood)
{
	EXPECT_FALSE(creature_eating::FieldHasFood(0.0f, 1.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(1.0f, 0.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(-0.0f, 1.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(1.0f, -0.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(-1.0f, 1.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(1.0f, -1.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(k_NaN, 1.0f));
	EXPECT_FALSE(creature_eating::FieldHasFood(1.0f, k_NaN));
}

TEST(CreatureEatingTree, ATreeFifteenTimesTheDrawnSizeTallIsTallEnough)
{
	EXPECT_TRUE(creature_eating::TreeTallEnough(15.0f, 1.0f));
	EXPECT_FALSE(creature_eating::TreeTallEnough(std::nextafter(15.0f, 0.0f), 1.0f));
	EXPECT_TRUE(creature_eating::TreeTallEnough(30.0f, 1.0f));
	// 1.1 x 15 rounds to exactly 16.5: the floats on either side of it fall either way
	EXPECT_EQ(std::bit_cast<uint32_t>(1.1f * creature_eating::k_TreeHeightPerSize), 0x41840000u);
	EXPECT_TRUE(creature_eating::TreeTallEnough(16.5f, 1.1f));
	EXPECT_TRUE(creature_eating::TreeTallEnough(std::bit_cast<float>(0x41840001u), 1.1f));
	EXPECT_FALSE(creature_eating::TreeTallEnough(std::bit_cast<float>(0x4183FFFFu), 1.1f));
	// 0.37 x 15 rounds up to the float nearest 5.55, which is then just tall enough
	EXPECT_TRUE(creature_eating::TreeTallEnough(5.55f, 0.37f));
	EXPECT_FALSE(creature_eating::TreeTallEnough(std::nextafter(5.55f, 0.0f), 0.37f));
	// a creature of no size eats from any tree
	EXPECT_TRUE(creature_eating::TreeTallEnough(0.0f, 0.0f));
	EXPECT_TRUE(creature_eating::TreeTallEnough(-0.0f, 0.0f));
	EXPECT_TRUE(creature_eating::TreeTallEnough(std::numeric_limits<float>::infinity(), 1.0f));
}

TEST(CreatureEatingTree, AHeightOrSizeNotANumberIsNotTallEnough)
{
	EXPECT_FALSE(creature_eating::TreeTallEnough(k_NaN, 1.0f));
	EXPECT_FALSE(creature_eating::TreeTallEnough(100.0f, k_NaN));
}

TEST(CreatureEatingTallies, APersonAnAnimalOrACreatureEatenCountsAsKilled)
{
	creature_eating::Tallies tallies;
	creature_eating::CountMeal(tallies, creature_eating::k_VillagerSort);
	creature_eating::CountMeal(tallies, creature_eating::k_VillagerSort);
	creature_eating::CountMeal(tallies, creature_eating::k_AnimalSort);
	creature_eating::CountMeal(tallies, creature_eating::k_CreatureSort);
	EXPECT_EQ(tallies.peopleKilled, 2u);
	EXPECT_EQ(tallies.animalsKilled, 1u);
	EXPECT_EQ(tallies.creaturesKilled, 1u);
}

TEST(CreatureEatingTallies, AnythingElseEatenCountsNothing)
{
	creature_eating::Tallies tallies;
	// a mobile object, a feature and no type at all
	for (const uint32_t type : {0u, 3u, 5u, 8u, 0xFFFFFFFFu})
	{
		creature_eating::CountMeal(tallies, type);
	}
	EXPECT_EQ(tallies.peopleKilled, 0u);
	EXPECT_EQ(tallies.animalsKilled, 0u);
	EXPECT_EQ(tallies.creaturesKilled, 0u);
}
