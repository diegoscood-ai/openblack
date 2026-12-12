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

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "3D/MapCoords.h"
#include "Creature/CreatureActionAgendas.h"
#include "Creature/CreatureIdleMind.h"
#include "Creature/CreatureLocomotion.h"
#include "Creature/CreaturePlanActions.h"
#include "Creature/CreaturePlayerAgendas.h"
#include "Creature/CreaturePlayerAttention.h"

using namespace openblack;
using namespace openblack::creature_player_attention;
using creature_mind::ObjectOrder;
using creature_mind::Step;
namespace plan_actions = openblack::creature_plan_actions;

namespace
{
uint32_t AlwaysFirst(uint32_t /*range*/)
{
	return 0;
}

uint32_t NeverFirst(uint32_t range)
{
	return range - 1;
}

/// Gives the numbers of a list in turn, and records the ranges asked for
struct Scripted
{
	std::vector<uint32_t> values;
	std::vector<uint32_t> ranges;
	size_t next {0};
	uint32_t operator()(uint32_t range)
	{
		ranges.push_back(range);
		return values.at(next++);
	}
};

map_coords::MapCoords At(float x, float z)
{
	return {.x = map_coords::ToFixed(x), .z = map_coords::ToFixed(z)};
}
} // namespace

TEST(CreaturePlayerAttention, ItIsCrossOnlyBelowATenthUnderNothing)
{
	EXPECT_FALSE(IsCross(-0.1f));
	EXPECT_TRUE(IsCross(-0.1001f));
	EXPECT_FALSE(IsCross(0.5f));
}

// The hand is away when it is further than an eighth of the view width at the focus: tan(0.875) x the focus distance / 8
TEST(CreaturePlayerAttention, AwayFromTheHandIsAnEighthOfTheViewWidthAtTheFocus)
{
	const glm::vec3 origin {0.0f, 100.0f, 0.0f};
	const glm::vec3 focus {0.0f, 0.0f, 0.0f};
	const auto limit = static_cast<float>(std::tan(0.875) * 100.0 * 0.125);
	EXPECT_FALSE(AwayFromHand({1000.0f, 0.0f, 1000.0f}, {1000.0f + limit - 0.01f, 0.0f, 1000.0f}, origin, focus));
	EXPECT_TRUE(AwayFromHand({1000.0f, 0.0f, 1000.0f}, {1000.0f + limit + 0.01f, 0.0f, 1000.0f}, origin, focus));
	// The height of the hand does not count
	EXPECT_FALSE(AwayFromHand({1000.0f, 0.0f, 1000.0f}, {1000.0f, 500.0f, 1000.0f}, origin, focus));
}

// The view width as the original's own function gives it (tools/oracle): the distance to the focus adds its squares
// from z to x, and the tangent multiplies it unrounded. These are cases where adding from x, or a tangent and a multiply
// in double, gives an eighth of it one step or more away.
TEST(CreaturePlayerAttention, TheViewWidthAtTheFocusIsTheOriginals)
{
	struct Case
	{
		std::array<uint32_t, 3> origin;
		std::array<uint32_t, 3> focus;
		uint32_t width;
	};
	constexpr std::array<Case, 8> k_Cases {{
	    {{0xc522f44d, 0x4490addb, 0xc4cc9d26}, {0xc513c643, 0x44dc8f80, 0xc4df0a93}, 0x4448a480},
	    {{0x448294fc, 0x446b8fc9, 0x44dcd766}, {0x440bed92, 0x445a1928, 0x4512d569}, 0x4463e157},
	    {{0xc528326a, 0x44a8bfef, 0x4530dd59}, {0xc51442d6, 0x44982b8d, 0x45282538}, 0x43df0de9},
	    {{0xc1945db8, 0x4303196c, 0x4395e3e1}, {0xc427f123, 0x440f2026, 0x44845b42}, 0x44a3cee7},
	    {{0x45221766, 0x43c4c20f, 0x453538ec}, {0x44d88016, 0xc3a23e41, 0x45301b5f}, 0x44a84d47},
	    {{0x450c774c, 0x44a93781, 0xc46ff1e9}, {0x45158160, 0x44fe9ec6, 0xc4c301d2}, 0x4489d66e},
	    {{0xc4bbcc6a, 0x437f458f, 0xc506d26a}, {0xc493034d, 0xc33ea421, 0xc52aceba}, 0x446ee308},
	    {{0x4400476a, 0x42acb7f1, 0xc4d69ce2}, {0xc2803110, 0xc2720c8a, 0xc4a2dff8}, 0x44591f63},
	}};
	const auto point = [](const std::array<uint32_t, 3>& p) {
		return glm::vec3(std::bit_cast<float>(p[0]), std::bit_cast<float>(p[1]), std::bit_cast<float>(p[2]));
	};
	for (const auto& c : k_Cases)
	{
		EXPECT_EQ(std::bit_cast<uint32_t>(ViewWidthAtFocus(point(c.origin), point(c.focus))), c.width);
	}
}

// The speed follows six tenths of the way to the movement of the turn made a speed, so it stays more than 0 for many turns
TEST(CreaturePlayerAttention, TheHandSpeedFadesSlowlyAfterTheHandStops)
{
	HandSpeed speed;
	EXPECT_FALSE(IsHandMoving(speed));
	UpdateHandSpeed(speed, {1.0f, 0.0f, 0.0f}, 10.0f);
	EXPECT_FLOAT_EQ(speed.velocity.x, 6.0f);
	EXPECT_TRUE(IsHandMoving(speed));
	for (int turn = 0; turn < 50; ++turn)
	{
		UpdateHandSpeed(speed, glm::vec3(0.0f), 10.0f);
	}
	EXPECT_TRUE(IsHandMoving(speed));
	for (int turn = 0; turn < 500; ++turn)
	{
		UpdateHandSpeed(speed, glm::vec3(0.0f), 10.0f);
	}
	EXPECT_FALSE(IsHandMoving(speed));
}

// Moved one unit in a turn at ten turns a second, then still: the speed is 6, then 2.4, and so on, and the hand still
// moves while the speed is the smallest float there is, 115 still turns on, as the game's own update gives it
TEST(CreaturePlayerAttention, TheHandMovesWhileItsSpeedIsAnythingButNothing)
{
	HandSpeed speed;
	UpdateHandSpeed(speed, {1.0f, 0.0f, 0.0f}, 10.0f);
	EXPECT_EQ(std::bit_cast<uint32_t>(speed.velocity.x), 0x40C00000u);
	UpdateHandSpeed(speed, glm::vec3(0.0f), 10.0f);
	EXPECT_EQ(std::bit_cast<uint32_t>(speed.velocity.x), 0x40199999u);
	for (int turn = 2; turn <= 115; ++turn)
	{
		UpdateHandSpeed(speed, glm::vec3(0.0f), 10.0f);
	}
	EXPECT_EQ(std::bit_cast<uint32_t>(speed.velocity.x), 1u);
	EXPECT_TRUE(IsHandMoving(speed));
	UpdateHandSpeed(speed, glm::vec3(0.0f), 10.0f);
	EXPECT_FALSE(IsHandMoving(speed));
	// a speed whose square is too small for a float
	EXPECT_TRUE(IsHandMoving({.velocity = {0.0f, 0.0f, 1e-30f}}));
}

// The look at the hand watches where the hand last had a place: the corner of the land before it ever had one, then its
// point, kept while it has none. A creature watching it that way goes on watching and turns to that point
TEST(CreaturePlayerAttention, TheHandWatchKeepsTheHandsLastPointWhileTheHandHasNone)
{
	auto last = k_HandPointBeforeAny;
	EXPECT_EQ(last, glm::vec3(0.0f));
	EXPECT_EQ(LastHandPoint(std::nullopt, last), glm::vec3(0.0f));
	last = LastHandPoint(glm::vec3 {5.0f, 1.0f, 20.0f}, last);
	EXPECT_EQ(last, glm::vec3(5.0f, 1.0f, 20.0f));
	last = LastHandPoint(std::nullopt, last);
	EXPECT_EQ(last, glm::vec3(5.0f, 1.0f, 20.0f));
	last = LastHandPoint(glm::vec3 {-3.0f, 2.0f, 4.0f}, last);
	EXPECT_EQ(last, glm::vec3(-3.0f, 2.0f, 4.0f));

	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned, creature_mind::LookAtHand());
	creature_mind::Senses senses {.seconds = 0.1f, .turnsPerSecond = 10};
	senses.hasPlayer = true;
	senses.hand = glm::vec2(last.x, last.z);
	// facing away from the point
	senses.heading = creature_locomotion::HeadingOf(-*senses.hand);
	const auto commands = creature_mind::Think(mind, senses, AlwaysFirst);
	EXPECT_EQ(mind.step, 0u);
	ASSERT_TRUE(commands.move.has_value());
	EXPECT_EQ(commands.move->kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(commands.move->point, glm::vec2(-3.0f, 4.0f));
}

// The angles are compared straight: across the zero angle two near directions count as far apart, as in the game
TEST(CreaturePlayerAttention, TheDirectionIsCloseWithinASixthOfAHalfTurnNotRoundTheCircle)
{
	const auto creature = At(1000.0f, 1000.0f);
	// Along +x is the zero angle
	EXPECT_EQ(GameAngleOf({1.0f, 0.0f}), 0);
	EXPECT_EQ(GameAngleOf({0.0f, 1.0f}), 0x200);
	EXPECT_TRUE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 0));
	EXPECT_TRUE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 340));
	EXPECT_FALSE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 341));
	// Just below the zero angle the point is a few steps round, but counts as far
	EXPECT_FALSE(IsDirectionClose(creature, At(1100.0f, 999.0f), 10));
	// In the creature's own map cell it is close whatever the angle
	EXPECT_TRUE(IsDirectionClose(At(1001.0f, 1001.0f), At(1002.0f, 1003.0f), 1024));
}

// Cut into two parts, as a script's 180 degrees cuts it, the direction is close within half a turn either way, still
// compared straight
TEST(CreaturePlayerAttention, TheDirectionIsCloseWithinAWholeTurnCutIntoTheGivenParts)
{
	const auto creature = At(1000.0f, 1000.0f);
	EXPECT_TRUE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 1023, 2));
	EXPECT_FALSE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 1024, 2));
	// Six parts is the test without parts
	EXPECT_EQ(IsDirectionClose(creature, At(1100.0f, 1000.0f), 341, 6), IsDirectionClose(creature, At(1100.0f, 1000.0f), 341));
	EXPECT_TRUE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 340, 6));
	// One part: anything but a whole turn apart; more parts than the turn has steps: only the own cell
	EXPECT_TRUE(IsDirectionClose(creature, At(1100.0f, 999.0f), 0, 1));
	EXPECT_FALSE(IsDirectionClose(creature, At(1100.0f, 1000.0f), 0, 4096));
	EXPECT_TRUE(IsDirectionClose(At(1001.0f, 1001.0f), At(1002.0f, 1003.0f), 1024, 4096));
}

TEST(CreaturePlayerAttention, FollowingTheHandLastsThirtySecondsAndStopsFourPastTheRadius)
{
	EXPECT_EQ(FollowHandTurns(10), 300u);
	EXPECT_FLOAT_EQ(FollowHandReach(6.0f), 10.0f);
}

TEST(CreaturePlayerAttention, AFollowHandTurnWalksUntilNearThenIsDone)
{
	uint32_t turns = 3;
	FollowHandView view {.hasPlayer = true, .handInMap = true, .distance = 50.0f, .reach = 10.0f};
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::WalkToHand);
	EXPECT_EQ(turns, 2u);
	// While the body plays an action it walks again only when the hand is not ahead
	view.bodyPlaying = true;
	view.directionClose = true;
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::Continue);
	view.directionClose = false;
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::WalkToHand);
	EXPECT_EQ(turns, 0u);
	// With the turns used up it is done
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::Done);
	turns = 5;
	view.bodyPlaying = false;
	view.distance = 9.9f;
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::Done);
	view.handInMap = false;
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::Fail);
	view.hasPlayer = false;
	EXPECT_EQ(FollowHandTurn(view, turns), FollowHandAction::Done);
}

TEST(CreaturePlayerAttention, WatchingThePlayerTurnsToTheHandWhenItMovedMuchElseToTheCamera)
{
	WatchPlayerView view {.waitingForOrders = true, .hasPlayer = true, .handMovement = 31.0f};
	view.hand = WatchPlayerView::Target {.point = {1.0f, 2.0f}, .distance = 5.0f, .turn = 2.0f};
	view.camera = WatchPlayerView::Target {.point = {3.0f, 4.0f}, .distance = 50.0f, .turn = -2.0f};
	auto action = WatchPlayerTurn(view);
	ASSERT_TRUE(action.turnTo.has_value());
	EXPECT_EQ(*action.turnTo, glm::vec2(1.0f, 2.0f));
	view.handMovement = 30.0f;
	action = WatchPlayerTurn(view);
	ASSERT_TRUE(action.turnTo.has_value());
	EXPECT_EQ(*action.turnTo, glm::vec2(3.0f, 4.0f));
	// Within a quarter turn it does not turn
	view.camera->turn = 1.5f;
	EXPECT_FALSE(WatchPlayerTurn(view).turnTo.has_value());
	EXPECT_FALSE(WatchPlayerTurn(view).done);
	// Done once it waits for orders no more
	view.waitingForOrders = false;
	EXPECT_TRUE(WatchPlayerTurn(view).done);
}

TEST(CreaturePlayerAgendas, GoingToTheHandFollowsItThenIsHappyOneTimeInTwo)
{
	const auto happy = GoToHand(AlwaysFirst);
	ASSERT_EQ(happy.size(), 2u);
	EXPECT_EQ(happy[0].kind, Step::Kind::FollowHand);
	EXPECT_TRUE(happy[0].gaze->hand);
	EXPECT_EQ(happy[1].animation, k_HappyAnimation);
	EXPECT_EQ(GoToHand(NeverFirst).size(), 1u);
}

TEST(CreaturePlayerAgendas, PointingAtTheHandTurnsToTheCameraThenPointsWhereTheHandIs)
{
	const auto agenda = PointAtHand({5.0f, 6.0f}, {1.0f, 2.0f, 3.0f});
	ASSERT_EQ(agenda.size(), 2u);
	EXPECT_EQ(agenda[0].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_TRUE(agenda[0].gaze->camera);
	EXPECT_EQ(agenda[1].order.kind, ObjectOrder::Kind::PointAt);
	EXPECT_EQ(agenda[1].order.point, glm::vec2(1.0f, 3.0f));
	EXPECT_EQ(agenda[1].order.pointHeight, 2.0f);
	EXPECT_EQ(agenda[1].face, creature_face::Cue::Amazed);
}

TEST(CreaturePlayerAgendas, HowNiceItThinksThePlayerIsIsAWaveOrTheSadClip)
{
	EXPECT_EQ(ShowHowNice({}, 0.1f)[1].animation, k_FriendlyWaveAnimation);
	EXPECT_EQ(ShowHowNice({}, 0.0f)[1].animation, k_SadAnimation);
	EXPECT_EQ(PrayToPlayer({})[1].animation, k_PrayAnimation);
}

TEST(CreaturePlayerAgendas, BeingCrossFollowsTheCameraThenMakesARudeSignOrTaunts)
{
	const auto rude = BeCrossWithPlayer({}, 10.0f, NeverFirst);
	ASSERT_EQ(rude.size(), 3u);
	EXPECT_EQ(rude[0].kind, Step::Kind::FollowCamera);
	EXPECT_EQ(rude[2].animation, k_RudeSignAnimation);
	EXPECT_EQ(BeCrossWithPlayer({}, 10.0f, AlwaysFirst)[2].animation, k_TauntAnimation);
	EXPECT_EQ(FollowPlayer({}, 10.0f)[2].animation, k_LookAtMeAnimation);
	EXPECT_EQ(GoToMiddleOfScreen({}, 10.0f).size(), 2u);
}

// Each of the four rounds draws three in four, then one in two, then the face
TEST(CreaturePlayerAgendas, BeingSillyDoesFourRoundsOfTalkPlayLaughAndAFace)
{
	Scripted random {.values = {1, 0, 0, 0, 1, 9, 2, 1, 0, 3, 0, 5}};
	const auto agenda = BeSillyWithPlayer({}, std::ref(random));
	EXPECT_EQ(random.ranges, (std::vector<uint32_t> {4, 2, 10, 4, 2, 10, 4, 2, 10, 4, 2, 10}));
	// Round one: turn, talk, playful, laugh, talk, face 16
	EXPECT_EQ(agenda[0].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ(agenda[1].kind, Step::Kind::Overlay);
	EXPECT_TRUE(agenda[1].flutterEyelids);
	EXPECT_EQ(agenda[2].animation, k_FeelPlayfulAnimation);
	EXPECT_EQ(agenda[3].animation, k_LaughAnimation);
	EXPECT_EQ(agenda[4].kind, Step::Kind::Overlay);
	EXPECT_EQ(agenda[5].kind, Step::Kind::Face);
	EXPECT_EQ(agenda[5].animation, 16u);
	EXPECT_FLOAT_EQ(agenda[5].seconds, 5.0f);
	// Round two: turn, talk, face 25 (no playful clip, no laugh)
	EXPECT_EQ(agenda[8].kind, Step::Kind::Face);
	EXPECT_EQ(agenda[8].animation, 25u);
	EXPECT_EQ(agenda.size(), 6u + 3u + 4u + 6u);
	// As the original's builder names each playful clip its main step as it comes: the last one drawn (round four's,
	// after turn, talk) is the only main step (docs/wiki/creature/mind.md, the seen mark)
	EXPECT_EQ(agenda[15].animation, k_FeelPlayfulAnimation);
	EXPECT_TRUE(agenda[15].main);
	EXPECT_EQ(std::ranges::count_if(agenda, [](const Step& step) { return step.main; }), 1);
}

TEST(CreaturePlayerAttention, ThePlanActionsAskForTheirRules)
{
	plan_actions::Situation situation;
	const auto& goToHand = *plan_actions::For("GoToHand");
	const auto& lookAtHand = *plan_actions::For("LookAtHand");
	const auto& cross = *plan_actions::For("BeCrossWithPlayer");
	const auto& middle = *plan_actions::For("GoToMiddleOfScreen");
	const auto& follow = *plan_actions::For("FollowPlayer");
	EXPECT_FALSE(plan_actions::Possible(goToHand, situation));
	EXPECT_FALSE(plan_actions::Possible(lookAtHand, situation));
	EXPECT_FALSE(plan_actions::Possible(cross, situation));
	EXPECT_FALSE(plan_actions::Possible(middle, situation));
	EXPECT_TRUE(plan_actions::Possible(follow, situation));
	situation.awayFromHand = true;
	situation.handMoving = true;
	situation.attitudeToPlayer = -0.5f;
	situation.hasPlayer = true;
	situation.lookedAt = true;
	EXPECT_TRUE(plan_actions::Possible(goToHand, situation));
	EXPECT_TRUE(plan_actions::Possible(lookAtHand, situation));
	EXPECT_TRUE(plan_actions::Possible(cross, situation));
	EXPECT_TRUE(plan_actions::Possible(middle, situation));
	EXPECT_FALSE(plan_actions::Possible(follow, situation));
}

// The step follows the hand from the turn after it starts, and walks to it while it is far
TEST(CreaturePlayerAttention, TheIdleMindFollowsTheHandUntilNear)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned, GoToHand(NeverFirst));
	creature_mind::Senses senses {.seconds = 0.1f, .turnsPerSecond = 10};
	senses.followHand =
	    FollowHandView {.hasPlayer = true, .handInMap = true, .hand = {50.0f, 0.0f}, .distance = 50.0f, .reach = 10.0f};
	auto commands = creature_mind::Think(mind, senses, AlwaysFirst);
	EXPECT_FALSE(commands.move.has_value());
	EXPECT_EQ(mind.followHandTurns, 300u);
	commands = creature_mind::Think(mind, senses, AlwaysFirst);
	ASSERT_TRUE(commands.move.has_value());
	EXPECT_EQ(commands.move->point, glm::vec2(50.0f, 0.0f));
	EXPECT_FLOAT_EQ(commands.move->maxDistance, 10.0f);
	senses.followHand->distance = 5.0f;
	commands = creature_mind::Think(mind, senses, AlwaysFirst);
	EXPECT_EQ(mind.step, 1u);
}

// Talking while it is silly flutters its eyelids from the step's start until it takes up something else
TEST(CreaturePlayerAgendas, TalkingFluttersTheEyelidsUntilItTakesUpSomethingElse)
{
	creature_mind::IdleMind mind;
	creature_mind::Plan(mind, creature_mind::Activity::Planned,
	                    {{.kind = Step::Kind::Overlay, .animation = k_TalkAnimation, .flutterEyelids = true}});
	const auto started = creature_mind::Think(mind, creature_mind::Senses {.seconds = 0.1f}, AlwaysFirst);
	EXPECT_EQ(started.blinkIntervalMs, creature_mind::k_FlutterBlinkIntervalMs);
	EXPECT_TRUE(mind.eyesHeld);
	creature_mind::Plan(mind, creature_mind::Activity::Planned, {{.kind = Step::Kind::Wait, .seconds = 1.0f}});
	const auto next = creature_mind::Think(mind, creature_mind::Senses {.seconds = 0.1f}, AlwaysFirst);
	EXPECT_EQ(next.eyes, creature_mind::Eyes::Normal);
	EXPECT_FALSE(next.blinkIntervalMs.has_value());
}
