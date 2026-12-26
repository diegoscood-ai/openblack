/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureIdleMind.h"

#include <cmath>

#include <algorithm>
#include <numbers>

#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Common/GameAngle.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureDance.h"
#include "Creature/CreatureEating.h"
#include "Creature/CreatureEmoteAgendas.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureLocomotion.h"
#include "Creature/CreatureObjectActions.h"
#include "Creature/CreatureTeleportAgendas.h"
#include "Creature/CreatureTownHelp.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace animations = openblack::creature_layers::animations;

namespace
{
/// A face is due again once its wait is within this much of over, so that the turns' rounding doesn't delay it
constexpr float k_FaceDue = 1e-3f;

/// The movements that the creature's movement says are done or have failed
bool IsSubMove(Movement::Kind kind)
{
	return kind == Movement::Kind::GoNearObject || kind == Movement::Kind::GetAwayFromObject ||
	       kind == Movement::Kind::TurnToFaceObject || kind == Movement::Kind::TurnAwayFromObject ||
	       kind == Movement::Kind::ToThrowPosition;
}

/// The mirror an individual action takes as it tries to start: while the creature holds something, mirrored unless it
/// holds it in its left hand, with no draw; else a draw, taken on every try, whether or not the body is free to start it
bool IndividualActionMirror(const Senses& senses, const Random& random)
{
	if (senses.holding)
	{
		return !senses.heldMirrored;
	}
	return random(2) == 1;
}

/// A static step that sleeps: its body's own states close and open its eyes (creature_layers::SleepEyes), not the mind
bool SleepsWithItsBody(const Step& step)
{
	return step.kind == Step::Kind::Static && step.sequence[1] == animations::k_Sleep;
}

void FinishStep(IdleMind& mind)
{
	++mind.stepsFinished;
	mind.lastFinishedStep = mind.step;
	++mind.step;
	mind.stepStarted = false;
	mind.stepSeconds = 0.0f;
	mind.sitEnding = false;
	mind.sleepStarted = false;
}

/// One turn of a wait step. The count stops while the body does an action, a move or a turn included, unless the
/// creature lies dead, as the game's wait goes on counting while its body lies dead.
void CountWaitTurn(IdleMind& mind, const Step& step, const Senses& senses)
{
	if (senses.bodyBusy && !step.staysDown)
	{
		return;
	}
	++mind.watchTurns;
	if (creature_mind::WaitDone(mind.watchTurns, creature_mind::WaitTurns(step.seconds)))
	{
		FinishStep(mind);
	}
}

/// A walk is over: its step's effect, if any, takes place as it ends
void FinishWalk(IdleMind& mind, const Step& step, Commands& commands)
{
	if (step.effect != Effect::None)
	{
		commands.effect = step.effect;
	}
	FinishStep(mind);
}

/// One turn of watching the camera for a set number of turns, as a cut scene has it, the step's first turn counted.
/// Without a player it is done at once. Right on the camera along the ground it does not turn; more than a right angle
/// off, it turns to it. Neither the camera's distance nor the time decide its end: only more than its turns gone by
void WatchCameraForTurns(IdleMind& mind, uint32_t turns, const Senses& senses, Commands& commands)
{
	constexpr float k_OnTheCamera = 0.1f;
	++mind.lookTurns;
	if (!senses.hasPlayer || !senses.camera.has_value())
	{
		FinishStep(mind);
		return;
	}
	if (glm::length(senses.position - *senses.camera) >= k_OnTheCamera)
	{
		const auto off = affine::WrapAngle(creature_locomotion::HeadingOf(*senses.camera - senses.position) - senses.heading);
		if (std::abs(off) > std::numbers::pi_v<float> / 2.0f)
		{
			commands.move = Movement {.kind = Movement::Kind::TurnToFace, .point = *senses.camera, .whenFree = true};
		}
	}
	if (mind.lookTurns > turns)
	{
		FinishStep(mind);
	}
}

/// One turn of watching the player's hand, the turn it starts on counted. Right under the hand along the ground it does
/// not turn; more than a right angle off, it turns to it. Done once it is not turning and has watched long enough
void WatchHand(IdleMind& mind, const Step& step, const Senses& senses, const Random& random, Commands& commands)
{
	constexpr float k_OnTheHand = 0.1f;
	++mind.watchTurns;
	// A creature with no player has no hand to watch, and draws nothing. Otherwise each turn the game first draws the
	// time of a longer watch that this one never uses
	if (senses.hasPlayer)
	{
		static_cast<void>(random(k_HandWatchUnusedDraw));
	}
	if (!senses.hasPlayer || !senses.hand.has_value() || senses.turnsPerSecond == 0)
	{
		FinishStep(mind);
		return;
	}
	// More than a quarter turn away it turns to the hand; the watch's end asks only that it is not on its way
	// somewhere, so it may end while the creature still turns
	const auto offset = *senses.hand - senses.position;
	if (glm::length(offset) >= k_OnTheHand &&
	    std::abs(affine::WrapAngle(creature_locomotion::HeadingOf(offset) - senses.heading)) > std::numbers::pi_v<float> / 2.0f)
	{
		commands.move = Movement {.kind = Movement::Kind::TurnToFace, .point = *senses.hand, .whenFree = true};
	}
	const bool walking = senses.moving && !senses.turning;
	if (!walking && WatchedHandEnough(mind.watchTurns, step.turns.value_or(0), senses.turnsPerSecond))
	{
		FinishStep(mind);
	}
}

/// A turn of following the player's hand
void FollowHand(IdleMind& mind, const Senses& senses, Commands& commands)
{
	if (!senses.followHand.has_value())
	{
		FinishStep(mind);
		return;
	}
	switch (creature_player_attention::FollowHandTurn(*senses.followHand, mind.followHandTurns))
	{
	case creature_player_attention::FollowHandAction::Done:
		FinishStep(mind);
		break;
	case creature_player_attention::FollowHandAction::Fail:
		mind.step = mind.agenda.size();
		mind.stepStarted = false;
		mind.gaveUp = true;
		break;
	case creature_player_attention::FollowHandAction::WalkToHand:
		commands.move = Movement {
		    .kind = Movement::Kind::ToPoint, .point = senses.followHand->hand, .maxDistance = senses.followHand->reach};
		break;
	case creature_player_attention::FollowHandAction::Continue:
		break;
	}
}

/// A turn of watching the player while it waits for orders
void WatchPlayer(IdleMind& mind, const Senses& senses, Commands& commands)
{
	const auto action =
	    creature_player_attention::WatchPlayerTurn(senses.watchPlayer.value_or(creature_player_attention::WatchPlayerView {}));
	if (action.done)
	{
		FinishStep(mind);
		return;
	}
	if (action.turnTo.has_value())
	{
		// A walk brakes first, and the turn is asked for again every turn until it can start
		commands.brakeToStop = true;
		commands.move = Movement {.kind = Movement::Kind::TurnToFace, .point = *action.turnTo, .whenFree = true};
	}
}

/// One turn of watching a flying thing, the turn it starts on counted: the limit is picked afresh each turn, before
/// anything else is looked at
void WatchFlying(IdleMind& mind, const Senses& senses, const Random& random)
{
	const auto limit = (static_cast<float>(random(game_random::k_FloatRandRange)) * k_WatchFlyingExtraSeconds *
	                    game_random::FloatRandScale()) +
	                   k_WatchFlyingSeconds;
	++mind.watchTurns;
	if (senses.turnsPerSecond == 0)
	{
		FinishStep(mind);
		return;
	}
	if (!KeepsWatchingFlying(mind.watchTurns, senses.turnsPerSecond, limit, senses.objectInTheAir))
	{
		FinishStep(mind);
	}
}

/// One turn of following an interesting thing. While the thing still does something interesting to the creature and
/// the follow has lasted no more than a minute in whole seconds, it walks up to within reach of the thing whenever the
/// thing is farther. Then it waits a second and a draw of up to three more, in whole turns, the turn the count runs out
/// ending the step. With the thing gone, the agenda is given up
void FollowInteresting(IdleMind& mind, const Step& step, const Senses& senses, const Random& random, Commands& commands)
{
	if (mind.followEnding)
	{
		if (CountHeldTurn(mind.heldTurns))
		{
			mind.followEnding = false;
			FinishStep(mind);
		}
		return;
	}
	++mind.watchTurns;
	if (!senses.follow.has_value() || !step.object.has_value())
	{
		mind.step = mind.agenda.size();
		mind.stepStarted = false;
		mind.gaveUp = true;
		return;
	}
	const bool timeUp =
	    senses.turnsPerSecond == 0 || static_cast<float>(mind.watchTurns / senses.turnsPerSecond) > k_FollowInterestingSeconds;
	if (!senses.follow->interesting || timeUp)
	{
		const auto wait = (static_cast<float>(random(game_random::k_FloatRandRange)) * k_FollowInterestingExtraWaitSeconds *
		                   game_random::FloatRandScale()) +
		                  k_FollowInterestingWaitSeconds;
		mind.heldTurns = HeldTurns(wait, senses.turnsPerSecond);
		mind.followEnding = true;
		return;
	}
	if (senses.follow->distance > k_FollowInterestingReach)
	{
		commands.move =
		    Movement {.kind = Movement::Kind::ToObject, .object = step.object, .maxDistance = k_FollowInterestingReach};
	}
}

/// One turn of following the camera's point of focus
void FollowCamera(IdleMind& mind, const Step& step, const Senses& senses, Commands& commands)
{
	const float reach = step.movement.maxDistance;
	// The game asks whether the body is busy at all: walking, or playing an action
	const auto action = creature_emote::FollowCameraTurn({.focus = senses.cameraFocus,
	                                                      .position = senses.position,
	                                                      .moving = senses.bodyBusy,
	                                                      .focusAhead = senses.cameraFocusAhead},
	                                                     mind.followCameraTurns, reach, senses.mapSide);
	switch (action)
	{
	case creature_emote::FollowCameraAction::Done:
		FinishStep(mind);
		break;
	case creature_emote::FollowCameraAction::Fail:
		mind.step = mind.agenda.size();
		mind.stepStarted = false;
		mind.gaveUp = true;
		break;
	case creature_emote::FollowCameraAction::MoveAgain:
		commands.move = Movement {.kind = Movement::Kind::ToPoint,
		                          .point = {senses.cameraFocus->x, senses.cameraFocus->z},
		                          .maxDistance = reach - creature_emote::k_FollowCameraStopShort};
		break;
	case creature_emote::FollowCameraAction::Continue:
		break;
	}
}

/// A start, loop and end held for some seconds
Step Static(std::array<size_t, 3> sequence, float seconds)
{
	return {.kind = Step::Kind::Static,
	        .seconds = seconds,
	        .animation = sequence[1],
	        .sleepyEyes = false,
	        .movement = {},
	        .sequence = sequence,
	        .mirrorAtRandom = true};
}

Step Action(size_t animation, bool sleepyEyes)
{
	return {.kind = Step::Kind::Action, .seconds = 0.0f, .animation = animation, .sleepyEyes = sleepyEyes};
}

/// Every step of an agenda pulls a face for what the creature does or feels, except while its eyes are closed
std::vector<Step> WithFace(std::vector<Step> agenda, creature_face::Cue cue)
{
	for (auto& step : agenda)
	{
		if (!step.closedEyes && step.face == creature_face::Cue::None)
		{
			step.face = cue;
		}
	}
	return agenda;
}

Step Object(ObjectOrder order, Effect effect = Effect::None)
{
	Step step {.kind = Step::Kind::Object};
	step.order = order;
	step.effect = effect;
	return step;
}

Step PickUp(uint32_t object)
{
	return Object({.kind = ObjectOrder::Kind::PickUp, .object = object});
}

/// Going to within a distance of a point, then turning to face what a portion is made from there, holding still a moment
std::vector<Step> GoAndFaceSource(uint32_t source, glm::vec2 point, float distance)
{
	Step go {.kind = Step::Kind::Move};
	go.movement = {.kind = Movement::Kind::ToPoint, .point = point, .maxDistance = distance};
	Step turn {.kind = Step::Kind::Move, .seconds = creature_eating::k_FaceSourceSeconds};
	turn.movement = {.kind = Movement::Kind::TurnToFaceObject, .object = source};
	return {go, turn};
}

/// Making a portion of a kind from a source, picking it up and eating it
void TakePortionAndEat(std::vector<Step>& agenda, uint32_t source, PotInfo portion)
{
	agenda.push_back(Object({.kind = ObjectOrder::Kind::PickUpPortion, .object = source, .portion = portion}));
	agenda.push_back(Object({.kind = ObjectOrder::Kind::Eat}, Effect::Eat));
}
} // namespace

std::optional<glm::vec3> creature_mind::WalkLookTowards(const Gaze& gaze, std::optional<glm::vec2> walkEnd)
{
	if (!gaze.goingTowards)
	{
		return std::nullopt;
	}
	if (gaze.point.has_value())
	{
		return gaze.point;
	}
	if (!gaze.towardsWalkEnd || !walkEnd.has_value())
	{
		return std::nullopt;
	}
	return glm::vec3 {walkEnd->x, 0.0f, walkEnd->y};
}

glm::vec2 creature_mind::FeetLookPoint(glm::vec2 from, float bodyYaw)
{
	const auto angle = static_cast<uint16_t>(game_math::PhysicsRadiansToGameAngle(bodyYaw));
	const auto here = map_coords::FromMetres(from);
	const auto x =
	    map_coords::MetresToFixedExact(game_math::GetXByAngle(angle, k_FeetLookMetres) + map_coords::ToMetres(here.x));
	const auto z =
	    map_coords::MetresToFixedExact(game_math::GetZByAngle(angle, k_FeetLookMetres) + map_coords::ToMetres(here.z));
	return {map_coords::ToMetres(x), map_coords::ToMetres(z)};
}

std::string_view creature_mind::Name(Activity activity)
{
	switch (activity)
	{
	case Activity::BeIdle:
		return "Being idle";
	case Activity::Sit:
		return "Sitting";
	case Activity::ShowDesire:
		return "Showing a desire";
	case Activity::HangAround:
		return "Hanging around";
	case Activity::Told:
		return "Doing as told";
	case Activity::Eat:
		return "Eating";
	case Activity::Drink:
		return "Drinking";
	case Activity::Sleep:
		return "Sleeping";
	case Activity::Poo:
		return "Having a poo";
	case Activity::Puke:
		return "Being sick";
	case Activity::Faint:
		return "Out cold";
	case Activity::Examine:
		return "Looking something over";
	case Activity::PlayWithObject:
		return "Throwing something about";
	case Activity::Hurl:
		return "Hurling something";
	case Activity::PutDown:
		return "Putting something down";
	case Activity::Planned:
		return "Acting on a desire";
	case Activity::None:
	default:
		return "Nothing";
	}
}

std::vector<Step> creature_mind::BeIdle(const Random& random)
{
	std::vector<Step> agenda;
	for (int i = 0; i < k_IdleRepeats; ++i)
	{
		// a second and a float draw of up to one more, as the game's idle waits
		Step wait {.kind = Step::Kind::Wait, .seconds = k_IdleWaitSeconds + creature_emote::FloatRandom(random, 1.0f)};
		wait.face = creature_face::Cue::Idle;
		agenda.push_back(wait);
		auto yawn = Action(animations::k_Tired, true);
		yawn.face = creature_face::Cue::Idle;
		agenda.push_back(yawn);
	}
	return agenda;
}

Step creature_mind::SitDown(const Random& random)
{
	// ten seconds and a float draw of up to five more, as the game's sit
	auto sit =
	    Static({animations::k_StartSit, animations::k_Sit, animations::k_EndSit},
	           static_cast<float>(k_SitSeconds) + creature_emote::FloatRandom(random, static_cast<float>(k_SitExtraSeconds)));
	sit.face = creature_face::Cue::Idle;
	return sit;
}

std::vector<Step> creature_mind::Sleep(const Random& random)
{
	std::vector<Step> agenda;
	if (random(k_YawnBeforeSleepLots) == 0)
	{
		agenda.push_back(Action(animations::k_Tired, true));
	}
	auto sleep = Static({animations::k_StartSleep, animations::k_Sleep, animations::k_EndSleep}, 0.0f);
	sleep.untilRested = true;
	sleep.closedEyes = true;
	sleep.effect = Effect::Slept;
	sleep.main = true;
	agenda.push_back(sleep);
	agenda.push_back(Action(animations::k_Confused, true));
	return WithFace(std::move(agenda), creature_face::Cue::Grimace);
}

std::vector<Step> creature_mind::SleepOnTheSpot(std::optional<glm::vec2> clearArea, float radius, std::optional<glm::vec2> home,
                                                float height, const Random& random)
{
	std::vector<Step> agenda;
	if (random(k_YawnBeforeSleepLots) == 0)
	{
		agenda.push_back(Action(animations::k_Tired, true));
	}
	const auto walkTo = [&agenda](glm::vec2 point, float within) {
		Step go {.kind = Step::Kind::Move};
		go.movement = {.kind = Movement::Kind::ToPoint, .point = point, .maxDistance = within};
		go.gaze = Gaze {.point = glm::vec3 {point.x, 0.0f, point.y}, .goingTowards = true};
		agenda.push_back(go);
	};
	if (clearArea.has_value())
	{
		walkTo(*clearArea, radius);
	}
	else
	{
		// No clear place: the game's plain sleep, at home facing down the slope
		if (home.has_value())
		{
			walkTo(*home, std::min(k_SleepAtHomeReach, height));
		}
		Step face {.kind = Step::Kind::Move};
		face.movement = {.kind = Movement::Kind::FaceDownSlope};
		agenda.push_back(face);
	}
	auto sleep = Static({animations::k_StartSleep, animations::k_Sleep, animations::k_EndSleep}, 0.0f);
	sleep.untilRested = true;
	sleep.closedEyes = true;
	sleep.effect = Effect::Slept;
	sleep.main = true;
	agenda.push_back(sleep);
	// Only the waking pulls a face: the yawn, the walk and the turn down the slope pull none
	auto waking = Action(animations::k_Confused, true);
	waking.face = creature_face::Cue::Grimace;
	agenda.push_back(waking);
	return agenda;
}

std::vector<Step> creature_mind::Eat(uint32_t food)
{
	return WithFace({PickUp(food),
	                 Object({.kind = ObjectOrder::Kind::Keep, .animation = creature_object_actions::k_ExamineObject}),
	                 Object({.kind = ObjectOrder::Kind::Eat, .swallow = food}, Effect::Eat)},
	                creature_face::Cue::Curiosity);
}

std::vector<Step> creature_mind::EatAlive(uint32_t food, bool holdingEatable, const Random& random)
{
	std::vector<Step> agenda;
	if (!holdingEatable)
	{
		if (random(2) == 0)
		{
			agenda.push_back(Action(animations::k_Hungry, false));
		}
		agenda.push_back(PickUp(food));
	}
	auto eat = Object({.kind = ObjectOrder::Kind::Eat, .swallow = food}, Effect::Eat);
	eat.main = true;
	agenda.push_back(eat);
	return agenda;
}

std::vector<Step> creature_mind::StompAndEat(uint32_t food, bool holdingEatable)
{
	std::vector<Step> agenda;
	if (!holdingEatable)
	{
		// Both look at the thing on the way to it; only the knock-down pulls a face
		const Gaze going {.object = food, .goingTowards = true};
		auto stomp = Object({.kind = ObjectOrder::Kind::Destroy, .object = food});
		stomp.face = creature_face::Cue::Anger;
		stomp.gaze = going;
		agenda.push_back(stomp);
		auto pickUp = PickUp(food);
		pickUp.gaze = going;
		agenda.push_back(pickUp);
	}
	auto eat = Object({.kind = ObjectOrder::Kind::Eat, .swallow = food}, Effect::Eat);
	eat.main = true;
	agenda.push_back(eat);
	return agenda;
}

std::vector<Step> creature_mind::FishAndEat(glm::vec2 point, float arriveWithin, float pointHeight)
{
	Step go {.kind = Step::Kind::Move};
	go.movement = {.kind = Movement::Kind::ToPoint, .point = point, .maxDistance = arriveWithin, .pointHeight = pointHeight};
	go.gaze = Gaze {.point = glm::vec3 {point.x, 0.0f, point.y}, .goingTowards = true};
	auto eat = Object({.kind = ObjectOrder::Kind::Eat}, Effect::Eat);
	eat.main = true;
	return {go, Object({.kind = ObjectOrder::Kind::FishFromSea}), Object({.kind = ObjectOrder::Kind::PickUpMade}), eat};
}

std::vector<Step> creature_mind::EatPortion(uint32_t pile, glm::vec2 point, float distance, std::optional<float> pointHeight)
{
	// up to the pile, turning to face it a tenth of a second, then the portion taken and eaten, pulling no face
	auto agenda = GoAndFaceSource(pile, point, distance);
	agenda[0].movement.pointHeight = pointHeight;
	agenda.push_back(Object({.kind = ObjectOrder::Kind::PickUpPortion, .object = pile}));
	agenda.push_back(Object({.kind = ObjectOrder::Kind::Eat}, Effect::Eat));
	return agenda;
}

std::vector<Step> creature_mind::EatFromStoragePit(uint32_t pile, glm::vec2 point, float height,
                                                   std::optional<float> pointHeight)
{
	auto agenda = GoAndFaceSource(pile, point, height * creature_eating::k_PitApproachHeights);
	agenda[0].movement.pointHeight = pointHeight;
	agenda.push_back({.kind = Step::Kind::ClearObjectToActOn});
	TakePortionAndEat(agenda, pile, PotInfo::WheatInHand);
	return agenda;
}

std::vector<Step> creature_mind::EatFromField(uint32_t field, glm::vec2 point, float height, std::optional<float> pointHeight)
{
	auto agenda = GoAndFaceSource(field, point, height);
	agenda[0].movement.pointHeight = pointHeight;
	agenda.push_back({.kind = Step::Kind::ClearObjectToActOn});
	TakePortionAndEat(agenda, field, PotInfo::WheatInHand);
	return agenda;
}

std::vector<Step> creature_mind::EatFromTree(uint32_t tree, glm::vec2 point, float distance)
{
	auto agenda = GoAndFaceSource(tree, point, distance);
	TakePortionAndEat(agenda, tree, PotInfo::TreeFruitInHand);
	return agenda;
}

std::vector<Step> creature_mind::ExamineByPickingUp(uint32_t object, bool handFull, const Random& random)
{
	const auto keep = creature_object_actions::k_FirstKeepAnimation +
	                  random(static_cast<uint32_t>(creature_object_actions::k_KeepAnimationCount));
	const auto letGo = random(k_PutDownLots) >= k_TossLots ? ObjectOrder::Kind::PutDown : ObjectOrder::Kind::Discard;
	std::vector<Step> agenda;
	// It picks the thing up only when its hand is empty, looking at it on the way; holding something, it examines what
	// it holds
	if (!handFull)
	{
		auto pickUp = PickUp(object);
		pickUp.gaze = Gaze {.object = object, .goingTowards = true};
		agenda.push_back(pickUp);
	}
	// Only the look at the thing in its hand pulls the curious face; the other steps leave the face as it is
	auto examine = Object({.kind = ObjectOrder::Kind::Keep, .animation = keep}, Effect::Examined);
	examine.face = creature_face::Cue::Curiosity;
	// It is the agenda's main step
	examine.main = true;
	agenda.push_back(examine);
	// Having looked it over, its eyes stop their sweep before it lets the thing go
	agenda.push_back({.kind = Step::Kind::StopLooking});
	agenda.push_back(Object({.kind = letGo}));
	// Having let it go, it knows its kind
	agenda.push_back({.kind = Step::Kind::Observe, .object = object});
	return agenda;
}

std::vector<Step> creature_mind::ThrowAbout(uint32_t object, const Random& random)
{
	constexpr uint32_t k_Degrees = 360;
	const auto angle = static_cast<float>(random(k_Degrees)) * std::numbers::pi_v<float> / 180.0f;
	const auto distance = k_ThrowAroundDistance + static_cast<float>(random(k_ThrowAroundExtra));
	return WithFace({PickUp(object), Object({.kind = ObjectOrder::Kind::ThrowNearby,
	                                         .point = distance * glm::vec2(std::cos(angle), std::sin(angle))},
	                                        Effect::ThrewAbout)},
	                creature_face::Cue::Playfulness);
}

std::vector<Step> creature_mind::TurnToFacePoint(glm::vec2 point)
{
	Step turn {.kind = Step::Kind::TurnToFacePoint};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = point};
	return {turn};
}

std::vector<Step> creature_mind::PutDownHeld()
{
	return {Object({.kind = ObjectOrder::Kind::PutDown})};
}

std::vector<Step> creature_mind::Poo(const Random& random)
{
	std::vector<Step> agenda;
	if (random(k_ShowPooLots) == 0)
	{
		agenda.push_back(Action(animations::k_NeedAPoo, false));
	}
	auto poo = Static({animations::k_StartPoo, animations::k_Poo, animations::k_EndPoo}, k_PooSeconds);
	poo.effect = Effect::Poo;
	agenda.push_back(poo);
	return WithFace(std::move(agenda), creature_face::Cue::Smile);
}

std::vector<Step> creature_mind::PooBy(uint32_t thing, const Random& random)
{
	std::vector<Step> agenda;
	if (random(k_ShowPooLots) == 0)
	{
		agenda.push_back(Action(animations::k_NeedAPoo, false));
	}
	Step goNear {.kind = Step::Kind::Move};
	goNear.movement = {.kind = Movement::Kind::GoNearObject, .object = thing, .maxDistance = 0.0f};
	goNear.gaze = Gaze {.object = thing, .goingTowards = true};
	agenda.push_back(goNear);
	Step turnAway {.kind = Step::Kind::Move};
	turnAway.movement = {.kind = Movement::Kind::TurnAwayFromObject, .object = thing};
	agenda.push_back(turnAway);
	auto squat = Static({animations::k_StartPoo, animations::k_Poo, animations::k_EndPoo}, k_PooSeconds);
	squat.face = creature_face::Cue::Smile;
	squat.main = true;
	agenda.push_back(squat);
	agenda.push_back({.kind = Step::Kind::Apply, .effect = Effect::Poo, .face = creature_face::Cue::Smile});
	return agenda;
}

std::vector<Step> creature_mind::Puke()
{
	auto puke = Static({animations::k_StartPuke, animations::k_Puke, animations::k_EndPuke}, k_PukeSeconds);
	puke.effect = Effect::Puke;
	return WithFace({puke}, creature_face::Cue::Grimace);
}

std::vector<Step> creature_mind::Faint()
{
	auto faint = Static({animations::k_Faint, animations::k_Faint, animations::k_GetUp}, k_FaintSeconds);
	faint.holdLoop = true;
	// A faint is not started as a static action: it is never mirrored and takes no draw
	faint.mirrorAtRandom = false;
	faint.closedEyes = true;
	faint.effect = Effect::CameRound;
	return {faint};
}

std::vector<Step> creature_mind::TakeFromHand(uint32_t object, glm::vec2 camera, bool leftHand)
{
	Step turn {.kind = Step::Kind::Move};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = camera};
	auto take = Object({.kind = ObjectOrder::Kind::TakeFromHand, .object = object, .mirrored = leftHand}, Effect::TookFromHand);
	std::vector<Step> agenda {turn, take};
	for (auto& step : agenda)
	{
		step.gaze = Gaze {.object = object};
	}
	return WithFace(std::move(agenda), creature_face::Cue::Curiosity);
}

std::vector<Step> creature_mind::ExamineGiven(uint32_t object)
{
	auto examine =
	    Object({.kind = ObjectOrder::Kind::Keep, .animation = creature_object_actions::k_ExamineObject}, Effect::Examined);
	examine.gaze = Gaze {.object = object};
	return WithFace({examine}, creature_face::Cue::Curiosity);
}

std::vector<Step> creature_mind::EatGiven()
{
	return {Object({.kind = ObjectOrder::Kind::Eat}, Effect::Eat)};
}

std::vector<Step> creature_mind::ThrowGiven(glm::vec3 camera)
{
	auto toss =
	    Object({.kind = ObjectOrder::Kind::Throw, .point = {camera.x, camera.z}, .pointHeight = camera.y}, Effect::ThrewAbout);
	toss.gaze = Gaze {.camera = true};
	return {toss};
}

std::vector<Step> creature_mind::Emote(size_t animation)
{
	return WithFace({Action(animation, false)}, creature_face::Cue::AttitudeToPlayer);
}

std::vector<Step> creature_mind::CommunicateState(std::optional<glm::vec2> camera, glm::vec2 here)
{
	const Gaze atCamera {.camera = true};
	std::vector<Step> agenda;
	// the turn to the camera is always the first step, as the game's agenda has it; with no camera seen it turns to
	// where it stands
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::TurnToFace, .point = camera.value_or(here)},
	                  .face = creature_face::Cue::AttitudeToPlayer,
	                  .gaze = atCamera});
	agenda.push_back({.kind = Step::Kind::CommunicateToPlayer,
	                  .face = creature_face::Cue::AttitudeToPlayer,
	                  .gaze = atCamera,
	                  .main = true});
	return agenda;
}

std::vector<Step> creature_mind::FaceAndEmote(glm::vec2 point, size_t animation)
{
	Step turn {.kind = Step::Kind::Move};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = point};
	return WithFace({turn, Action(animation, false)}, creature_face::Cue::AttitudeToPlayer);
}

std::vector<Step> creature_mind::Individual(size_t animation)
{
	return {Action(animation, false)};
}

std::vector<Step> creature_mind::FaceCameraIndividual(glm::vec2 camera, size_t animation)
{
	Step turn {.kind = Step::Kind::Move};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = camera};
	turn.gaze = Gaze {.camera = true};
	auto action = Action(animation, false);
	action.gaze = Gaze {.camera = true};
	return {turn, action};
}

std::vector<Step> creature_mind::ApproachAndEmote(uint32_t object, size_t animation)
{
	Step approach {.kind = Step::Kind::Move};
	approach.movement = {.kind = Movement::Kind::ToObject, .object = object, .maxDistance = k_ApproachDistance};
	return WithFace({approach, Action(animation, false)}, creature_face::Cue::AttitudeToPlayer);
}

std::vector<Step> creature_mind::LookAtSun(const Random& random)
{
	// The game takes the sun to stand over this far corner of the world
	constexpr glm::vec3 k_SunPoint {-50000.0f, 0.0f, -50000.0f};
	constexpr float k_PointAtSunSeconds = 3.0f;
	Step turn {.kind = Step::Kind::Move, .gaze = Gaze {.point = k_SunPoint}};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = {k_SunPoint.x, k_SunPoint.z}};
	std::vector<Step> agenda {turn};
	if (random(2) == 0)
	{
		agenda.push_back({.kind = Step::Kind::Object,
		                  .order = {.kind = ObjectOrder::Kind::PointAt,
		                            .point = {k_SunPoint.x, k_SunPoint.z},
		                            .pointHeight = k_SunPoint.y,
		                            .seconds = k_PointAtSunSeconds},
		                  .gaze = Gaze {.point = k_SunPoint}});
	}
	return agenda;
}

std::vector<Step> creature_mind::LookAtMoon(glm::vec3 moon, bool evil, const Random& random)
{
	constexpr float k_PointAtMoonSeconds = 3.0f;
	constexpr size_t k_AmazedAtMoon = 53;
	Step turn {.kind = Step::Kind::Move, .gaze = Gaze {.point = moon}};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = {moon.x, moon.z}};
	std::vector<Step> agenda {turn};
	if (random(2) == 0)
	{
		agenda.push_back({.kind = Step::Kind::Object,
		                  .order = {.kind = ObjectOrder::Kind::PointAt,
		                            .point = {moon.x, moon.z},
		                            .pointHeight = moon.y,
		                            .seconds = k_PointAtMoonSeconds},
		                  .gaze = Gaze {.point = moon},
		                  .main = true});
	}
	if (evil)
	{
		agenda.push_back({.kind = Step::Kind::Action, .animation = k_AmazedAtMoon, .face = creature_face::Cue::Amazed});
	}
	return agenda;
}

std::vector<Step> creature_mind::LookAt(glm::vec2 point, float seconds)
{
	Step turn {.kind = Step::Kind::Move};
	turn.movement = {.kind = Movement::Kind::TurnToFace, .point = point};
	return WithFace({turn, {.kind = Step::Kind::Wait, .seconds = seconds}}, creature_face::Cue::Amazed);
}

std::vector<Step> creature_mind::LookAtCamera()
{
	return {{.kind = Step::Kind::LookAtCamera, .face = creature_face::Cue::Curiosity, .gaze = Gaze {.camera = true}}};
}

std::vector<Step> creature_mind::ExamineByFollowing(uint32_t object)
{
	auto confused = Action(animations::k_Confused, false);
	confused.main = true;
	return WithFace({{.kind = Step::Kind::FollowInteresting, .object = object, .gaze = Gaze {.object = object}}, confused},
	                creature_face::Cue::Amazed);
}

std::vector<Step> creature_mind::DestroyThing(uint32_t object)
{
	// It looks at the thing as it goes to stamp on it, angry
	auto stomp = Object({.kind = ObjectOrder::Kind::Destroy, .object = object});
	stomp.gaze = Gaze {.object = object, .goingTowards = true};
	return WithFace({stomp}, creature_face::Cue::Anger);
}

std::vector<Step> creature_mind::Stomp(uint32_t object, const Random& random)
{
	std::vector<Step> agenda;
	if (random(k_StompAngryLots) == 0)
	{
		agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Angry, .face = creature_face::Cue::Anger});
	}
	std::ranges::copy(DestroyThing(object), std::back_inserter(agenda));
	return agenda;
}

std::vector<Step> creature_mind::KickThing(uint32_t object)
{
	const Gaze watch {.object = object};
	return WithFace({{.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::GoNearObject, .object = object, .maxDistance = 0.0f},
	                  .gaze = watch},
	                 {.kind = Step::Kind::Move,
	                  .seconds = k_FaceKickSeconds,
	                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = object},
	                  .gaze = watch},
	                 {.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::Kick, .object = object}, .gaze = watch}},
	                creature_face::Cue::Anger);
}

std::vector<Step> creature_mind::CatchThing(uint32_t object)
{
	return WithFace({Object({.kind = ObjectOrder::Kind::Catch, .object = object})}, creature_face::Cue::Smile);
}

std::vector<Step> creature_mind::LookAbout(float seconds)
{
	return WithFace({{.kind = Step::Kind::Wait, .seconds = seconds}}, creature_face::Cue::Idle);
}

namespace
{
const Step* CurrentStep(const IdleMind& mind)
{
	return mind.stepStarted && mind.step < mind.agenda.size() ? &mind.agenda[mind.step] : nullptr;
}
} // namespace

bool creature_mind::KeepsWatchingFlying(uint32_t turns, uint32_t turnsPerSecond, float limit, bool flying)
{
	return flying && turnsPerSecond != 0 && static_cast<float>(turns / turnsPerSecond) < limit;
}

bool creature_mind::WatchedHandEnough(uint32_t turns, uint32_t limitTurns, uint32_t turnsPerSecond)
{
	if (turnsPerSecond == 0)
	{
		return true;
	}
	const auto limit = std::min(static_cast<float>(limitTurns / turnsPerSecond), k_LongestHandWatchSeconds);
	return static_cast<float>(turns / turnsPerSecond) > limit;
}

uint16_t creature_mind::HeldTurns(float seconds, uint32_t turnsPerSecond)
{
	return static_cast<uint16_t>(static_cast<int32_t>(seconds * static_cast<float>(turnsPerSecond)));
}

bool creature_mind::CountHeldTurn(uint16_t& turns)
{
	--turns;
	return turns == 0;
}

std::optional<int32_t> creature_mind::WaitTurns(float seconds)
{
	if (!std::isfinite(seconds))
	{
		return std::nullopt;
	}
	// The game multiplies in float and then cuts off the fraction
	const float turns = seconds * static_cast<float>(k_WaitTurnsPerSecond);
	return static_cast<int32_t>(turns);
}

bool creature_mind::WaitDone(uint32_t countedTurns, std::optional<int32_t> turns)
{
	if (!turns.has_value())
	{
		return false;
	}
	return static_cast<int64_t>(*turns) - static_cast<int64_t>(countedTurns) <= 0;
}

bool creature_mind::StaticTimeUp(uint32_t countedTurns, float seconds)
{
	constexpr uint32_t k_CountRange = 0x10000;
	const auto turns = WaitTurns(seconds);
	if (!turns.has_value())
	{
		return false;
	}
	const auto count = static_cast<uint32_t>(static_cast<uint16_t>(*turns));
	return countedTurns >= (count == 0 ? k_CountRange : count);
}

bool creature_mind::IsAsleep(const IdleMind& mind)
{
	const auto* step = CurrentStep(mind);
	return step != nullptr && step->kind == Step::Kind::Static && step->untilRested && !mind.sitEnding;
}

bool creature_mind::IsResting(const IdleMind& mind)
{
	const auto* step = CurrentStep(mind);
	return step != nullptr && step->kind == Step::Kind::Static && step->untilBetter && !mind.sitEnding;
}

bool creature_mind::IsUnconscious(const IdleMind& mind)
{
	const auto* step = CurrentStep(mind);
	// A faint step's creature is up again from the turn it starts to get up, though it stays on the step; a wait that
	// keeps it lying keeps it unconscious
	return step != nullptr && ((step->kind == Step::Kind::Static && step->holdLoop && !(step->faint && mind.sitEnding)) ||
	                           (step->kind == Step::Kind::Wait && step->staysDown));
}

bool creature_mind::ComesTo(IdleMind& mind)
{
	if (!mind.outCold || mind.step < mind.agenda.size())
	{
		return false;
	}
	mind.outCold = false;
	return true;
}

bool creature_mind::SitCounting(const IdleMind& mind)
{
	const auto* step = CurrentStep(mind);
	return step != nullptr && step->kind == Step::Kind::Static && step->sequence[1] == animations::k_Sit && !mind.sitEnding;
}

bool creature_mind::LookingOff(const IdleMind& mind)
{
	return mind.lookingOff && mind.step < mind.agenda.size();
}

void creature_mind::Plan(IdleMind& mind, Activity activity, std::vector<Step> agenda)
{
	mind.activity = activity;
	mind.agenda = std::move(agenda);
	++mind.serial;
	mind.step = 0;
	mind.stepStarted = false;
	mind.stepSeconds = 0.0f;
	mind.sitEnding = false;
	mind.sleepStarted = false;
	mind.wakeWanted = false;
	mind.gaveUp = false;
	mind.stoppedByScript = false;
	mind.stoppedSeen = false;
	// Taking up something else, its eyes look as usual again, and sweep about it again
	mind.eyesToClear = mind.eyesHeld;
	mind.lookingOff = false;
}

std::optional<creature_face::Request> creature_mind::PullFace(IdleMind& mind, creature_face::Cue cue, const Senses& senses,
                                                              const Random& random)
{
	mind.faceSeconds = k_FaceRepeatSeconds;
	auto feelings = senses.feelings;
	feelings.variety = mind.faceVariety;
	// Only the idle face draws, for its pick, before the variety moves on; every other face is set by the feelings
	if (cue == creature_face::Cue::Idle)
	{
		feelings.idlePick = random(creature_face::k_IdleFaceCount);
	}
	const auto face = creature_face::Choose(cue, feelings);
	if (face.has_value())
	{
		mind.faceVariety += random(k_FaceVarietyStep);
	}
	return face;
}

namespace
{
/// The rest of the agenda is no use
void GiveUpAgenda(IdleMind& mind)
{
	mind.step = mind.agenda.size();
	mind.stepStarted = false;
	mind.gaveUp = true;
}

/// Waiting for the dancers to stand still: with no dance there is nothing to wait for
void WaitForDancers(IdleMind& mind, const Senses& senses)
{
	if (!senses.dance.has_value() || !senses.dance->exists)
	{
		GiveUpAgenda(mind);
	}
	else if (!senses.dance->dancersMoving)
	{
		FinishStep(mind);
	}
}

/// A dance step starts: the world carries out its order this turn
void StartDanceStep(IdleMind& mind, const Step& step, const Senses& senses, Commands& commands)
{
	switch (step.dance.kind)
	{
	case DanceOrder::Kind::WaitUntilStill:
		WaitForDancers(mind, senses);
		return;
	case DanceOrder::Kind::StopLooking:
		// Its eyes stop their sweep until it stops what it is doing; its head looks about this last turn, then stays
		// still
		mind.lookingOff = true;
		commands.lookAbout = true;
		break;
	case DanceOrder::Kind::Set:
		// The last dance goes first, and the new one comes the turn after
		mind.danceSet = false;
		commands.dance = DanceOrder {.kind = DanceOrder::Kind::Clear};
		return;
	case DanceOrder::Kind::Dance:
		mind.danceTurns = step.dance.count;
		mind.danceEnding = false;
		break;
	default:
		break;
	}
	commands.dance = step.dance;
}

/// A turn of a dance step under way
void DanceStepTurn(IdleMind& mind, const Step& step, const Senses& senses, Commands& commands, const Random& random)
{
	if (step.dance.kind == DanceOrder::Kind::WaitUntilStill)
	{
		WaitForDancers(mind, senses);
		return;
	}
	if (step.dance.kind == DanceOrder::Kind::Set && !mind.danceSet)
	{
		commands.dance = step.dance;
		mind.danceSet = true;
		return;
	}
	if (step.dance.kind != DanceOrder::Kind::Dance)
	{
		// The world says when it has carried out the order
		return;
	}
	if (mind.danceEnding)
	{
		commands.dance = DanceOrder {.kind = DanceOrder::Kind::Stop};
		FinishStep(mind);
		return;
	}
	if (!senses.dance.has_value() || !senses.dance->inGroup)
	{
		GiveUpAgenda(mind);
		return;
	}
	const auto turn = creature_dance::Turn(*senses.dance, senses.position);
	// A turn already under way is not started again
	if (turn.facePoint.has_value() && !senses.moving)
	{
		commands.move = Movement {.kind = Movement::Kind::TurnToFace, .point = *turn.facePoint};
	}
	// The move that plays an action or starts a pose draws its mirroring every turn it is the move, whether or not
	// the body is free to start it; an action while the creature holds something takes no draw, and is mirrored unless
	// it holds it in its left hand
	if (turn.playOnce.has_value())
	{
		const bool mirrored = IndividualActionMirror(senses, random);
		if (!senses.bodyPlaying)
		{
			commands.playOnce = *turn.playOnce;
			commands.mirrored = mirrored;
		}
	}
	if (turn.overlay.has_value() && !senses.overlayPlaying)
	{
		commands.playOverlay = *turn.overlay;
	}
	commands.endStaticLoop = turn.endPose;
	commands.endDance = turn.endDance;
	// The dance does not start while the creature walks or turns: it starts once its body is free
	if (turn.danceMoveMs.has_value() && !senses.bodyBusy)
	{
		commands.startDance = *turn.danceMoveMs;
	}
	if (turn.pose.has_value())
	{
		// a static action's start: on a body a script set to real time it is unmirrored, the side drawn all the same
		const bool mirrored = random(2) == 1 && !senses.realSpeed;
		if (!senses.bodyPlaying)
		{
			commands.startSequence = std::array {*turn.pose - 1, *turn.pose, *turn.pose + 1};
			commands.mirrored = mirrored;
		}
	}
	if (turn.face.has_value())
	{
		if (const auto face = creature_face::FaceOf(*turn.face))
		{
			commands.face = creature_face::Request {.face = *face, .milliseconds = turn.faceMs};
		}
	}
	if (turn.walkTo.has_value())
	{
		commands.move =
		    Movement {.kind = Movement::Kind::ToPoint, .point = *turn.walkTo, .maxDistance = creature_dance::k_NearPlace};
	}
	--mind.danceTurns;
	if (mind.danceTurns == 0)
	{
		mind.danceEnding = true;
	}
}
} // namespace

void creature_mind::DanceOrderDone(IdleMind& mind, bool done)
{
	if (mind.step >= mind.agenda.size() || mind.agenda[mind.step].kind != Step::Kind::Dance)
	{
		return;
	}
	if (done)
	{
		FinishStep(mind);
	}
	else
	{
		GiveUpAgenda(mind);
	}
}

bool creature_mind::NeedsEmptyHands(const Step& step)
{
	switch (step.kind)
	{
	case Step::Kind::Action:
	case Step::Kind::Static:
	case Step::Kind::Cast:
	case Step::Kind::HealItself:
	case Step::Kind::Dance:
	case Step::Kind::PracticeDance:
	case Step::Kind::RaiseTotem:
	case Step::Kind::LowerTotem:
	case Step::Kind::Build:
	case Step::Kind::SwapMind:
	case Step::Kind::Fight:
	case Step::Kind::CommunicateToPlayer:
		return true;
	case Step::Kind::Apply:
		// the poo and the drink are the game's own sub-actions, which let go of what the hands hold first
		return step.effect == Effect::Poo || step.effect == Effect::Drink;
	case Step::Kind::Object:
		return step.order.kind == ObjectOrder::Kind::Catch || step.order.kind == ObjectOrder::Kind::FishFromSea ||
		       step.order.kind == ObjectOrder::Kind::PickUpMade || step.order.kind == ObjectOrder::Kind::TakeFromHand ||
		       step.order.kind == ObjectOrder::Kind::PickUpPortion;
	default:
		return false;
	}
}

bool creature_mind::SeenEnoughToTeach(std::span<const Step> agenda, size_t step, bool told)
{
	if (agenda.empty())
	{
		return false;
	}
	// The last step marked main is the main one; an agenda with none marked has its last step as its main one
	const auto marked = std::ranges::find_last_if(agenda, [](const Step& s) { return s.main; });
	const auto main = marked.empty() ? agenda.size() - 1 : static_cast<size_t>(marked.begin() - agenda.begin());
	return step >= main || told;
}

Commands creature_mind::Think(IdleMind& mind, const Senses& senses, const Random& random)
{
	Commands commands;
	if (mind.step >= mind.agenda.size())
	{
		return commands;
	}
	const auto& step = mind.agenda[mind.step];
	// A step with something to look at has the head on it for as long as it lasts
	commands.gaze = step.gaze;
	// A cast step holds its pose's loop as a still step holds a sit. The creature's moves in a dance with villagers
	// start and stop its poses and its dance themselves
	const bool villageDance = step.kind == Step::Kind::Dance && step.dance.kind == DanceOrder::Kind::Dance;
	const bool sitting = ((step.kind == Step::Kind::Static || step.kind == Step::Kind::Cast) && mind.stepStarted) ||
	                     villageDance || (step.kind == Step::Kind::Wait && step.staysDown);
	const bool dancing = step.kind == Step::Kind::PracticeDance || villageDance;
	// A step that goes on pulls its face again every few seconds
	if (mind.stepStarted && step.face != creature_face::Cue::None)
	{
		mind.faceSeconds -= senses.seconds;
		if (mind.faceSeconds < k_FaceDue)
		{
			commands.face = PullFace(mind, step.face, senses, random);
		}
	}
	// A sit nobody is waiting on any more ends
	if (senses.bodyLooping && !sitting)
	{
		commands.endSit = true;
	}
	// A dance nobody waits on any more stops
	if (senses.bodyDancing && !dancing)
	{
		commands.endDance = true;
	}

	if (!mind.stepStarted)
	{
		commands.lookAbout = step.kind == Step::Kind::Wait && !step.gaze.has_value() && !step.staysDown;
		// A pick-up needs empty hands or the thing it picks up, as the step begins. Already holding that thing, the step
		// is done at once. Holding something else, it first puts that down, trying again each turn until the put-down
		// starts; once its hands are free, the pick-up goes on as any other
		if (step.kind == Step::Kind::Object && step.order.kind == ObjectOrder::Kind::PickUp && senses.held.has_value() &&
		    senses.hands != HandsState::Busy)
		{
			if (step.order.object == senses.held)
			{
				FinishStep(mind);
				return commands;
			}
			commands.object = ObjectOrder {.kind = ObjectOrder::Kind::PutDown};
			return commands;
		}
		// A step that needs its hands free lets go of what they hold first, put down or tossed away as its mind decides,
		// trying again each turn until the let-go starts
		if (NeedsEmptyHands(step) && senses.held.has_value() && senses.hands != HandsState::Busy)
		{
			commands.letGoBeforeStep = true;
			return commands;
		}
		// A wait for the spells to wear off brings them to their end each turn, whatever the body does, and is done the
		// turn neither creature has any left; the next step starts on the turn after
		if (step.kind == Step::Kind::WaitForSpellsToWearOff)
		{
			commands.finishSpells = true;
			if (senses.swap.spellsGone)
			{
				FinishStep(mind);
			}
			return commands;
		}
		// Nothing starts while the body still plays an action, but a wait. A stop starts while the body moves, to stop
		// it, and a dance alone waits only while the body plays an action. A move that takes up the walk under way does
		// not wait for the walk, only for an action the body plays
		const bool takesUpWalk =
		    step.kind == Step::Kind::Move && step.startsWhileWalking && senses.moving && !senses.bodyPlaying;
		// The steps of a teleport start at once too, and so does a faint, whatever the body does
		const bool teleportStep = step.kind == Step::Kind::Teleport || step.kind == Step::Kind::Transported ||
		                          step.kind == Step::Kind::StopTeleportControl;
		const bool faintStep = step.kind == Step::Kind::Static && step.faint;
		// A step whose clip the body does not have is refused in the same way, every turn
		if (step.neverStarts ||
		    (step.kind != Step::Kind::Wait && step.kind != Step::Kind::WaitUntilFree && step.kind != Step::Kind::StopMoving &&
		     step.kind != Step::Kind::PracticeDance && !teleportStep && !faintStep && senses.bodyBusy && !takesUpWalk))
		{
			// Each turn that the step tries to start counts as a turn of the step
			if (!mind.startTry.has_value() || mind.startTry->serial != mind.serial || mind.startTry->step != mind.step)
			{
				mind.startTry = StepStartTry {.serial = mind.serial, .step = mind.step};
			}
			++mind.startTry->turns;
			// A static action draws for its mirror on every try, a refused one too, and the draw is not used. So does a
			// cast's pose, which starts the same way. A faint draws only as it starts
			if ((step.kind == Step::Kind::Static && step.mirrorAtRandom && !step.faint) || step.kind == Step::Kind::Cast)
			{
				static_cast<void>(random(2));
			}
			// A run from the hand works out where it would run to on every try, its distance drawn and not used, while
			// it has a player; so does a run from a thing, always
			if (step.kind == Step::Kind::Move &&
			    ((step.movement.kind == Movement::Kind::FleeFromHand && senses.fleeHand.has_value()) ||
			     step.movement.kind == Movement::Kind::FleeFrom))
			{
				static_cast<void>(random(creature_locomotion::k_RunAwayExtra));
			}
			// So does an individual action, on every try, unless it holds something
			if (step.kind == Step::Kind::Action || step.kind == Step::Kind::SwapMind)
			{
				static_cast<void>(IndividualActionMirror(senses, random));
			}
			// Showing the player how it is holds back the desire to show its state on every try, and with nothing to
			// show gives up the rest of the agenda; else its individual action draws for its mirror
			if (step.kind == Step::Kind::CommunicateToPlayer)
			{
				commands.holdBackShowingState = true;
				if (!senses.communicated.has_value())
				{
					mind.step = mind.agenda.size();
					mind.stepStarted = false;
					mind.gaveUp = true;
					return commands;
				}
				static_cast<void>(IndividualActionMirror(senses, random));
			}
			return commands;
		}
		if (step.kind == Step::Kind::PracticeDance && senses.bodyPlaying)
		{
			return commands;
		}
		mind.stepStarted = true;
		mind.stepSeconds = 0.0f;
		if (step.kind == Step::Kind::WaitUntilFree)
		{
			// Its first look at the body is on the turn it starts; it pulls no face
			mind.bodyWasFree = !senses.bodyBusy;
			return commands;
		}
		if (step.kind == Step::Kind::TurnToFacePoint)
		{
			// Right on the point, or facing it to within an eighth of a right angle (that eighth itself included), it
			// has no need to turn
			constexpr float k_OnThePoint = 0.1f;
			constexpr float k_FacingWithin = std::numbers::pi_v<float> / 8.0f;
			const auto offset = step.movement.point - senses.position;
			mind.turnAsked = true;
			if (glm::length(offset) >= k_OnThePoint &&
			    std::abs(affine::WrapAngle(creature_locomotion::HeadingOf(offset) - senses.heading)) > k_FacingWithin)
			{
				commands.move = step.movement;
				mind.turnAsked = !senses.bodyBusy;
			}
			return commands;
		}
		if (step.kind == Step::Kind::ClearObjectToActOn)
		{
			commands.clearObjectToActOn = true;
			FinishStep(mind);
			return commands;
		}
		if (step.kind == Step::Kind::ClearObjectToUse)
		{
			commands.clearObjectToUse = true;
			FinishStep(mind);
			return commands;
		}
		if (step.kind == Step::Kind::CoolDown)
		{
			commands.coolDown = true;
			FinishStep(mind);
			return commands;
		}
		// Its eyes stop their sweep until it stops what it is doing: the head looks about on this one turn, and the
		// next step starts on the next
		if (step.kind == Step::Kind::StopLooking)
		{
			mind.lookingOff = true;
			commands.lookAbout = true;
			FinishStep(mind);
			return commands;
		}
		// Each step pulls the face it is meant to as it starts, held for as long as the face goes with
		commands.face = PullFace(mind, step.face, senses, random);
		if (mind.eyesToClear)
		{
			commands.eyes = Eyes::Normal;
			mind.eyesHeld = false;
			mind.eyesToClear = false;
		}
		if (step.flutterEyelids)
		{
			// Its eyes go back to their usual blinking once it takes up something else
			commands.blinkIntervalMs = k_FlutterBlinkIntervalMs;
			mind.eyesHeld = true;
		}
		// A step with the stoned look, whatever it does, makes the eyes stoned as it starts, and they stay so until it
		// stops what it does, as the game's stoned look leaves them
		if (step.heldEyes == Eyes::Stoned && !step.sleepyEyes)
		{
			commands.eyes = Eyes::Stoned;
			mind.eyesHeld = true;
		}
		switch (step.kind)
		{
		case Step::Kind::Action:
			commands.playOnce = step.animation;
			commands.mirrored = IndividualActionMirror(senses, random);
			// Just woken or frightened, it looks about as it plays, as the game's just-woken and frightened looks do
			commands.lookAbout = (step.sleepyEyes || step.frightenedLook) && !step.gaze.has_value();
			if (step.sleepyEyes)
			{
				commands.eyes = Eyes::Sleepy;
			}
			else if (step.heldEyes != Eyes::Unchanged)
			{
				commands.eyes = step.heldEyes;
			}
			break;
		case Step::Kind::Static:
			commands.startSequence = step.sequence;
			commands.holdLoop = step.holdLoop;
			// The turns that the rest or the sleep tried to start count, and the turn that it starts counts too
			mind.restTurns = 1;
			mind.watchTurns = 0;
			if (mind.startTry.has_value() && mind.startTry->serial == mind.serial && mind.startTry->step == mind.step)
			{
				mind.restTurns += mind.startTry->turns;
			}
			// A hold in whole turns is counted from the next
			if (step.heldInTurns)
			{
				mind.heldTurns = HeldTurns(step.seconds, senses.turnsPerSecond);
			}
			// Only a step that may be mirrored draws for it, so that the others keep their draws
			if (step.mirrorAtRandom)
			{
				// unmirrored on a body a script set to real time, the side drawn all the same; a faint falls to the side
				// drawn whatever its speed
				commands.mirrored = random(2) == 1 && (step.faint || !senses.realSpeed);
			}
			commands.fainted = step.faint;
			if (step.faint)
			{
				mind.outCold = true;
			}
			if (step.closedEyes)
			{
				// a faint with the stoned look falls with its eyes stoned, as the game's look sets them each turn
				if (!SleepsWithItsBody(step) && step.heldEyes != Eyes::Stoned)
				{
					commands.eyes = Eyes::Closed;
				}
				// Asleep or out cold, it pulls no face
				commands.face.reset();
				commands.relaxFace = true;
			}
			break;
		case Step::Kind::Move:
			commands.move = step.movement;
			mind.turnAsked = !senses.bodyBusy;
			if (step.movement.kind == Movement::Kind::Nearby)
			{
				commands.move->kind = Movement::Kind::ToPoint;
				commands.move->point = senses.position + step.movement.point;
			}
			// The run from the hand is from where the hand is as it starts; without a player there is no run
			if (step.movement.kind == Movement::Kind::FleeFromHand)
			{
				if (senses.fleeHand.has_value())
				{
					commands.move->point = senses.fleeHand->hand;
				}
				else
				{
					commands.move.reset();
				}
			}
			break;
		case Step::Kind::Gesture:
			commands.gesture = static_cast<uint32_t>(step.animation);
			break;
		case Step::Kind::Cast:
			commands.startSequence = step.sequence;
			mind.castDone = false;
			mind.castTurns = 0;
			// The pose starts as a static action does: left to right half the time, unmirrored on a body a script set
			// to real time, the side drawn all the same
			commands.mirrored = random(2) == 1 && !senses.realSpeed;
			break;
		case Step::Kind::Object:
			commands.object = step.order;
			if (step.order.kind == ObjectOrder::Kind::ThrowNearby)
			{
				commands.object->kind = ObjectOrder::Kind::Throw;
				commands.object->point = senses.position + step.order.point;
			}
			// The food out of the sea is made as the step starts, and the step is done: its pick-up is the next step's
			if (step.order.kind == ObjectOrder::Kind::FishFromSea)
			{
				FinishStep(mind);
			}
			break;
		case Step::Kind::LookAtCamera:
			mind.lookTurns = 0;
			// Watching for a set number of turns, its first turn is one of them
			if (step.turns.has_value())
			{
				WatchCameraForTurns(mind, *step.turns, senses, commands);
			}
			break;
		case Step::Kind::Overlay:
			// Nothing starts on top of the body while something already plays there; the step waits for it all the same
			commands.playOverlay = step.animation;
			break;
		case Step::Kind::HealItself:
			commands.healItself = true;
			FinishStep(mind);
			break;
		case Step::Kind::HealThing:
			commands.healThing = step.object;
			FinishStep(mind);
			break;
		case Step::Kind::Face:
			// The face is held for the step's seconds, and the next step starts on the next turn
			if (const auto face = creature_face::FaceOf(step.animation))
			{
				commands.face =
				    creature_face::Request {.face = *face, .milliseconds = step.seconds * 1000.0f, .cue = step.face};
			}
			commands.effect = step.effect;
			FinishStep(mind);
			break;
		case Step::Kind::FollowCamera:
			// The time is counted in whole turns from the next
			mind.followCameraTurns = static_cast<uint32_t>(step.seconds * static_cast<float>(senses.turnsPerSecond));
			break;
		case Step::Kind::WatchHand:
			// Its first turn is one of those it watches for
			mind.watchTurns = 0;
			WatchHand(mind, step, senses, random, commands);
			break;
		case Step::Kind::FollowHand:
			// The time is set as the step starts, and the hand is followed from the next turn
			mind.followHandTurns = creature_player_attention::FollowHandTurns(senses.turnsPerSecond);
			break;
		case Step::Kind::WatchPlayer:
			WatchPlayer(mind, senses, commands);
			break;
		case Step::Kind::StopMoving:
			commands.brakeToStop = true;
			break;
		case Step::Kind::Dance:
			StartDanceStep(mind, step, senses, commands);
			break;
		case Step::Kind::PracticeDance:
			commands.startDance = creature_dance::k_PracticeMoveMs;
			mind.danceTurns = static_cast<uint32_t>(step.seconds * static_cast<float>(creature_dance::k_TurnsPerSecond));
			break;
		case Step::Kind::RaiseTotem:
		case Step::Kind::LowerTotem:
			// The totem starts to move on the next turn
			break;
		case Step::Kind::MakeDisciple:
			commands.makeDisciple = step.object;
			commands.effect = step.effect;
			FinishStep(mind);
			break;
		case Step::Kind::Kiss:
			commands.kiss = Commands::KissOrder {.other = step.object};
			break;
		case Step::Kind::WatchFlying:
			// Its first turn is one of those it watches for
			mind.watchTurns = 0;
			WatchFlying(mind, senses, random);
			break;
		case Step::Kind::FollowInteresting:
			// Its first turn is one of those it follows for
			mind.watchTurns = 0;
			mind.followEnding = false;
			FollowInteresting(mind, step, senses, random, commands);
			break;
		case Step::Kind::Inspect:
		{
			// The time is picked as the step starts, and counted in whole turns from the next
			const auto extra =
			    static_cast<float>(random(game_random::k_FloatRandRange)) * step.extraSeconds * game_random::FloatRandScale();
			mind.inspectTurns = static_cast<uint32_t>((extra + step.seconds) * static_cast<float>(senses.turnsPerSecond));
			break;
		}
		// The steps of a joint action are done as they start. When the other creature refuses to be the partner, the
		// mind's owner gives up the rest of the agenda.
		case Step::Kind::RequestPartner:
			if (step.object.has_value())
			{
				commands.requestPartner = Commands::PartnerRequest {.creature = *step.object, .kind = step.request};
			}
			FinishStep(mind);
			break;
		case Step::Kind::Order:
			if (step.object.has_value() && step.ordered != nullptr)
			{
				commands.order = Commands::PartnerOrder {.partner = *step.object, .step = step.ordered};
			}
			FinishStep(mind);
			break;
		case Step::Kind::Demobilise:
		case Step::Kind::Remobilise:
			if (step.object.has_value())
			{
				commands.demobilise = std::pair {*step.object, step.kind == Step::Kind::Demobilise};
			}
			FinishStep(mind);
			break;
		case Step::Kind::WaitForStill:
			// The step looks at the object on the turn that it starts too
			if (!senses.objectMoving)
			{
				FinishStep(mind);
			}
			break;
		case Step::Kind::WaitForFree:
			// Its turns are counted from the next
			mind.watchTurns = 0;
			break;
		case Step::Kind::RenderImmobile:
			// It waits while the thing flies, from the turn it starts
			if (!senses.objectFlying)
			{
				commands.renderImmobile = step.object;
				FinishStep(mind);
			}
			break;
		case Step::Kind::Apply:
			commands.effect = step.effect;
			FinishStep(mind);
			break;
		case Step::Kind::ApplyDesire:
			// The step does not end by itself: the new plan takes the place of the agenda, and with no plan the agenda
			// stops. Without a thing to apply the desire to, the rest of the agenda is given up.
			if (step.object.has_value())
			{
				commands.applyDesire = Commands::DesireOn {.desire = step.desire, .thing = *step.object};
			}
			else
			{
				mind.step = mind.agenda.size();
				mind.stepStarted = false;
				mind.gaveUp = true;
			}
			break;
		case Step::Kind::SwapMind:
			commands.playOnce = step.animation;
			commands.mirrored = IndividualActionMirror(senses, random);
			commands.startSwapBeam = true;
			break;
		case Step::Kind::WaitForSpellsToWearOff:
			// Never started: it is done before it would start
			break;
		case Step::Kind::CommunicateToPlayer:
			commands.holdBackShowingState = true;
			if (!senses.communicated.has_value())
			{
				// Nothing to show: the rest of the agenda is given up
				mind.step = mind.agenda.size();
				mind.stepStarted = false;
				mind.gaveUp = true;
				break;
			}
			commands.playOnce = *senses.communicated;
			commands.mirrored = IndividualActionMirror(senses, random);
			break;
		case Step::Kind::Shatter:
			commands.shatter = step.object;
			FinishStep(mind);
			break;
		case Step::Kind::Repair:
			commands.repair = step.object;
			FinishStep(mind);
			break;
		case Step::Kind::Build:
			commands.build = step.object;
			FinishStep(mind);
			break;
		case Step::Kind::UseUp:
			commands.useUp = step.object;
			FinishStep(mind);
			break;
		case Step::Kind::UseUpHeld:
			commands.useUpHeld = true;
			FinishStep(mind);
			break;
		case Step::Kind::Fight:
			// Without the other creature, the rest of the agenda is no use
			if (step.object.has_value())
			{
				commands.fight = *step.object;
				commands.fightTaunts = step.taunts;
			}
			else
			{
				mind.step = mind.agenda.size();
				mind.stepStarted = false;
				mind.gaveUp = true;
			}
			break;
		case Step::Kind::Teleport:
			// A refused jump gives up the rest of the agenda, and a jump gives the creature a new plan
			commands.teleport = step.object;
			break;
		case Step::Kind::Transported:
			// The count of the fade out, which starts on the next turn
			mind.carryTurns = CarryTurns(senses.turnsPerSecond);
			mind.carryFadingIn = false;
			break;
		case Step::Kind::StopTeleportControl:
			commands.stopTeleportControl = true;
			break;
		case Step::Kind::Observe:
			commands.effect = Effect::Observed;
			commands.effectObject = step.object;
			break;
		case Step::Kind::Wait:
			// The wait counts its first turn too
			mind.watchTurns = 0;
			CountWaitTurn(mind, step, senses);
			break;
		case Step::Kind::WaitInMap:
		case Step::Kind::TurnToFacePoint:
		case Step::Kind::ClearObjectToActOn:
		case Step::Kind::ClearObjectToUse:
		case Step::Kind::WaitUntilFree:
		case Step::Kind::CoolDown:
		case Step::Kind::StopLooking:
			break;
		}
		return commands;
	}

	mind.stepSeconds += senses.seconds;
	switch (step.kind)
	{
	case Step::Kind::ClearObjectToActOn:
	case Step::Kind::ClearObjectToUse:
	case Step::Kind::HealItself:
	case Step::Kind::Face:
	case Step::Kind::CoolDown:
	case Step::Kind::StopLooking:
	case Step::Kind::RequestPartner:
	case Step::Kind::Order:
	case Step::Kind::Demobilise:
	case Step::Kind::Remobilise:
	case Step::Kind::Shatter:
	case Step::Kind::Repair:
	case Step::Kind::Build:
	case Step::Kind::UseUp:
	case Step::Kind::UseUpHeld:
	case Step::Kind::Observe:
		// Done as it starts
		FinishStep(mind);
		break;
	case Step::Kind::FollowCamera:
		FollowCamera(mind, step, senses, commands);
		break;
	case Step::Kind::WatchHand:
		WatchHand(mind, step, senses, random, commands);
		break;
	case Step::Kind::FollowHand:
		FollowHand(mind, senses, commands);
		break;
	case Step::Kind::WatchPlayer:
		WatchPlayer(mind, senses, commands);
		break;
	case Step::Kind::WatchFlying:
		WatchFlying(mind, senses, random);
		break;
	case Step::Kind::FollowInteresting:
		FollowInteresting(mind, step, senses, random, commands);
		break;
	case Step::Kind::Inspect:
		// Each turn of the look, what each of the two would do about the other is weighed first
		commands.weighCreature = step.object;
		if (mind.inspectTurns > 0)
		{
			--mind.inspectTurns;
		}
		if (mind.inspectTurns == 0)
		{
			commands.effect = Effect::Inspected;
			commands.effectObject = step.object;
			FinishStep(mind);
		}
		break;
	case Step::Kind::WaitForSpellsToWearOff:
		// Never started: it is done before it would start
		break;
	case Step::Kind::SwapMind:
		// From the turn after the beam starts it takes on the shape, done once it has, whether or not the action has
		// played out
		if (senses.swap.settled)
		{
			FinishStep(mind);
		}
		else
		{
			commands.easeSwap = true;
		}
		break;
	case Step::Kind::TurnToFacePoint:
		// A turn asked while the body moved was refused, its walk braking: it is asked again each turn until the body
		// stands to take it. Done once the turn is over, or on the turn after its start when it had no need to turn
		if (!mind.turnAsked)
		{
			commands.move = step.movement;
			mind.turnAsked = !senses.bodyBusy;
		}
		else if (!senses.moving)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::LookAtCamera:
	{
		if (step.turns.has_value())
		{
			WatchCameraForTurns(mind, *step.turns, senses, commands);
			break;
		}
		// In the game's order: without a player it is done; right on the camera along the ground it is done; more
		// than a right angle off, it turns to it; then its five whole seconds, a camera farther than a hundred metres
		// through the air, and the player's hand still for more than five seconds of turns, end it
		constexpr float k_OnTheCamera = 0.1f;
		constexpr float k_CameraFarthest = 100.0f;
		constexpr uint32_t k_LookSeconds = 5;
		// A step that gives its own seconds looks that many whole seconds
		const uint32_t lookSeconds = step.seconds > 0.0f ? static_cast<uint32_t>(step.seconds) : k_LookSeconds;
		++mind.lookTurns;
		if (!senses.hasPlayer || !senses.camera.has_value())
		{
			FinishStep(mind);
			break;
		}
		if (glm::length(senses.position - *senses.camera) < k_OnTheCamera)
		{
			FinishStep(mind);
			break;
		}
		const auto off = affine::WrapAngle(creature_locomotion::HeadingOf(*senses.camera - senses.position) - senses.heading);
		if (std::abs(off) > std::numbers::pi_v<float> / 2.0f)
		{
			commands.move = Movement {.kind = Movement::Kind::TurnToFace, .point = *senses.camera, .whenFree = true};
		}
		if ((senses.turnsPerSecond != 0 && mind.lookTurns / senses.turnsPerSecond > lookSeconds) ||
		    senses.cameraDistance > k_CameraFarthest || senses.handStillTurns > senses.turnsPerSecond * k_LookSeconds)
		{
			FinishStep(mind);
		}
		break;
	}
	case Step::Kind::Overlay:
		if (!senses.overlayPlaying)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::StopMoving:
		if (!senses.bodyBusy)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::WaitForStill:
		if (!senses.objectMoving)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::WaitForFree:
		// The step's turns count down first; only then is the object's body looked at
		++mind.watchTurns;
		if (mind.watchTurns > step.turns.value_or(0) && !senses.objectBusy)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::RenderImmobile:
		if (!senses.objectFlying)
		{
			commands.renderImmobile = step.object;
			FinishStep(mind);
		}
		break;
	case Step::Kind::Dance:
		DanceStepTurn(mind, step, senses, commands, random);
		break;
	case Step::Kind::PracticeDance:
		if (mind.danceTurns > 0)
		{
			--mind.danceTurns;
		}
		// The dance alone ends its action, which stops the dance
		if (mind.danceTurns == 0)
		{
			commands.endDance = true;
			FinishStep(mind);
		}
		break;
	case Step::Kind::RaiseTotem:
	case Step::Kind::LowerTotem:
	{
		if (!senses.totemShare.has_value() || !step.object.has_value())
		{
			// No town to worship: the rest of the agenda is no use without it
			mind.step = mind.agenda.size();
			mind.stepStarted = false;
			mind.gaveUp = true;
			break;
		}
		const auto turn = creature_town_help::MoveTotemTurn(*senses.totemShare, step.kind == Step::Kind::RaiseTotem);
		commands.totem = Commands::TotemShare {.totem = *step.object, .share = turn.share};
		if (turn.done)
		{
			commands.effect = step.effect;
			FinishStep(mind);
		}
		break;
	}
	case Step::Kind::MakeDisciple:
		FinishStep(mind);
		break;
	case Step::Kind::Kiss:
		if (!senses.bodyBusy)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::Apply:
	case Step::Kind::HealThing:
		FinishStep(mind);
		break;
	case Step::Kind::ApplyDesire:
	case Step::Kind::Teleport:
		break;
	case Step::Kind::Transported:
	{
		const auto carry = StepCarry(mind.carryTurns, mind.carryFadingIn, senses.turnsPerSecond);
		commands.teleportFizz = carry.fizz;
		if (carry.arrive)
		{
			commands.teleportArrive = step.movement.point;
		}
		if (carry.done)
		{
			FinishStep(mind);
		}
		break;
	}
	case Step::Kind::StopTeleportControl:
		commands.stopTeleportControl = true;
		FinishStep(mind);
		break;
	case Step::Kind::Fight:
		// The mind thinks again only once the creature is out of its fight and back on its feet. A fight that is the last
		// step of the agenda achieved the plan's aim
		commands.achievedAim = mind.step + 1 == mind.agenda.size();
		FinishStep(mind);
		break;
	case Step::Kind::Wait:
		commands.lookAbout = !step.gaze.has_value() && !step.staysDown;
		CountWaitTurn(mind, step, senses);
		break;
	case Step::Kind::WaitUntilFree:
		// Done on the turn after the body was first seen free
		if (mind.bodyWasFree)
		{
			FinishStep(mind);
		}
		else
		{
			mind.bodyWasFree = !senses.bodyBusy;
		}
		break;
	case Step::Kind::WaitInMap:
		if (!senses.objectInMap.has_value())
		{
			// What it waited for is gone: the rest of the agenda is no use without it
			mind.step = mind.agenda.size();
			mind.stepStarted = false;
			mind.gaveUp = true;
		}
		else if (*senses.objectInMap)
		{
			FinishStep(mind);
		}
		break;
	case Step::Kind::CommunicateToPlayer:
	case Step::Kind::Action:
		commands.lookAbout = (step.sleepyEyes || step.frightenedLook) && !step.gaze.has_value();
		if (!senses.bodyBusy)
		{
			// Eyes the action held go back as it ends; sleepy and stoned eyes stay until it stops what it does, as the
			// game's
			if (!step.sleepyEyes && !step.frightenedLook && step.heldEyes != Eyes::Unchanged && step.heldEyes != Eyes::Stoned)
			{
				commands.eyes = Eyes::Normal;
			}
			if (step.effect != Effect::None)
			{
				commands.effect = step.effect;
			}
			FinishStep(mind);
		}
		break;
	case Step::Kind::Static:
	{
		commands.lookAbout = senses.bodyLooping && !step.closedEyes;
		// Each turn of the rest its fire stops, until it starts to get up
		if (step.untilBetter && !mind.sitEnding)
		{
			++mind.restTurns;
			commands.coolDown = true;
		}
		if (step.faint && step.liesOn)
		{
			// Done on the first turn it is seen lying: it lies on into the next step
			if (senses.bodyLooping)
			{
				FinishStep(mind);
			}
			break;
		}
		if (step.faint && !step.staysDown)
		{
			// The creature gets up on the first turn that it is seen lying, or when told to wake: it does not wait, its
			// life is not changed and it is still out cold. Its eyes open as it starts to get up. The step then never
			// ends, whatever the body does, so the creature stays on it once it is up
			if (!mind.sitEnding && (senses.bodyLooping || mind.wakeWanted))
			{
				commands.endSit = true;
				commands.eyes = Eyes::Normal;
				mind.sitEnding = true;
				mind.wakeWanted = false;
			}
			break;
		}
		const bool better = senses.better && mind.restTurns > k_FewestRestTurns;
		// A hold in whole turns takes one off each turn until its end is asked for, the body free or not. Any other
		// timed pose counts its whole turns from the turn after it starts, the body free or not.
		bool heldEnough = false;
		if (step.heldInTurns)
		{
			heldEnough = !mind.sitEnding && CountHeldTurn(mind.heldTurns);
		}
		else if (!step.untilBetter && !step.untilRested && !mind.sitEnding)
		{
			++mind.watchTurns;
			heldEnough = StaticTimeUp(mind.watchTurns, step.seconds);
		}
		const bool done = mind.wakeWanted || (step.untilBetter ? better : step.untilRested ? senses.rested : heldEnough);
		// A sleep goes by its rest alone, not by the body: a body stopped before the creature is rested (as the hand's
		// hold stops it) leaves it asleep on its feet, its eyes opened by its body's end, until it is rested or told to
		// wake
		if (senses.bodyBusy)
		{
			mind.sleepStarted = true;
		}
		if (!senses.bodyBusy && step.untilRested && !mind.sitEnding && !done)
		{
			// A body that never took up the sleep is asked again each turn until it does, as the game's sleep starts
			if (!mind.sleepStarted)
			{
				commands.startSequence = step.sequence;
				commands.holdLoop = step.holdLoop;
			}
			break;
		}
		if (!senses.bodyBusy)
		{
			if (step.closedEyes && !SleepsWithItsBody(step))
			{
				commands.eyes = Eyes::Normal;
			}
			// The body played the whole sequence before its time was up: it still takes effect. The rest takes effect
			// once the creature is up
			if (!mind.sitEnding || step.untilBetter)
			{
				commands.effect = step.effect;
			}
			FinishStep(mind);
		}
		// A faint is ended only once the creature lies: its fall, slow for a big creature, can outlast its time
		else if (!mind.sitEnding && done && (!step.holdLoop || senses.bodyLooping))
		{
			commands.endSit = true;
			if (!step.untilBetter)
			{
				commands.effect = step.effect;
			}
			mind.sitEnding = true;
			mind.wakeWanted = false;
		}
		break;
	}
	case Step::Kind::Object:
		if (senses.hands == HandsState::Done)
		{
			commands.effect = step.effect;
			if (step.effect == Effect::TookFromHand)
			{
				commands.effectObject = step.order.object;
			}
			FinishStep(mind);
		}
		else if (senses.hands != HandsState::Busy)
		{
			// It couldn't, or was stopped: the rest of the agenda is no use without it
			mind.step = mind.agenda.size();
			mind.stepStarted = false;
			mind.gaveUp = true;
		}
		break;
	case Step::Kind::Cast:
		if (!mind.castDone)
		{
			// The miracle is cast as the loop of the pose begins, and held from the next turn for the step's seconds in
			// the game's whole turns, the fraction dropped
			if (senses.bodyLooping)
			{
				commands.cast = step.cast;
				mind.castDone = true;
				mind.castTurns = static_cast<uint32_t>(step.seconds * static_cast<float>(senses.turnsPerSecond));
			}
			else if (!senses.bodyBusy)
			{
				// The pose ended before it could cast
				mind.step = mind.agenda.size();
				mind.stepStarted = false;
				mind.gaveUp = true;
			}
		}
		else if (mind.castTurns > 0)
		{
			--mind.castTurns;
		}
		else
		{
			// Its time up, it lets the miracle go and ends the pose, done once the end has played
			if (!mind.sitEnding)
			{
				commands.releaseCast = true;
				commands.endSit = true;
				mind.sitEnding = true;
			}
			if (!senses.bodyBusy)
			{
				FinishStep(mind);
			}
		}
		break;
	case Step::Kind::Gesture:
	case Step::Kind::Move:
		if (step.kind == Step::Kind::Gesture || IsSubMove(step.movement.kind))
		{
			if (senses.subMove == SubMove::Done)
			{
				// Done, its step's effect, if any, takes place, as a walk's does
				FinishWalk(mind, step, commands);
			}
			else if (senses.subMove == SubMove::Failed)
			{
				mind.step = mind.agenda.size();
				mind.stepStarted = false;
				mind.gaveUp = true;
			}
			break;
		}
		// Facing down the slope is done once the body is free: the turn over and no action playing. Asked while the body
		// moved, the turn was refused, its walk braking, and is asked again each turn until the body stands to take it
		if (step.movement.kind == Movement::Kind::FaceDownSlope)
		{
			if (!mind.turnAsked)
			{
				commands.move = step.movement;
				mind.turnAsked = !senses.bodyBusy;
			}
			else if (!senses.bodyBusy)
			{
				FinishStep(mind);
			}
			break;
		}
		// The run from the hand is done on the first turn after its start that the body plays no action, the run going
		// on, and at once without a player. Far enough from the hand then, it has achieved the plan's aim
		if (step.movement.kind == Movement::Kind::FleeFromHand)
		{
			if (!senses.fleeHand.has_value())
			{
				FinishStep(mind);
			}
			else if (!senses.bodyPlaying)
			{
				if (senses.fleeHand->beyondRunAway)
				{
					commands.achievedAim = true;
				}
				FinishWalk(mind, step, commands);
			}
			break;
		}
		// A turn to face a point asked while the body moved was refused, its walk braking: it is asked again each turn
		// until the body stands to take it
		if (step.movement.kind == Movement::Kind::TurnToFace && !mind.turnAsked)
		{
			commands.move = step.movement;
			mind.turnAsked = !senses.bodyBusy;
			break;
		}
		// Done once it has arrived or given up. A walk that counts the action as done says so then
		if (!senses.moving)
		{
			FinishWalk(mind, step, commands);
		}
		break;
	}
	return commands;
}
