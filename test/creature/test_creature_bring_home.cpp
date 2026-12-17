/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <optional>
#include <string_view>

#include <gtest/gtest.h>

#include "Creature/CreatureBringHome.h"
#include "Creature/CreatureEating.h"
#include "Creature/CreatureIdleMind.h"
#include "Creature/CreaturePlanActions.h"
#include "Creature/CreatureThrow.h"
#include "Enums.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace plan_actions = openblack::creature_plan_actions;
namespace bring = openblack::creature_bring_home;

namespace
{
uint32_t First(uint32_t /*range*/)
{
	return 0;
}

const plan_actions::Executor& ActionNamed(std::string_view name)
{
	const auto* action = plan_actions::For(name);
	EXPECT_NE(action, nullptr) << name;
	static const plan_actions::Executor k_None {};
	return action != nullptr ? *action : k_None;
}

void ExpectWalkHome(const Step& step, glm::vec2 home, float within)
{
	EXPECT_EQ(step.kind, Step::Kind::Move);
	EXPECT_EQ(step.movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(step.movement.point, home);
	EXPECT_FLOAT_EQ(step.movement.maxDistance, within);
	ASSERT_TRUE(step.gaze.has_value());
	EXPECT_TRUE(step.gaze->goingTowards);
}

void ExpectPutDown(const Step& step)
{
	EXPECT_EQ(step.kind, Step::Kind::Object);
	EXPECT_EQ(step.order.kind, ObjectOrder::Kind::Discard);
	EXPECT_EQ(step.order.animation, creature_throw::k_PutDown);
	// the put-down at home is the agenda's main step, as the game adds it
	EXPECT_TRUE(step.main);
}

void ExpectPickUp(const Step& step, uint32_t thing)
{
	EXPECT_EQ(step.kind, Step::Kind::Object);
	EXPECT_EQ(step.order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ(step.order.object, thing);
	ASSERT_TRUE(step.gaze.has_value());
	EXPECT_EQ(step.gaze->object, thing);
}

constexpr glm::vec2 k_Home {100.0f, 200.0f};
} // namespace

// The three actions of the game's table that bring things home act on the things that the table names
TEST(CreatureBringHome, TheActionsActOnTheirThings)
{
	using plan_actions::Build;
	using plan_actions::Target;
	EXPECT_EQ(ActionNamed("BringHome").target, Target::BringableHome);
	EXPECT_EQ(ActionNamed("BringHome").build, Build::BringHome);
	EXPECT_EQ(ActionNamed("BringFoodHome").target, Target::Food);
	EXPECT_EQ(ActionNamed("BringFoodHome").build, Build::BringFoodHome);
	EXPECT_EQ(ActionNamed("TakeFoodFromFieldToHome").target, Target::FieldWithFood);
	EXPECT_EQ(ActionNamed("TakeFoodFromFieldToHome").build, Build::TakeFieldFoodHome);
	// Taking fish home is done to itself, as fishing to eat is
	EXPECT_EQ(ActionNamed("TakeFishHome").target, Target::None);
	EXPECT_EQ(ActionNamed("TakeFishHome").build, Build::TakeFishHome);
	EXPECT_TRUE(plan_actions::WalksByItsHeight(Build::TakeFishHome));
}

// Only a thing more than 50 m from home, not alive, that the creature can pick up
TEST(CreatureBringHome, OnlyFarLifelessThingsThatItCanPickUp)
{
	EXPECT_TRUE(bring::CanBeBroughtHome(50.5f, false, true));
	EXPECT_FALSE(bring::CanBeBroughtHome(50.0f, false, true));
	EXPECT_FALSE(bring::CanBeBroughtHome(80.0f, true, true));
	EXPECT_FALSE(bring::CanBeBroughtHome(80.0f, false, false));
}

// A field has food in it only when it has grown at all and food is left in it
TEST(CreatureBringHome, AFieldHasFoodWhenGrownAndNotEmpty)
{
	EXPECT_TRUE(bring::HasFoodInIt(1.0f, 25.0f));
	EXPECT_FALSE(bring::HasFoodInIt(0.0f, 25.0f));
	EXPECT_FALSE(bring::HasFoodInIt(1.0f, 0.0f));
	EXPECT_FALSE(bring::HasFoodInIt(1.0f, -0.0f));
}

// It stops within its height of home, but never further than 5 m
TEST(CreatureBringHome, StopsWithinFiveMetresOrItsHeight)
{
	EXPECT_FLOAT_EQ(bring::BringHomeWithin(3.0f), 3.0f);
	EXPECT_FLOAT_EQ(bring::BringHomeWithin(12.0f), 5.0f);
}

TEST(CreatureBringHome, BringHomePicksUpWalksHomeAndPutsDown)
{
	const auto agenda = bring::BringHome(7u, k_Home, 12.0f);
	ASSERT_EQ(agenda.size(), 3u);
	ExpectPickUp(agenda[0], 7u);
	ExpectWalkHome(agenda[1], k_Home, 5.0f);
	ExpectPutDown(agenda[2]);

	// With a full hand it brings home what it holds
	const auto holding = bring::BringHome(std::nullopt, k_Home, 12.0f);
	ASSERT_EQ(holding.size(), 2u);
	ExpectWalkHome(holding[0], k_Home, 5.0f);
}

TEST(CreatureBringHome, BringFoodHomeWalksWithinItsHeight)
{
	const auto agenda = bring::BringFoodHome(9u, k_Home, 12.0f);
	ASSERT_EQ(agenda.size(), 3u);
	ExpectPickUp(agenda[0], 9u);
	ExpectWalkHome(agenda[1], k_Home, 12.0f);
	ExpectPutDown(agenda[2]);
	EXPECT_EQ(bring::BringFoodHome(std::nullopt, k_Home, 12.0f).size(), 2u);
}

TEST(CreatureBringHome, ALivingThingIsStoppedForGoodOnceTakenAsFoodOrPutDownAtHome)
{
	// Living food is set dying right after it is picked up, before the walk home
	const auto food = bring::BringFoodHome(9u, k_Home, 12.0f, true);
	ASSERT_EQ(food.size(), 4u);
	ExpectPickUp(food[0], 9u);
	EXPECT_EQ(food[1].kind, Step::Kind::RenderImmobile);
	EXPECT_EQ(food[1].object, 9u);
	ExpectWalkHome(food[2], k_Home, 12.0f);
	// Holding food already, nothing is picked up and nothing stopped
	EXPECT_EQ(bring::BringFoodHome(std::nullopt, k_Home, 12.0f, true).size(), 2u);
	// A living thing brought home is set dying once put down, whether it was picked up or held
	const auto home = bring::BringHome(7u, k_Home, 12.0f, 7u);
	ASSERT_EQ(home.size(), 4u);
	ExpectPutDown(home[2]);
	EXPECT_EQ(home[3].kind, Step::Kind::RenderImmobile);
	EXPECT_EQ(home[3].object, 7u);
	EXPECT_EQ(bring::BringHome(std::nullopt, k_Home, 12.0f, 7u).back().kind, Step::Kind::RenderImmobile);
}

TEST(CreatureBringHome, StoppingALivingThingWaitsWhileItFliesThenSetsItDying)
{
	IdleMind mind;
	Plan(mind, Activity::Planned, {{.kind = Step::Kind::RenderImmobile, .object = 5u}});
	Senses senses {.seconds = 0.1f, .turnsPerSecond = 10};
	senses.objectFlying = true;
	const auto never = [](uint32_t) { return 1u; };
	for (int turn = 0; turn < 3; ++turn)
	{
		const auto waiting = Think(mind, senses, never);
		EXPECT_FALSE(waiting.renderImmobile.has_value());
		EXPECT_EQ(mind.step, 0u);
	}
	senses.objectFlying = false;
	const auto landed = Think(mind, senses, never);
	EXPECT_EQ(landed.renderImmobile, std::optional(5u));
	EXPECT_EQ(mind.step, 1u);
}

TEST(CreatureBringHome, TakeFoodFromFieldHomeTakesWheat)
{
	const auto agenda = bring::TakeFoodFromFieldHome(bring::Field {.field = 4u, .point = {10.0f, 20.0f}}, k_Home, 12.0f);
	ASSERT_EQ(agenda.size(), 6u);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(agenda[0].movement.point, glm::vec2(10.0f, 20.0f));
	EXPECT_FLOAT_EQ(agenda[0].movement.maxDistance, 12.0f);
	EXPECT_FALSE(agenda[0].gaze.has_value());
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[1].movement.object, 4u);
	EXPECT_FLOAT_EQ(agenda[1].seconds, creature_eating::k_FaceSourceSeconds);
	EXPECT_EQ(agenda[2].kind, Step::Kind::ClearObjectToActOn);
	EXPECT_EQ(agenda[3].order.kind, ObjectOrder::Kind::PickUpPortion);
	EXPECT_EQ(agenda[3].order.portion, PotInfo::WheatInHand);
	EXPECT_EQ(agenda[3].order.object, 4u);
	ExpectWalkHome(agenda[4], k_Home, 12.0f);
	ExpectPutDown(agenda[5]);

	// Holding food, it takes no wheat and walks home at once
	EXPECT_EQ(bring::TakeFoodFromFieldHome(std::nullopt, k_Home, 12.0f).size(), 2u);
}

// Taking fish home, as the game's builder: unless it holds food it can eat, to the shoal looking where it goes and the
// food brought out of the sea into its hand; then home to within its height, looking where it goes, and the food put
// down there, the main step (docs/wiki/creature/plans-and-needs.md, "Fish taken home")
TEST(CreatureBringHome, TakeFishHomeFishesAtTheShoalThenPutsTheFoodDownAtHome)
{
	const auto agenda =
	    bring::TakeFishHome(creature_town_help::FishingTrip {.point = {300.0f, 400.0f}, .within = 15.0f}, k_Home, 12.0f);
	ASSERT_EQ(agenda.size(), 5u);
	ExpectWalkHome(agenda[0], {300.0f, 400.0f}, 15.0f);
	EXPECT_EQ(agenda[1].kind, Step::Kind::Object);
	EXPECT_EQ(agenda[1].order.kind, ObjectOrder::Kind::FishFromSea);
	EXPECT_FALSE(agenda[1].main);
	EXPECT_EQ(agenda[2].order.kind, ObjectOrder::Kind::PickUpMade);
	EXPECT_FALSE(agenda[2].main);
	ExpectWalkHome(agenda[3], k_Home, 12.0f);
	EXPECT_FALSE(agenda[3].main);
	ExpectPutDown(agenda[4]);
	EXPECT_TRUE(agenda[4].main);

	// Holding food it can eat, it walks home with it at once
	const auto holding = bring::TakeFishHome(std::nullopt, k_Home, 12.0f);
	ASSERT_EQ(holding.size(), 2u);
	ExpectWalkHome(holding[0], k_Home, 12.0f);
	ExpectPutDown(holding[1]);
	EXPECT_TRUE(holding[1].main);
}

// It is chosen only with a fish farm near; with no shoal to fish at and nothing it can eat in its hand, or with no home,
// no agenda is made
TEST(CreatureBringHome, TakingFishHomeNeedsAFishFarmAndAHome)
{
	const auto& takeFish = ActionNamed("TakeFishHome");
	plan_actions::Situation situation;
	situation.height = 12.0f;
	EXPECT_FALSE(plan_actions::Possible(takeFish, situation));
	situation.fishFarmNearby = true;
	EXPECT_TRUE(plan_actions::Possible(takeFish, situation));

	situation.fishing = plan_actions::Situation::Fishing {.point = {300.0f, 400.0f}, .arriveWithin = 15.0f};
	EXPECT_FALSE(plan_actions::Agenda(takeFish, std::nullopt, {}, situation, First).has_value());
	situation.home = k_Home;
	const auto agenda = plan_actions::Agenda(takeFish, std::nullopt, {}, situation, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 5u);
	EXPECT_EQ(agenda->at(0).movement.point, glm::vec2(300.0f, 400.0f));
	EXPECT_FLOAT_EQ(agenda->at(0).movement.maxDistance, 15.0f);
	ExpectWalkHome(agenda->at(3), k_Home, 12.0f);

	situation.fishing.reset();
	EXPECT_FALSE(plan_actions::Agenda(takeFish, std::nullopt, {}, situation, First).has_value());
	situation.holdingEatable = true;
	EXPECT_EQ(plan_actions::Agenda(takeFish, std::nullopt, {}, situation, First)->size(), 2u);
}

// The planner makes no agenda without a home, and passes the field and the hand to the agendas
TEST(CreatureBringHome, PlanActionsNeedAHome)
{
	plan_actions::Situation situation;
	situation.height = 12.0f;
	const auto& takeWheat = ActionNamed("TakeFoodFromFieldToHome");
	EXPECT_FALSE(plan_actions::Agenda(takeWheat, 4u, {10.0f, 20.0f}, situation, First).has_value());
	situation.home = k_Home;
	const auto agenda = plan_actions::Agenda(takeWheat, 4u, {10.0f, 20.0f}, situation, First);
	ASSERT_TRUE(agenda.has_value());
	EXPECT_EQ(agenda->size(), 6u);
	situation.holdingEatable = true;
	EXPECT_EQ(plan_actions::Agenda(takeWheat, 4u, {10.0f, 20.0f}, situation, First)->size(), 2u);

	const auto& bringHome = ActionNamed("BringHome");
	situation.handFull = true;
	EXPECT_EQ(plan_actions::Agenda(bringHome, 7u, {}, situation, First)->size(), 2u);
	situation.handFull = false;
	EXPECT_EQ(plan_actions::Agenda(bringHome, 7u, {}, situation, First)->size(), 3u);
}
