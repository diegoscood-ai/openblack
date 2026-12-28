/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureRestAndHome.h"

#include <cmath>

#include <algorithm>

#include <glm/geometric.hpp>

#include "Common/X87Vector.h"
#include "Creature/CreatureCastAgenda.h"
#include "Creature/CreatureLayers.h"

using namespace openblack;
using namespace openblack::creature_mind;
namespace x87 = openblack::game_math::x87;
namespace animations = openblack::creature_layers::animations;

namespace
{
/// The dazed look about after a rest, with sleepy eyes and a grimace
Step GetUpDazed()
{
	return {.kind = Step::Kind::Action,
	        .animation = animations::k_Confused,
	        .sleepyEyes = true,
	        .face = creature_face::Cue::Grimace};
}

/// Walking, or running, to within a distance of a point, with the look of a walk there
Step WalkTo(glm::vec2 point, float within, bool run = false)
{
	return {.kind = Step::Kind::Move,
	        .movement = {.kind = Movement::Kind::ToPoint, .point = point, .run = run, .maxDistance = within},
	        .gaze = Gaze {.point = glm::vec3 {point.x, 0.0f, point.y}, .goingTowards = true}};
}

Step FaceDownSlope()
{
	return {.kind = Step::Kind::Move, .movement = {.kind = Movement::Kind::FaceDownSlope}};
}
} // namespace

bool creature_mind::NothingFrighteningNear(float height, std::span<const float> otherCreatures)
{
	const auto reach = height * k_FrighteningHeights;
	return std::ranges::none_of(otherCreatures, [reach](float distance) { return distance < reach; });
}

bool creature_mind::FarFromHome(float homeDistance)
{
	return homeDistance > k_NearHome;
}

bool creature_mind::NotTooFarFromHome(bool hasTemple, float homeDistance)
{
	return hasTemple && homeDistance < k_FurthestFromHome;
}

bool creature_mind::MaySleepOnTheSpot(bool leashed, bool hasTemple, std::optional<float> homeDistance)
{
	// A distance that is no number is not further
	return leashed || !hasTemple || !homeDistance.has_value() || *homeDistance > k_NearestToSleepAway;
}

bool creature_mind::IsBetter(float life, float exhaustion)
{
	return !(life < 1.0f) && !(exhaustion > 0.0f);
}

Step creature_mind::RestStep()
{
	return {.kind = Step::Kind::Static,
	        .sequence = {animations::k_StartSleep, animations::k_Sleep, animations::k_EndSleep},
	        .untilBetter = true,
	        .mirrorAtRandom = true,
	        .closedEyes = true,
	        .effect = Effect::Completed};
}

std::vector<Step> creature_mind::RestToGetBetter()
{
	// the rest itself is the action's main step
	auto rest = RestStep();
	rest.main = true;
	return {FaceDownSlope(), rest, GetUpDazed()};
}

std::vector<Step> creature_mind::GoHomeToRecover(glm::vec2 home, float height, std::optional<float> homeAltitude)
{
	// the rest itself is the action's main step
	auto rest = RestStep();
	rest.main = true;
	auto walk = WalkTo(home, std::min(height, k_FurthestFromHomeToRecover));
	walk.movement.pointHeight = homeAltitude;
	return {walk, FaceDownSlope(), rest, GetUpDazed()};
}

std::vector<Step> creature_mind::HealItself(uint32_t healMagicType, glm::vec3 standing)
{
	return {
	    {.kind = Step::Kind::Cast,
	     .seconds = k_CastHoldSeconds,
	     .animation = k_CastPose[1],
	     .sequence = k_CastPose,
	     // cast at the place where it stands, as the game casts it at its body's position, not at itself as a thing
	     .cast = {.magicType = healMagicType, .place = standing},
	     .face = creature_face::Cue::Grimace},
	    {.kind = Step::Kind::HealItself, .face = creature_face::Cue::Grimace},
	};
}

std::vector<Step> creature_mind::RestOnTheSpot(uint32_t self, float seconds)
{
	return {{.kind = Step::Kind::Wait,
	         .seconds = seconds,
	         .face = creature_face::Cue::Exhausted,
	         .gaze = Gaze {.object = self, .bottom = true}}};
}

std::vector<Step> creature_mind::GoHome(glm::vec2 home, float height)
{
	return {WalkTo(home, std::min(height, k_FurthestFromHomeToStop))};
}

std::vector<Step> creature_mind::RunHome(glm::vec2 home, float height, bool frightenedFirst, std::optional<float> homeAltitude)
{
	std::vector<Step> agenda;
	if (frightenedFirst)
	{
		agenda.push_back({.kind = Step::Kind::Action,
		                  .animation = animations::k_Frightened,
		                  .face = creature_face::Cue::Frightened,
		                  .heldEyes = Eyes::Wide,
		                  .frightenedLook = true});
	}
	agenda.push_back(WalkTo(home, k_RunHomeHeights * height, true));
	agenda.back().movement.pointHeight = homeAltitude;
	return agenda;
}

glm::vec2 creature_mind::TempleStop(glm::vec3 standing, glm::vec3 heart, float heartRadius)
{
	const auto offset = heart - standing;
	// The length adds the squares of y, x, then z. The heart's route radius is its radius times its share, and the stop
	// is that times 1.3 short of the heart.
	const float length = x87::Length<x87::SumOrder::Yxz>(offset);
	const float distance = length - ((heartRadius * k_HeartRouteShare) * k_TempleStopRoutes);
	if (offset == glm::vec3(0.0f))
	{
		return {standing.x, standing.z};
	}
	// The way to the heart is the offset times one over the same length
	const auto way = offset * (1.0f / length);
	const auto stop = standing + (way * distance);
	return {stop.x, stop.z};
}

std::vector<Step> creature_mind::EnterTemple(glm::vec2 home, glm::vec3 heart, glm::vec2 stop, float height)
{
	return {
	    WalkTo(home, height),
	    {.kind = Step::Kind::Move,
	     .movement = {.kind = Movement::Kind::TurnToFace, .point = {heart.x, heart.z}},
	     .face = creature_face::Cue::Smile,
	     .gaze = Gaze {.point = heart}},
	    WalkTo(stop, height),
	};
}

std::vector<Step> creature_mind::PrayAtTemple(glm::vec2 home, float height)
{
	auto walk = WalkTo(home, height);
	walk.effect = Effect::Completed;
	// the walk to the temple is the action's main step
	walk.main = true;
	return {walk, {.kind = Step::Kind::Action, .animation = k_PrayAnimation}};
}

std::vector<Step> creature_mind::LookAtTemple(uint32_t part, bool pointsAtIt)
{
	const Gaze top {.object = part};
	std::vector<Step> agenda {
	    {.kind = Step::Kind::Move,
	     .seconds = k_FaceTempleSeconds,
	     .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = part},
	     .gaze = top},
	    {.kind = Step::Kind::Wait, .seconds = k_WatchTempleTopSeconds, .gaze = top},
	};
	if (pointsAtIt)
	{
		agenda.push_back({.kind = Step::Kind::Object,
		                  .order = {.kind = ObjectOrder::Kind::PointAt, .object = part, .seconds = k_PointAtTempleSeconds},
		                  .face = creature_face::Cue::Amazed,
		                  .gaze = top});
	}
	agenda.push_back(
	    {.kind = Step::Kind::Wait, .seconds = k_WatchTempleFootSeconds, .gaze = Gaze {.object = part, .bottom = true}});
	agenda.push_back({.kind = Step::Kind::Wait, .seconds = k_WatchTempleTopAgainSeconds, .gaze = top});
	return agenda;
}
