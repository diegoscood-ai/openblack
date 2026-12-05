/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureExplorationAgendas.h"

#include "Common/GameAngle.h"
#include "Creature/CreatureDance.h"
#include "Creature/CreatureEmoteAgendas.h"
#include "Creature/CreatureLayers.h"

using namespace openblack;
using namespace openblack::creature_exploration;
using creature_face::Cue;
using creature_mind::Effect;
using creature_mind::Gaze;
using creature_mind::Movement;
using creature_mind::ObjectOrder;
namespace animations = openblack::creature_layers::animations;

namespace
{
/// A game angle is a full turn in this many steps
constexpr uint32_t k_FullTurn = 0x800;

/// The creature walks to a place, with the look of the walk there
Step GoTo(glm::vec2 place, float within)
{
	return {.kind = Step::Kind::Move,
	        .movement = {.kind = Movement::Kind::ToPoint, .point = place, .maxDistance = within},
	        .gaze = Gaze {.point = glm::vec3 {place.x, 0.0f, place.y}, .goingTowards = true}};
}

/// The creature turns to a place on the land. It looks at the place at the level of the sea.
Step TurnTo(glm::vec2 place)
{
	return {.kind = Step::Kind::Move,
	        .movement = {.kind = Movement::Kind::TurnToFace, .point = place},
	        .gaze = Gaze {.point = glm::vec3 {place.x, 0.0f, place.y}}};
}

Step PointAt(glm::vec2 place)
{
	return {.kind = Step::Kind::Object,
	        .order = {.kind = ObjectOrder::Kind::PointAt, .point = place, .pointHeight = 0.0f, .seconds = k_PointSeconds},
	        .gaze = Gaze {.point = glm::vec3 {place.x, 0.0f, place.y}}};
}
} // namespace

std::array<glm::vec2, k_RidgePoints> creature_exploration::RidgePoints(glm::vec2 hill)
{
	std::array<glm::vec2, k_RidgePoints> points {};
	for (uint32_t i = 0; i < k_RidgePoints; ++i)
	{
		const auto angle = static_cast<uint16_t>((i * k_FullTurn) / k_RidgePoints);
		points.at(i) =
		    hill + glm::vec2 {game_math::GetXByAngle(angle, k_RidgeRadius), game_math::GetZByAngle(angle, k_RidgeRadius)};
	}
	return points;
}

std::vector<Step> creature_exploration::GoToHillAndLook(glm::vec2 hill, float height)
{
	return {GoTo(hill, k_LookFromHeights * height)};
}

std::vector<Step> creature_exploration::GoToHillAndWalkAlongRidge(glm::vec2 hill, float height)
{
	std::vector<Step> agenda {GoTo(hill, k_ExploreHeights * height)};
	agenda.back().effect = Effect::Completed;
	// the walk to the hill is the action's main step
	agenda.back().main = true;
	for (const auto point : RidgePoints(hill))
	{
		agenda.push_back(GoTo(point, k_LookFromHeights * height));
	}
	return agenda;
}

std::vector<Step> creature_exploration::Explore(glm::vec2 place, float height)
{
	return {GoTo(place, k_ExploreHeights * height)};
}

std::vector<Step> creature_exploration::SitDownOnBeach(glm::vec2 place, glm::vec2 sea, float height, const Random& random)
{
	auto walk = GoTo(place, height);
	walk.face = Cue::Smile;
	const float sit = k_BeachSitSeconds + creature_emote::FloatRandom(random, k_BeachSitExtraSeconds);
	return {
	    walk,
	    TurnTo(sea),
	    {.kind = Step::Kind::Static,
	     .seconds = sit,
	     .animation = animations::k_Sit,
	     .sequence = {animations::k_StartSit, animations::k_Sit, animations::k_EndSit},
	     .mirrorAtRandom = true},
	};
}

std::vector<Step> creature_exploration::LookAtMountains(glm::vec2 hill, const Random& random)
{
	std::vector<Step> agenda {TurnTo(hill)};
	if (random(k_PointAtMountainsLots) == 0)
	{
		// The action is complete once the creature has pointed, before it turns to the mountains again
		agenda.push_back(PointAt(hill));
		agenda.back().effect = Effect::Completed;
		// the point is the action's main step
		agenda.back().main = true;
	}
	agenda.push_back(TurnTo(hill));
	return agenda;
}

std::vector<Step> creature_exploration::LookOutToSea(glm::vec2 coast, glm::vec2 sea, float height, const Random& random)
{
	std::vector<Step> agenda {GoTo(coast, k_LookFromHeights * height), TurnTo(sea)};
	if (random(k_PointOutToSeaLots) == 0)
	{
		agenda.push_back(PointAt(sea));
	}
	return agenda;
}

std::vector<Step> creature_exploration::LookAtReflection(glm::vec2 sea, glm::vec2 coast, float height, float turnsPerSecond)
{
	const float within = k_ReflectionHeights * height;
	const auto lookDown = [turnsPerSecond](size_t look, Cue face) {
		return Step {.kind = Step::Kind::Wait,
		             .seconds = creature_emote::WholeTurnSeconds(k_ReflectionLookSeconds.at(look), turnsPerSecond),
		             .face = face,
		             .gaze = Gaze {.feet = true}};
	};
	const auto confused = [](bool isMain) {
		return Step {.kind = Step::Kind::Action, .animation = animations::k_Confused, .face = Cue::Amazed, .main = isMain};
	};
	auto toCoast = GoTo(coast, within);
	toCoast.face = Cue::Amazed;
	auto backToSea = GoTo(sea, within);
	backToSea.face = Cue::Amazed;
	return {
	    GoTo(sea, within),
	    lookDown(0, Cue::Puzzled),
	    confused(false),
	    lookDown(1, Cue::Puzzled),
	    toCoast,
	    lookDown(2, Cue::Curiosity),
	    confused(true),
	    backToSea,
	    lookDown(3, Cue::Curiosity),
	    lookDown(4, Cue::Amazed),
	};
}

std::vector<Step> creature_exploration::ThrowInTheSea(std::optional<uint32_t> pickUp, glm::vec2 coast, glm::vec2 sea,
                                                      float height)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		// looking at the thing as it goes to pick it up
		agenda.push_back({.kind = Step::Kind::Object,
		                  .order = {.kind = ObjectOrder::Kind::PickUp, .object = *pickUp},
		                  .gaze = Gaze {.object = *pickUp, .goingTowards = true}});
	}
	auto walk = GoTo(coast, k_LookFromHeights * height);
	walk.face = Cue::Playfulness;
	agenda.push_back(walk);
	// looking at the point of the sea it throws at
	agenda.push_back({.kind = Step::Kind::Object,
	                  .order = {.kind = ObjectOrder::Kind::Throw, .point = sea},
	                  .gaze = Gaze {.point = glm::vec3 {sea.x, 0.0f, sea.y}}});
	return agenda;
}

std::vector<Step> creature_exploration::DanceByTheSea(glm::vec2 coast, glm::vec2 sea, float height)
{
	auto walk = GoTo(coast, height);
	walk.face = Cue::Smile;
	std::vector<Step> agenda {walk, TurnTo(sea)};
	auto dance = creature_dance::PracticeDance();
	for (auto& step : dance)
	{
		step.face = Cue::Playfulness;
	}
	agenda.insert(agenda.end(), dance.begin(), dance.end());
	return agenda;
}
