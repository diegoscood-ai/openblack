/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureBringHome.h"

#include <algorithm>

#include <glm/vec3.hpp>

#include "Creature/CreatureEating.h"
#include "Creature/CreatureThrow.h"

using namespace openblack;
using namespace openblack::creature_bring_home;
using creature_mind::Gaze;
using creature_mind::Movement;
using creature_mind::ObjectOrder;

namespace
{
/// Picking the thing up, looking at it on the way
Step PickUp(uint32_t thing)
{
	return {.kind = Step::Kind::Object,
	        .order = {.kind = ObjectOrder::Kind::PickUp, .object = thing},
	        .gaze = Gaze {.object = thing}};
}

/// Walking home to within a distance, with the look of a walk there
Step WalkHome(glm::vec2 home, float within, std::optional<float> homeAltitude = std::nullopt)
{
	return {.kind = Step::Kind::Move,
	        .movement = {.kind = Movement::Kind::ToPoint, .point = home, .maxDistance = within, .pointHeight = homeAltitude},
	        .gaze = Gaze {.point = glm::vec3 {home.x, 0.0f, home.y}, .goingTowards = true}};
}

/// Letting go of what it holds with the put-down clip, the main step of each of these agendas, as the game adds it
Step PutDown()
{
	return {.kind = Step::Kind::Object,
	        .order = {.kind = ObjectOrder::Kind::Discard, .animation = creature_throw::k_PutDown},
	        .main = true};
}

/// A living thing stopped for good: set dying once it is not flying, looking at it
Step RenderImmobile(uint32_t thing)
{
	return {.kind = Step::Kind::RenderImmobile, .object = thing, .gaze = Gaze {.object = thing, .goingTowards = true}};
}
} // namespace

bool creature_bring_home::CanBeBroughtHome(float metresFromHome, bool living, bool canPickUp)
{
	return metresFromHome > k_AwayFromHome && !living && canPickUp;
}

bool creature_bring_home::HasFoodInIt(float growth, float food)
{
	return growth > 0.0f && food > 0.0f;
}

float creature_bring_home::BringHomeWithin(float height)
{
	return std::min(k_NearestHome, height);
}

std::vector<Step> creature_bring_home::BringHome(std::optional<uint32_t> pickUp, glm::vec2 home, float height,
                                                 std::optional<uint32_t> livingThing)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
	}
	agenda.push_back(WalkHome(home, BringHomeWithin(height)));
	agenda.push_back(PutDown());
	// putting it down at home is the action's main step
	agenda.back().main = true;
	// A living thing brought home is stopped for good once it is put down
	if (livingThing.has_value())
	{
		agenda.push_back(RenderImmobile(*livingThing));
	}
	return agenda;
}

std::vector<Step> creature_bring_home::BringFoodHome(std::optional<uint32_t> pickUp, glm::vec2 home, float height, bool living,
                                                     std::optional<float> homeAltitude)
{
	std::vector<Step> agenda;
	if (pickUp.has_value())
	{
		agenda.push_back(PickUp(*pickUp));
		// Living food it picks up is stopped for good at once, before it is carried home
		if (living)
		{
			agenda.push_back(RenderImmobile(*pickUp));
		}
	}
	agenda.push_back(WalkHome(home, height, homeAltitude));
	agenda.push_back(PutDown());
	return agenda;
}

std::vector<Step> creature_bring_home::TakeFishHome(const std::optional<creature_town_help::FishingTrip>& trip, glm::vec2 home,
                                                    float height)
{
	std::vector<Step> agenda;
	if (trip.has_value())
	{
		// The walk to the shoal looks where it goes, as the walk home does
		agenda.push_back(WalkHome(trip->point, trip->within));
		agenda.push_back({.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::FishFromSea}});
		agenda.push_back({.kind = Step::Kind::Object, .order = {.kind = ObjectOrder::Kind::PickUpMade}});
	}
	agenda.push_back(WalkHome(home, height));
	agenda.push_back(PutDown());
	return agenda;
}

std::vector<Step> creature_bring_home::TakeFoodFromFieldHome(const std::optional<Field>& take, glm::vec2 home, float height)
{
	std::vector<Step> agenda;
	if (take.has_value())
	{
		// The creature does not look at a special thing as it walks to the field
		agenda.push_back({.kind = Step::Kind::Move,
		                  .movement = {.kind = Movement::Kind::ToPoint, .point = take->point, .maxDistance = height}});
		agenda.push_back({.kind = Step::Kind::Move,
		                  .seconds = creature_eating::k_FaceSourceSeconds,
		                  .movement = {.kind = Movement::Kind::TurnToFaceObject, .object = take->field}});
		agenda.push_back({.kind = Step::Kind::ClearObjectToActOn});
		agenda.push_back(
		    {.kind = Step::Kind::Object,
		     .order = {.kind = ObjectOrder::Kind::PickUpPortion, .object = take->field, .portion = PotInfo::WheatInHand}});
	}
	agenda.push_back(WalkHome(home, height));
	agenda.push_back(PutDown());
	return agenda;
}
