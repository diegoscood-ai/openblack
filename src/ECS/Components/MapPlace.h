/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <glm/vec2.hpp>

#include "3D/MapCoords.h"

namespace openblack::ecs::components
{

/// The map position that the game keeps for a thing that it put at an exact map position. Metres cannot keep every map
/// position: the metres of a map position can read back as the next one. So the thing keeps this map position, its
/// altitude too, with its metres. The map position stays while the thing stays at the metres that it was put at.
struct MapPlace
{
	map_coords::MapCoords place;
	/// The x and z of the thing's metres when it got the map position
	glm::vec2 placedAt {-1.0f, -1.0f};
	/// The altitude is the place's own; when not, the thing's height above the land as it stands (a pile, whose sink
	/// sets its height)
	bool keepsAltitude {true};
};

} // namespace openblack::ecs::components
