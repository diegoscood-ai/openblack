/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureKindAgendas.h"

#include <algorithm>

#include "Creature/CreatureEmoteAgendas.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureObjectActions.h"
#include "Creature/CreatureThrow.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace animations = openblack::creature_layers::animations;

namespace
{
/// Picking a thing up, looking at it on the way
Step PickUp(uint32_t thing)
{
	return {.kind = Step::Kind::Object,
	        .order = {.kind = ObjectOrder::Kind::PickUp, .object = thing},
	        .gaze = Gaze {.object = thing, .goingTowards = true}};
}
} // namespace

std::vector<Step> creature_mind::HurlAt(uint32_t thrown, uint32_t target, glm::vec2 targetPoint, float height, bool handFull,
                                        const Random& random)
{
	std::vector<Step> agenda;
	if (!handFull)
	{
		if (random(k_AngryBeforeHurlingLots) == 0)
		{
			agenda.push_back(
			    {.kind = Step::Kind::Action, .animation = animations::k_Angry, .face = creature_face::Cue::Amazed});
		}
		agenda.push_back(PickUp(thrown));
	}
	const Gaze watch {.object = target};
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::ToThrowPosition, .object = target, .maxDistance = height},
	                  .face = creature_face::Cue::Anger,
	                  .gaze = watch});
	// The throw finishes the action, which sees to whichever desire it served
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Throw, .object = target, .point = targetPoint},
	                  .face = creature_face::Cue::Anger,
	                  .gaze = watch,
	                  .main = true});
	return agenda;
}

std::vector<Step> creature_mind::GiveWoodToStore(const std::optional<TreeToTake>& take, uint32_t store, float radius,
                                                 float height)
{
	std::vector<Step> agenda;
	if (take.has_value())
	{
		agenda.push_back({.kind = Step::Kind::Move,
		                  .movement = {.kind = Movement::Kind::ToPoint,
		                               .point = take->point,
		                               .maxDistance = (take->radius + radius) * k_TreeReach}});
		agenda.push_back(PickUp(take->tree));
	}
	const Gaze atStore {.object = store};
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::ToThrowPosition, .object = store, .maxDistance = height},
	                  .face = creature_face::Cue::Compassion,
	                  .gaze = atStore});
	agenda.push_back({.kind = Step::Kind::Move,
	                  .seconds = k_FaceStoreForWoodSeconds,
	                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = store},
	                  .face = creature_face::Cue::Compassion,
	                  .gaze = atStore});
	// the action counted done as a step of its own, then it lets go of the tree as the thing it uses, as the game does
	agenda.push_back({.kind = Step::Kind::Apply, .effect = Effect::Completed});
	agenda.push_back({.kind = Step::Kind::ClearObjectToUse});
	// The throw in is the main step, as the game adds it
	agenda.push_back(
	    {.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::ThrowInStore, .object = store}, .main = true});
	return agenda;
}

std::vector<Step> creature_mind::PracticeThrow(std::optional<uint32_t> pickUp, glm::vec2 from, float height)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
	}
	const auto target = from + glm::vec2(k_PracticeThrowHeights * height);
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Throw, .point = target},
	                  .gaze = Gaze {.point = glm::vec3 {target.x, 0.0f, target.y}, .goingTowards = true}});
	return agenda;
}

std::vector<Step> creature_mind::ThrowToyAt(uint32_t toy, uint32_t target, glm::vec2 targetPoint, float height,
                                            const Random& random)
{
	const bool happyBefore = random(k_HappyAroundToyThrowLots) == 0;
	const bool happyAfter = random(k_HappyAroundToyThrowLots) == 0;
	std::vector<Step> agenda;
	if (happyBefore)
	{
		agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Happy});
	}
	agenda.push_back(PickUp(toy));
	const Gaze watch {.object = target};
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::ToThrowPosition, .object = target, .maxDistance = height},
	                  .face = creature_face::Cue::Anger,
	                  .gaze = watch});
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Throw, .object = target, .point = targetPoint},
	                  .face = creature_face::Cue::Anger,
	                  .gaze = watch,
	                  .main = true});
	if (happyAfter)
	{
		agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Happy});
	}
	return agenda;
}

std::vector<Step> creature_mind::BreakRock(std::optional<uint32_t> pickUp, uint32_t rock, glm::vec2 from, float height)
{
	auto agenda = PracticeThrow(pickUp, from, height);
	agenda.push_back({.kind = Step::Kind::Shatter, .object = rock});
	return agenda;
}

std::vector<Step> creature_mind::StrokeToy(uint32_t toy)
{
	using creature_face::Cue;
	auto pickUp = PickUp(toy);
	pickUp.face = Cue::Compassion;
	return {pickUp,
	        {.kind = Step::Kind::Object,
	         .order = {.kind = ObjectOrder::Kind::Keep, .animation = creature_object_actions::k_StrokeObject},
	         .face = Cue::Compassion,
	         .gaze = Gaze {.object = toy}}};
}

std::vector<Step> creature_mind::StrokeThing(uint32_t thing, bool holdsIt)
{
	using creature_face::Cue;
	std::vector<Step> agenda;
	if (!holdsIt)
	{
		agenda.push_back(PickUp(thing));
	}
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Keep, .animation = creature_object_actions::k_StrokeObject},
	                  .face = Cue::Compassion,
	                  .gaze = Gaze {.object = thing},
	                  .main = true});
	agenda.push_back({.kind = Step::Kind::HealThing, .object = thing, .face = Cue::Compassion});
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Discard, .animation = creature_throw::k_PutDown},
	                  .face = Cue::Compassion});
	return agenda;
}

std::vector<Step> creature_mind::TakeToyHome(uint32_t toy, glm::vec2 home, float height, const Random& random,
                                             std::optional<float> homeAltitude)
{
	using creature_face::Cue;
	auto pickUp = PickUp(toy);
	pickUp.face = Cue::Compassion;
	// Somewhere about home, five either way along each axis
	const float alongX = creature_emote::FloatRandom(random, k_ToyHomeSpread) - (k_ToyHomeSpread * 0.5f);
	const float alongZ = creature_emote::FloatRandom(random, k_ToyHomeSpread) - (k_ToyHomeSpread * 0.5f);
	// Put down where it stands, or tossed away with the toss's clip
	const auto drop = random(k_ToyPutDownLots) >= k_ToyTossedBelow ? ObjectOrder::Kind::PutDown : ObjectOrder::Kind::Discard;
	const auto dropClip = drop == ObjectOrder::Kind::Discard ? creature_throw::k_Discard : 0;
	// On its way there its head has the look of a walk to that place
	const auto place = home + glm::vec2(alongX, alongZ);
	return {pickUp,
	        {.kind = Step::Kind::Move,
	         .movement = {.kind = Movement::Kind::ToPoint,
	                      .point = place,
	                      .maxDistance = std::min(height, k_ToyHomeNearest),
	                      .pointHeight = homeAltitude},
	         .face = Cue::Compassion,
	         .gaze = Gaze {.point = glm::vec3 {place.x, 0.0f, place.y}, .goingTowards = true}},
	        {.kind = Step::Kind::Object, .order = {.kind = drop, .animation = dropClip}, .face = Cue::Compassion}};
}

std::vector<Step> creature_mind::ThrowDie(std::optional<uint32_t> pickUp, uint32_t die, glm::vec2 from, float height,
                                          const Random& random)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
	}
	// It looks where it throws as it turns to throw there
	const auto at = from + glm::vec2(k_DieThrowHeights * height);
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Throw, .point = at},
	                  .gaze = Gaze {.point = glm::vec3 {at.x, 0.0f, at.y}, .goingTowards = true}});
	agenda.push_back({.kind = Step::Kind::WatchFlying,
	                  .object = die,
	                  .face = creature_face::Cue::Amazed,
	                  .gaze = Gaze {.object = die},
	                  .main = true});
	const bool happy = random(k_DieOutcomeLots) > 0;
	agenda.push_back({.kind = Step::Kind::Action, .animation = happy ? animations::k_Happy : animations::k_Sad});
	return agenda;
}

std::vector<Step> creature_mind::ThrowToPlayer(uint32_t toy, glm::vec3 hand, bool handFull)
{
	std::vector<Step> agenda {PickUp(toy)};
	if (!handFull)
	{
		agenda.push_back({.kind = Step::Kind::Object,
		                  .order = {.kind = ObjectOrder::Kind::Throw, .point = {hand.x, hand.z}, .pointHeight = hand.y},
		                  .gaze = Gaze {.hand = true},
		                  .main = true});
	}
	agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Happy});
	return agenda;
}

std::vector<Step> creature_mind::HelpRepairHouse(std::optional<uint32_t> pickUp, uint32_t house, uint32_t tree)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
	}
	// it looks at the house as it goes up to it
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::GoNearObject, .object = house, .maxDistance = 0.0f},
	                  .gaze = Gaze {.object = house, .goingTowards = true}});
	agenda.push_back({.kind = Step::Kind::Move,
	                  .seconds = k_FaceHouseSeconds,
	                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = house},
	                  .gaze = Gaze {.object = house}});
	// Put down where it stands, which plays the putting-down animation
	agenda.push_back({.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::PutDown}});
	agenda.push_back({.kind = Step::Kind::Repair, .object = house, .gaze = Gaze {.object = house}, .main = true});
	agenda.push_back({.kind = Step::Kind::UseUp, .object = tree});
	return agenda;
}

std::vector<Step> creature_mind::KickBallAround(uint32_t ball, const Random& random, float turnsPerSecond)
{
	const Gaze watch {.object = ball};
	// each walk up to the ball looks ahead on the way, then at the ball
	const Step goNear {.kind = Step::Kind::Move,
	                   .movement = {.kind = Movement::Kind::GoNearObject, .object = ball, .maxDistance = 0.0f},
	                   .gaze = Gaze {.object = ball, .goingTowards = true}};
	std::vector<Step> agenda;
	// The count to reach is drawn afresh before every kick, the first one too
	std::optional<size_t> lastPoint;
	for (uint32_t kicks = 0; kicks < k_LeastKicks + random(k_MoreKicksLots); ++kicks)
	{
		agenda.push_back(goNear);
		agenda.push_back({.kind = Step::Kind::Move,
		                  .seconds = k_FaceBallSeconds,
		                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = ball},
		                  .gaze = watch});
		agenda.push_back(goNear);
		agenda.push_back(
		    {.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::Kick, .object = ball}, .gaze = watch});
		if (random(k_PointAfterKickLots) == 0)
		{
			agenda.push_back({.kind = Step::Kind::Object,
			                  .order = {.kind = ObjectOrder::Kind::PointAt, .object = ball, .seconds = k_PointAtBallSeconds},
			                  .face = creature_face::Cue::Smile,
			                  .gaze = watch});
			lastPoint = agenda.size() - 1;
		}
		else
		{
			// 0.4 seconds and a float draw of up to 0.6 more, in whole turns
			const auto seconds = k_WaitAfterKickSeconds + creature_emote::FloatRandom(random, k_WaitAfterKickMoreSeconds);
			agenda.push_back({.kind = Step::Kind::Wait, .seconds = creature_emote::WholeTurnSeconds(seconds, turnsPerSecond)});
		}
	}
	// each point drawn is named the main step as it comes, so the last one drawn is the action's main step
	if (lastPoint.has_value())
	{
		agenda[*lastPoint].main = true;
	}
	if (random(k_HappyAfterKicksLots) == 0)
	{
		agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_Happy});
	}
	return agenda;
}

std::vector<Step> creature_mind::ThrowBallAtGoal(uint32_t ball, glm::vec3 goal, bool handFull, const Random& random)
{
	std::vector<Step> agenda;
	if (!handFull)
	{
		if (random(k_PlayfulBeforeCatchingLots) != 0)
		{
			agenda.push_back({.kind = Step::Kind::Action, .animation = animations::k_FeelPlayful});
		}
		agenda.push_back(PickUp(ball));
	}
	Step toGoal {.kind = Step::Kind::Object,
	             .order = {.kind = ObjectOrder::Kind::Throw, .point = {goal.x, goal.z}, .pointHeight = goal.y}};
	toGoal.main = true;
	agenda.push_back(toGoal);
	return agenda;
}

std::vector<Step> creature_mind::FoulPlayer(uint32_t player)
{
	Step stomp {.kind = Step::Kind::Object,
	            .order = {.kind = ObjectOrder::Kind::Destroy, .object = player},
	            .face = creature_face::Cue::Anger,
	            .gaze = Gaze {.object = player, .goingTowards = true}};
	stomp.main = true;
	return {stomp};
}

std::vector<Step> creature_mind::GetHigh(std::optional<uint32_t> pickUp, uint32_t eaten)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
	}
	agenda.push_back(
	    {.kind = Step::Kind::Object, .effect = Effect::Eat, .order = {.kind = ObjectOrder::Kind::Eat, .object = eaten}});
	return agenda;
}

std::vector<Step> creature_mind::BecomeHigh(const std::function<std::optional<HighSeat>()>& findSeat, const Random& random,
                                            const std::function<float(float)>& randomFloat)
{
	using creature_face::Cue;
	const Gaze camera {.camera = true};
	const auto action = [](size_t animation, Cue face = Cue::None) {
		return Step {.kind = Step::Kind::Action, .animation = animation, .face = face, .heldEyes = Eyes::Stoned};
	};
	std::vector<Step> agenda;
	agenda.push_back({.kind = Step::Kind::LookAtCamera, .seconds = k_HighWatchSeconds, .face = Cue::Amazed, .gaze = camera});
	agenda.push_back({.kind = Step::Kind::Overlay, .animation = animations::k_Talk, .flutterEyelids = true});
	agenda.push_back(
	    {.kind = Step::Kind::LookAtCamera, .seconds = k_HighStaredSeconds, .face = Cue::Smile, .heldEyes = Eyes::Stoned});
	agenda.push_back({.kind = Step::Kind::Wait, .seconds = k_HighWaitSeconds, .face = Cue::Smile, .gaze = camera});
	agenda.push_back(action(k_HighDazed));
	if (random(k_HighChanceLots) == 0)
	{
		agenda.push_back(action(animations::k_Happy));
	}
	agenda.push_back(action(k_HighConfused, Cue::Amazed));
	agenda.push_back({.kind = Step::Kind::Wait, .seconds = k_HighPauseSeconds, .face = Cue::Smile, .gaze = camera});
	if (random(k_HighChanceLots) == 0)
	{
		agenda.push_back(action(k_HighDazedAgain, Cue::Amazed));
	}
	agenda.push_back(action(k_HighConfused, Cue::Amazed));
	if (random(k_HighChanceLots) == 0)
	{
		if (const auto seat = findSeat())
		{
			agenda.push_back(
			    {.kind = Step::Kind::Move,
			     .movement = {.kind = Movement::Kind::ToPoint, .point = seat->place, .maxDistance = seat->radius}});
			// It sits down mirrored half the time
			agenda.push_back({.kind = Step::Kind::Static,
			                  .seconds = k_HighSitSeconds + randomFloat(k_HighSitExtraSeconds),
			                  .sequence = {animations::k_StartSit, animations::k_Sit, animations::k_EndSit},
			                  .mirrorAtRandom = true,
			                  .face = Cue::Sad,
			                  .heldEyes = Eyes::Stoned});
		}
		agenda.push_back(action(k_HighSitDazed));
		agenda.push_back(
		    {.kind = Step::Kind::Action, .animation = k_HighFrightened, .face = Cue::Frightened, .heldEyes = Eyes::Wide});
		agenda.push_back(
		    {.kind = Step::Kind::Action, .animation = random(k_HighChanceLots) == 0 ? k_HighSitDazed : k_HighLastDazed});
	}
	agenda.push_back({.kind = Step::Kind::LookAtCamera, .seconds = k_HighWatchSeconds, .face = Cue::Amazed, .gaze = camera});
	agenda.push_back({.kind = Step::Kind::Overlay, .animation = animations::k_Talk, .heldEyes = Eyes::Stoned});
	agenda.push_back(action(k_HighDazed));
	return agenda;
}

std::vector<Step> creature_mind::PlantTreeBy(std::optional<uint32_t> tree, uint32_t by)
{
	std::vector<Step> agenda;
	if (tree.has_value())
	{
		agenda.push_back(PickUp(*tree));
	}
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::GoNearObject, .object = by, .maxDistance = 0.0f},
	                  .gaze = Gaze {.object = by, .goingTowards = true}});
	agenda.push_back({.kind = Step::Kind::Move,
	                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = by},
	                  .gaze = Gaze {.object = by}});
	// Put down where it stands, which plays the putting-down animation
	agenda.push_back({.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::PutDown}});
	return agenda;
}
