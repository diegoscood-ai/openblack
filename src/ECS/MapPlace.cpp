/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MapPlace.h"

#include <glm/gtx/vec_swizzle.hpp>

#include "ECS/Components/MapPlace.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"

using namespace openblack;
using namespace openblack::ecs;

void map_place::Keep(Registry& registry, entt::entity thing, const map_coords::MapCoords& place, bool keepsAltitude)
{
	const auto* at = registry.Valid(thing) ? registry.TryGet<const components::Transform>(thing) : nullptr;
	if (at == nullptr)
	{
		return;
	}
	registry.AssignOrReplace<components::MapPlace>(
	    thing, components::MapPlace {.place = place, .placedAt = glm::xz(at->position), .keepsAltitude = keepsAltitude});
}

float map_place::ScriptHeight(bool isMarker, bool isRockStatic, float positionAltitude, std::optional<float> raisedBy)
{
	if (isMarker)
	{
		return positionAltitude;
	}
	return isRockStatic && raisedBy.has_value() ? *raisedBy : 0.0f;
}

std::optional<map_coords::MapCoords> map_place::KeptOf(const Registry& registry, entt::entity thing)
{
	if (!registry.Valid(thing))
	{
		return std::nullopt;
	}
	const auto* kept = registry.TryGet<const components::MapPlace>(thing);
	const auto* at = registry.TryGet<const components::Transform>(thing);
	if (kept == nullptr || at == nullptr || glm::xz(at->position) != kept->placedAt)
	{
		return std::nullopt;
	}
	auto place = kept->place;
	if (!kept->keepsAltitude)
	{
		place.altitude = map_coords::FromWorld(at->position).altitude;
	}
	return place;
}
