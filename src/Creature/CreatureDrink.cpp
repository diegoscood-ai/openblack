/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureDrink.h"

#include <limits>
#include <ranges>

#include <glm/geometric.hpp>

#include "Common/GameDistance.h"
#include "Common/X87Vector.h"
#include "Creature/CreatureLayers.h"

using namespace openblack;
using creature_mind::Gaze;
using creature_mind::Movement;

namespace
{
/// The look of the walk to a point
Gaze GoingTowards(glm::vec2 point)
{
	return Gaze {.point = glm::vec3 {point.x, 0.0f, point.y}, .goingTowards = true};
}
} // namespace

std::optional<glm::vec2> creature_drink::NearestWaterPoint(glm::vec2 from, std::span<const glm::vec2> points)
{
	std::optional<glm::vec2> nearest;
	float best = std::numeric_limits<float>::max();
	// The game looks at the point that the land made last first, and keeps a point only when it is strictly nearer, by
	// its own distance in metres
	for (const auto& point : points | std::views::reverse)
	{
		const auto distance = game_math::GetDistanceInMetres(point, from);
		if (distance < k_WaterPointRange && distance < best)
		{
			best = distance;
			nearest = point;
		}
	}
	return nearest;
}

std::optional<glm::vec2> creature_drink::StandingPoint(glm::vec3 wanted, bool wantedValid, std::optional<glm::vec2> found)
{
	if (wantedValid)
	{
		return glm::vec2(wanted.x, wanted.z);
	}
	// The distance adds its squares from z to x; the place found is at height 0
	if (found.has_value() && game_math::x87::Distance<game_math::x87::SumOrder::Zyx>(
	                             wanted, glm::vec3(found->x, 0.0f, found->y)) < k_StandSearchReach)
	{
		return found;
	}
	return std::nullopt;
}

std::vector<creature_mind::Step> creature_drink::Drink(const Place& place, float height)
{
	std::vector<Step> agenda;
	if (place.walkTo.has_value())
	{
		agenda.push_back({.kind = Step::Kind::Move,
		                  .movement = {.kind = Movement::Kind::ToPoint,
		                               .point = *place.walkTo,
		                               .maxDistance = height,
		                               .pointHeight = place.walkHeight},
		                  .gaze = GoingTowards(*place.walkTo)});
	}
	if (place.sea.has_value())
	{
		agenda.push_back({.kind = Step::Kind::Move,
		                  .movement = {.kind = Movement::Kind::TurnToFace, .point = *place.sea, .pointHeight = place.seaHeight},
		                  .gaze = GoingTowards(*place.sea)});
	}
	// the main drinking clip, then the drink itself: thirst quenched and the creature cooled, its own step after the clip
	agenda.push_back({.kind = Step::Kind::Action, .animation = creature_layers::animations::k_Drink, .main = true});
	agenda.push_back({.kind = Step::Kind::Apply, .effect = creature_mind::Effect::Drink});
	return agenda;
}

void creature_drink::NoPlaceFound(creature_desires::Desires& desires, float turnsPerSecond)
{
	using creature_desires::Desire;
	creature_desires::Suppress(desires, Desire::Water, k_NoPlaceSuppressSeconds, turnsPerSecond);
	creature_desires::Suppress(desires, Desire::GetColder, k_NoPlaceSuppressSeconds, turnsPerSecond);
}
