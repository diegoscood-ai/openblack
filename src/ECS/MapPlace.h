/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>

#include <entt/entity/entity.hpp>

#include "3D/MapCoords.h"

namespace openblack::ecs
{
class Registry;
}

/// Where a thing is, as the map keeps it, for a thing the game put at an exact map position
namespace openblack::ecs::map_place
{
/// Gives a thing the exact map position that the game puts it at, where its metres are now. A thing with no metres gets
/// nothing
void Keep(Registry& registry, entt::entity thing, const map_coords::MapCoords& place, bool keepsAltitude = true);
/// The exact map position the thing was put at, while it still stands at the metres it was put at; none for a thing
/// never put at one, or that has moved since
[[nodiscard]] std::optional<map_coords::MapCoords> KeptOf(const Registry& registry, entt::entity thing);
/// The height above the land a land script's thing keeps in its map place: a marker its position's own, a mobile static
/// of the rock's class the height its command raised it by, and every other thing 0, as the game sets the altitude to 0
/// unless the thing is a marker or a mobile static, and a mobile static not of the rock's class sets it to 0 again
[[nodiscard]] float ScriptHeight(bool isMarker, bool isRockStatic, float positionAltitude, std::optional<float> raisedBy);
} // namespace openblack::ecs::map_place
