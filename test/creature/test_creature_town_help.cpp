/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <algorithm>
#include <limits>
#include <string_view>

#include <gtest/gtest.h>

#include "Creature/CreatureIdleMind.h"
#include "Creature/CreaturePlanActions.h"
#include "Creature/CreatureTownHelp.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace plan_actions = openblack::creature_plan_actions;
namespace help = openblack::creature_town_help;

namespace
{
uint32_t First(uint32_t /*range*/)
{
	return 0;
}
uint32_t Last(uint32_t range)
{
	return range - 1;
}

const plan_actions::Executor& ActionNamed(std::string_view name)
{
	const auto* action = plan_actions::For(name);
	EXPECT_NE(action, nullptr) << name;
	static const plan_actions::Executor k_None {};
	return action != nullptr ? *action : k_None;
}
} // namespace

// Every town help action of the game's table has an agenda, on the thing that the game's table names
TEST(CreatureTownHelp, TheActionsActOnTheirThings)
{
	using plan_actions::Target;
	EXPECT_EQ(ActionNamed("GiveFoodFromFieldToStoragePit").use, Target::FieldWithFood);
	EXPECT_EQ(ActionNamed("GiveMagicFoodToStoragePit").use, Target::FoodPile);
	EXPECT_EQ(ActionNamed("DropCowInStoragePit").use, Target::Cow);
	EXPECT_EQ(ActionNamed("DropCowInStoragePit").target, Target::BuiltStoragePit);
	EXPECT_EQ(ActionNamed("PutFoodFromFieldByWorshipSite").target, Target::WorshipSite);
	EXPECT_EQ(ActionNamed("PutFishByWorshipSite").target, Target::WorshipSite);
	EXPECT_EQ(ActionNamed("BringVillagersToWorshipSite").use, Target::VillagerNotWorshipping);
	EXPECT_EQ(ActionNamed("MakeBreederDisciple").target, Target::BreederVillager);
	EXPECT_EQ(ActionNamed("TakeVillagerHomeToSleep").target, Target::VillagerFarFromHome);
	EXPECT_EQ(ActionNamed("RaiseTotemPole").target, Target::PlayerTotem);
	EXPECT_EQ(ActionNamed("LowerTotemPole").target, Target::PlayerTotem);
	// Fruit and magic wood for the store, frightening and kissing villagers: no table lists them, never chosen
	for (const auto* never :
	     {"GiveFruitFromTreeToStoragePit", "GiveMagicWoodToStoragePit", "PlayfullyFrightenVillagers", "PlayfullyKissVillager"})
	{
		EXPECT_EQ(plan_actions::For(never), nullptr) << never;
	}
}

// Food from a field: it walks to within one and a half times its height of the field, faces it, takes a handful of
// wheat, goes to where it can throw into the store, faces the store (where the action counts as done) and throws
TEST(CreatureTownHelp, FieldFoodGoesToTheStore)
{
	const auto agenda = plan_actions::Agenda(ActionNamed("GiveFoodFromFieldToStoragePit"), 5, {0.0f, 0.0f},
	                                         {.instrument = 9, .height = 10.0f, .instrumentPoint = {30.0f, 40.0f}}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 8u);
	EXPECT_EQ((*agenda)[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ((*agenda)[0].movement.point, glm::vec2(30.0f, 40.0f));
	EXPECT_FLOAT_EQ((*agenda)[0].movement.maxDistance, 15.0f);
	EXPECT_EQ((*agenda)[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ((*agenda)[1].movement.object, 9u);
	EXPECT_EQ((*agenda)[2].order.kind, ObjectOrder::Kind::PickUpPortion);
	EXPECT_EQ((*agenda)[2].order.portion, PotInfo::WheatInHand);
	EXPECT_EQ((*agenda)[2].order.object, 9u);
	EXPECT_EQ((*agenda)[3].movement.kind, Movement::Kind::ToThrowPosition);
	EXPECT_EQ((*agenda)[3].face, creature_face::Cue::Compassion);
	EXPECT_EQ((*agenda)[4].effect, Effect::None);
	// counted done as its own step, as the game does, then it lets go of the field it used
	EXPECT_EQ((*agenda)[5].kind, Step::Kind::Apply);
	EXPECT_EQ((*agenda)[5].effect, Effect::Completed);
	EXPECT_EQ((*agenda)[6].kind, Step::Kind::ClearObjectToUse);
	EXPECT_EQ((*agenda)[7].order.kind, ObjectOrder::Kind::ThrowInStore);
	// The throw in is the main step, as the game adds it
	EXPECT_TRUE((*agenda)[7].main);
	EXPECT_EQ(std::ranges::count_if(*agenda, &Step::main), 1);
	EXPECT_EQ((*agenda)[7].order.object, 5u);
}

// Holding food it can eat already, it takes no handful; without a field to use and nothing to give, there is no agenda
TEST(CreatureTownHelp, FoodInTheHandIsGivenAsItIs)
{
	const auto& action = ActionNamed("GiveFoodFromFieldToStoragePit");
	const auto holding = plan_actions::Agenda(action, 5, {0.0f, 0.0f}, {.height = 10.0f, .holdingEatable = true}, First);
	ASSERT_TRUE(holding.has_value());
	EXPECT_EQ(holding->size(), 5u);
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {0.0f, 0.0f}, {.height = 10.0f}, First).has_value());
}

// Fish for the store: unless it holds food it can eat, it walks to the fish farm's shoal and brings food out of the
// sea, then throws it in the store as the field food, the turn to the store pulling no face; with no farm and nothing
// to give, there is no agenda, and the action is one to choose only with a farm near
TEST(CreatureTownHelp, FishFromTheSeaGoesToTheStore)
{
	const auto& action = ActionNamed("GiveFishToStoragePit");
	const plan_actions::Situation situation {
	    .height = 10.0f, .fishFarmNearby = true, .fishing = plan_actions::Situation::Fishing {{30.0f, 40.0f}, 15.0f}};
	const auto agenda = plan_actions::Agenda(action, 5, {0.0f, 0.0f}, situation, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 8u);
	EXPECT_EQ((*agenda)[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ((*agenda)[0].movement.point, glm::vec2(30.0f, 40.0f));
	EXPECT_FLOAT_EQ((*agenda)[0].movement.maxDistance, 15.0f);
	EXPECT_EQ((*agenda)[1].order.kind, ObjectOrder::Kind::FishFromSea);
	EXPECT_EQ((*agenda)[2].order.kind, ObjectOrder::Kind::PickUpMade);
	EXPECT_EQ((*agenda)[3].movement.kind, Movement::Kind::ToThrowPosition);
	EXPECT_EQ((*agenda)[3].movement.object, 5u);
	EXPECT_FLOAT_EQ((*agenda)[3].movement.maxDistance, 10.0f);
	EXPECT_EQ((*agenda)[3].face, creature_face::Cue::Compassion);
	EXPECT_EQ((*agenda)[4].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ((*agenda)[4].face, creature_face::Cue::None);
	EXPECT_EQ((*agenda)[4].effect, Effect::None);
	EXPECT_EQ((*agenda)[5].effect, Effect::Completed);
	EXPECT_EQ((*agenda)[6].kind, Step::Kind::ClearObjectToUse);
	EXPECT_EQ((*agenda)[7].order.kind, ObjectOrder::Kind::ThrowInStore);
	EXPECT_EQ((*agenda)[7].order.object, 5u);
	EXPECT_TRUE((*agenda)[7].main);
	EXPECT_EQ(std::ranges::count_if(*agenda, &Step::main), 1);
	const auto holding =
	    plan_actions::Agenda(action, 5, {0.0f, 0.0f}, {.height = 10.0f, .fishFarmNearby = true, .holdingEatable = true}, First);
	ASSERT_TRUE(holding.has_value());
	EXPECT_EQ(holding->size(), 5u);
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {0.0f, 0.0f}, {.height = 10.0f, .fishFarmNearby = true}, First).has_value());
	EXPECT_TRUE(plan_actions::Possible(action, situation));
	EXPECT_FALSE(plan_actions::Possible(action, {.height = 10.0f}));
}

// Magic food is taken from within a fifth more than both radii
TEST(CreatureTownHelp, MagicFoodIsTakenFromNear)
{
	const plan_actions::Situation situation {.instrument = 9, .radius = 4.0f, .height = 10.0f, .instrumentRadius = 6.0f};
	const auto food = plan_actions::Agenda(ActionNamed("GiveMagicFoodToStoragePit"), 5, {}, situation, First);
	ASSERT_TRUE(food.has_value());
	EXPECT_FLOAT_EQ((*food)[0].movement.maxDistance, 12.0f);
	EXPECT_EQ((*food)[2].order.portion, PotInfo::WheatInHand);
}

// Food by a worship site: the plan lets go of what it acts on before it takes the handful; it puts the food down where
// the site keeps its food
TEST(CreatureTownHelp, FieldFoodIsPutByTheWorshipSite)
{
	const auto& action = ActionNamed("PutFoodFromFieldByWorshipSite");
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f}, First).has_value());
	const auto agenda =
	    plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f, .siteFood = glm::vec2 {7.0f, 8.0f}}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 6u);
	EXPECT_EQ((*agenda)[2].kind, Step::Kind::ClearObjectToActOn);
	EXPECT_EQ((*agenda)[3].order.kind, ObjectOrder::Kind::PickUpPortion);
	EXPECT_EQ((*agenda)[4].movement.point, glm::vec2(7.0f, 8.0f));
	EXPECT_FLOAT_EQ((*agenda)[4].movement.maxDistance, 10.0f);
	ASSERT_TRUE((*agenda)[4].gaze.has_value());
	EXPECT_TRUE((*agenda)[4].gaze->goingTowards);
	EXPECT_EQ((*agenda)[5].order.kind, ObjectOrder::Kind::PutDown);
	EXPECT_EQ((*agenda)[5].effect, Effect::Completed);
}

// Fish by a worship site: unless it holds food it can eat, it walks to the fish farm's shoal and brings food out of the
// sea, as for a store; then it walks to within its height of where the site stands, looking where it goes, and puts the
// food down there (done there). With no farm and nothing to put down, or no site, there is no agenda, and the action is
// one to try only with a farm near
TEST(CreatureTownHelp, FishFromTheSeaIsPutByTheWorshipSite)
{
	const auto& action = ActionNamed("PutFishByWorshipSite");
	const plan_actions::Situation situation {.height = 10.0f,
	                                         .fishFarmNearby = true,
	                                         .fishing = plan_actions::Situation::Fishing {{30.0f, 40.0f}, 15.0f},
	                                         .sitePlace = glm::vec2 {7.0f, 8.0f}};
	const auto agenda = plan_actions::Agenda(action, 5, {}, situation, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 5u);
	EXPECT_EQ((*agenda)[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ((*agenda)[0].movement.point, glm::vec2(30.0f, 40.0f));
	EXPECT_FLOAT_EQ((*agenda)[0].movement.maxDistance, 15.0f);
	EXPECT_EQ((*agenda)[1].order.kind, ObjectOrder::Kind::FishFromSea);
	EXPECT_EQ((*agenda)[2].order.kind, ObjectOrder::Kind::PickUpMade);
	EXPECT_EQ((*agenda)[3].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ((*agenda)[3].movement.point, glm::vec2(7.0f, 8.0f));
	EXPECT_FLOAT_EQ((*agenda)[3].movement.maxDistance, 10.0f);
	ASSERT_TRUE((*agenda)[3].gaze.has_value());
	EXPECT_TRUE((*agenda)[3].gaze->goingTowards);
	EXPECT_EQ((*agenda)[4].order.kind, ObjectOrder::Kind::PutDown);
	EXPECT_EQ((*agenda)[4].effect, Effect::Completed);
	auto holding = situation;
	holding.fishing.reset();
	holding.holdingEatable = true;
	const auto given = plan_actions::Agenda(action, 5, {}, holding, First);
	ASSERT_TRUE(given.has_value());
	EXPECT_EQ(given->size(), 2u);
	auto noFish = situation;
	noFish.fishing.reset();
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, noFish, First).has_value());
	auto noSite = holding;
	noSite.sitePlace.reset();
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, noSite, First).has_value());
	EXPECT_TRUE(plan_actions::Possible(action, situation));
	EXPECT_FALSE(plan_actions::Possible(action, {.height = 10.0f}));
}

// A cow: picked up unless held, the store faced, the throw place reached keeping the creature's height off the store
// (done there) and the cow thrown in
TEST(CreatureTownHelp, ACowIsDroppedInTheStore)
{
	const auto& action = ActionNamed("DropCowInStoragePit");
	const auto agenda = plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 5u);
	EXPECT_EQ((*agenda)[0].order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ((*agenda)[0].order.object, 9u);
	EXPECT_EQ((*agenda)[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ((*agenda)[2].movement.kind, Movement::Kind::ToThrowPosition);
	EXPECT_EQ((*agenda)[2].movement.object, 5u);
	EXPECT_FLOAT_EQ((*agenda)[2].movement.maxDistance, 10.0f);
	EXPECT_EQ((*agenda)[2].effect, Effect::Completed);
	EXPECT_EQ((*agenda)[3].kind, Step::Kind::ClearObjectToUse);
	EXPECT_EQ((*agenda)[4].order.kind, ObjectOrder::Kind::ThrowInStore);
	EXPECT_TRUE((*agenda)[4].main);
	const auto held = plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f, .holdingCow = true}, First);
	ASSERT_TRUE(held.has_value());
	EXPECT_EQ(held->size(), 4u);
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, {.height = 10.0f, .holdingCow = true}, First).has_value());
	EXPECT_TRUE(help::IsCowKind(AnimalInfo::Zebra));
	EXPECT_TRUE(help::IsCowKind(AnimalInfo::PuzzleCow));
	EXPECT_FALSE(help::IsCowKind(AnimalInfo::Lion));
}

// A breeder: picked up, stroked (done there), made a breeder and put down
TEST(CreatureTownHelp, AVillagerIsMadeABreeder)
{
	const auto agenda = plan_actions::Agenda(ActionNamed("MakeBreederDisciple"), 5, {}, {.height = 10.0f}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 4u);
	EXPECT_EQ((*agenda)[1].order.kind, ObjectOrder::Kind::Keep);
	EXPECT_EQ((*agenda)[1].order.animation, 100u);
	EXPECT_EQ((*agenda)[1].effect, Effect::Completed);
	EXPECT_EQ((*agenda)[2].kind, Step::Kind::MakeDisciple);
	EXPECT_EQ((*agenda)[2].object, 5u);
	EXPECT_EQ((*agenda)[3].order.kind, ObjectOrder::Kind::PutDown);
	EXPECT_TRUE(help::CanMakeBreeder({.available = true, .hasTown = true, .townBreeders = 2}));
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = true, .townBreeders = 3}));
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = true, .disciple = true}));
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = true, .football = true}));
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = false}));
	EXPECT_FALSE(help::CanMakeBreeder({.available = false, .hasTown = true}));
	// never a skeleton
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = true, .skeleton = true}));
	// a creature that thinks badly of making breeders makes one only while it copies its player; no opinion at all
	// counts as a bad one
	EXPECT_FALSE(help::CanMakeBreeder({.available = true, .hasTown = true, .opinion = -0.1f}));
	EXPECT_TRUE(help::CanMakeBreeder({.available = true, .hasTown = true, .opinion = -0.1f, .mimicking = true}));
	EXPECT_FALSE(
	    help::CanMakeBreeder({.available = true, .hasTown = true, .opinion = std::numeric_limits<float>::quiet_NaN()}));
	EXPECT_TRUE(help::CanMakeBreeder({.available = true, .hasTown = true, .opinion = 0.0f}));
	// copying its player does not make up for the villager's side
	EXPECT_FALSE(help::CanMakeBreeder({.available = false, .hasTown = true, .opinion = 0.5f, .mimicking = true}));
}

// The breeder step makes the villager a breeder as it starts, and is done at once
TEST(CreatureTownHelp, TheBreederStepNamesTheVillagerAtOnce)
{
	IdleMind mind;
	mind.agenda = {{.kind = Step::Kind::MakeDisciple, .object = 7u}};
	const auto commands = Think(mind, {.seconds = 0.1f}, First);
	ASSERT_TRUE(commands.makeDisciple.has_value());
	EXPECT_EQ(*commands.makeDisciple, 7u);
	EXPECT_EQ(mind.step, 1u);
}

// A villager far from home is carried to two metres from its home and put down
TEST(CreatureTownHelp, AVillagerIsTakenHome)
{
	const auto& action = ActionNamed("TakeVillagerHomeToSleep");
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, {.height = 10.0f}, First).has_value());
	const auto agenda = plan_actions::Agenda(action, 5, {}, {.height = 10.0f, .villagerHome = 6u}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 4u);
	EXPECT_EQ((*agenda)[0].order.kind, ObjectOrder::Kind::PickUp);
	EXPECT_EQ((*agenda)[0].order.object, 5u);
	EXPECT_EQ((*agenda)[1].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_EQ((*agenda)[1].movement.object, 6u);
	EXPECT_FLOAT_EQ((*agenda)[1].movement.maxDistance, 2.0f);
	EXPECT_EQ((*agenda)[3].order.kind, ObjectOrder::Kind::PutDown);
	EXPECT_FALSE(help::FarFromHome(40.0f));
	EXPECT_TRUE(help::FarFromHome(40.5f));
}

// A villager is brought to a worship site: picked up unless held, the site faced, gone right up to, and put down
TEST(CreatureTownHelp, AVillagerIsBroughtToTheWorshipSite)
{
	const auto& action = ActionNamed("BringVillagersToWorshipSite");
	EXPECT_FALSE(plan_actions::Agenda(action, 5, {}, {.height = 10.0f}, First).has_value());
	const auto agenda = plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f}, First);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 4u);
	EXPECT_EQ((*agenda)[0].order.object, 9u);
	EXPECT_EQ((*agenda)[2].movement.kind, Movement::Kind::GoNearObject);
	EXPECT_FLOAT_EQ((*agenda)[2].movement.maxDistance, 0.0f);
	EXPECT_EQ((*agenda)[3].face, creature_face::Cue::Compassion);
	const auto held = plan_actions::Agenda(action, 5, {}, {.instrument = 9, .height = 10.0f, .holdingVillager = true}, First);
	ASSERT_TRUE(held.has_value());
	EXPECT_EQ(held->size(), 3u);
}

// A creature moves a totem only as its player's hand could: the totem has a town, the creature's player's hand watches it
// and could take hold of the totem
TEST(CreatureTownHelp, ATotemIsMovedOnlyAsItsPlayersHandCould)
{
	EXPECT_TRUE(help::MayMoveTotem({.hasTown = true, .watched = true, .mayGrip = true}));
	EXPECT_FALSE(help::MayMoveTotem({.hasTown = false, .watched = true, .mayGrip = true}));
	EXPECT_FALSE(help::MayMoveTotem({.hasTown = true, .watched = false, .mayGrip = true}));
	EXPECT_FALSE(help::MayMoveTotem({.hasTown = true, .watched = true, .mayGrip = false}));
}

// The totem moves by a fiftieth each turn, and to the end once less than that is left
TEST(CreatureTownHelp, ATotemMovesByAStepEachTurn)
{
	EXPECT_FLOAT_EQ(help::MoveTotemTurn(0.5f, true).share, 0.52f);
	EXPECT_FALSE(help::MoveTotemTurn(0.5f, true).done);
	EXPECT_FLOAT_EQ(help::MoveTotemTurn(0.99f, true).share, 1.0f);
	EXPECT_TRUE(help::MoveTotemTurn(0.99f, true).done);
	EXPECT_FLOAT_EQ(help::MoveTotemTurn(0.5f, false).share, 0.48f);
	EXPECT_TRUE(help::MoveTotemTurn(0.01f, false).done);
	EXPECT_FLOAT_EQ(help::MoveTotemTurn(0.01f, false).share, 0.0f);
}

// The totem step waits a turn, then moves the totem each turn until the end; with no town to worship, it gives up
TEST(CreatureTownHelp, TheTotemStepMovesTheTownShare)
{
	IdleMind mind;
	mind.agenda = help::MoveTotem(4, true);
	ASSERT_EQ(mind.agenda.size(), 4u);
	EXPECT_FLOAT_EQ(mind.agenda[0].movement.maxDistance, 12.0f);
	EXPECT_EQ(mind.agenda[2].animation, 52u);
	mind.step = 3;
	Senses senses {.seconds = 0.1f, .totemShare = 0.97f};
	auto commands = Think(mind, senses, First);
	EXPECT_FALSE(commands.totem.has_value());
	commands = Think(mind, senses, First);
	ASSERT_TRUE(commands.totem.has_value());
	EXPECT_EQ(commands.totem->totem, 4u);
	EXPECT_FLOAT_EQ(commands.totem->share, 0.99f);
	EXPECT_EQ(mind.step, 3u);
	senses.totemShare = 0.99f;
	commands = Think(mind, senses, First);
	ASSERT_TRUE(commands.totem.has_value());
	EXPECT_FLOAT_EQ(commands.totem->share, 1.0f);
	EXPECT_EQ(commands.effect, Effect::Completed);
	EXPECT_EQ(mind.step, 4u);

	IdleMind gone;
	gone.agenda = help::MoveTotem(4, false);
	gone.step = 3;
	senses.totemShare.reset();
	static_cast<void>(Think(gone, senses, First));
	static_cast<void>(Think(gone, senses, First));
	EXPECT_EQ(gone.step, gone.agenda.size());
	EXPECT_TRUE(gone.gaveUp);
}

// Playing with a villager points for five seconds between two faces
TEST(CreatureTownHelp, PlayingWithVillagers)
{
	const auto play = help::PlayWithVillager(3, 10.0f, Last);
	ASSERT_EQ(play.size(), 6u);
	EXPECT_EQ(play[2].animation, 67u);
	EXPECT_EQ(play[3].kind, Step::Kind::Face);
	EXPECT_EQ(play[3].animation, 25u);
	EXPECT_EQ(play[4].order.kind, ObjectOrder::Kind::PointAt);
	EXPECT_EQ(play[4].order.object, 3u);
	ASSERT_TRUE(play[4].order.seconds.has_value());
	EXPECT_FLOAT_EQ(*play[4].order.seconds, 5.0f);
	EXPECT_EQ(play[4].effect, Effect::Completed);
	EXPECT_EQ(play[4].face, creature_face::Cue::Smile);
	EXPECT_EQ(help::PlayWithVillager(3, 10.0f, First).size(), 5u);
}

// A face step pulls its face for the step's seconds and is done at once; a kiss is ordered once its body is free, of the
// step's creature or of the air without one, and is done when the body is free again
TEST(CreatureTownHelp, AFaceIsPulledAndAKissPlays)
{
	IdleMind mind;
	mind.agenda = {{.kind = Step::Kind::Face, .seconds = 5.0f, .animation = 25}};
	const auto face = Think(mind, {.seconds = 0.1f}, First);
	ASSERT_TRUE(face.face.has_value());
	EXPECT_FLOAT_EQ(face.face->milliseconds, 5000.0f);
	EXPECT_EQ(mind.step, 1u);

	IdleMind kissing;
	kissing.agenda = {{.kind = Step::Kind::Kiss}};
	const auto start = Think(kissing, {.seconds = 0.1f}, First);
	ASSERT_TRUE(start.kiss.has_value());
	EXPECT_FALSE(start.kiss->other.has_value());
	EXPECT_FALSE(start.playOnce.has_value());
	static_cast<void>(Think(kissing, {.seconds = 0.1f, .bodyBusy = true}, First));
	EXPECT_EQ(kissing.step, 0u);
	static_cast<void>(Think(kissing, {.seconds = 0.1f}, First));
	EXPECT_EQ(kissing.step, 1u);

	IdleMind kissingAnother;
	kissingAnother.agenda = {{.kind = Step::Kind::Kiss, .object = 7u}};
	const auto other = Think(kissingAnother, {.seconds = 0.1f}, First);
	ASSERT_TRUE(other.kiss.has_value());
	EXPECT_EQ(other.kiss->other, std::optional<uint32_t>(7u));
}
