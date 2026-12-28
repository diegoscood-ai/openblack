/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

/// Where a thing a mod attached to a living stands (components::ModAttached): pure
namespace openblack::mod_attach
{

/// Its place on the land (x and z): the living's place, and its offset (across, ahead) turned by the living's rotation
[[nodiscard]] inline glm::vec2 PlaceOf(glm::vec3 living, const glm::mat3& rotation, glm::vec2 offset)
{
	const glm::vec3 turned = rotation * glm::vec3(offset.x, 0.0f, offset.y);
	return {living.x + turned.x, living.z + turned.z};
}

} // namespace openblack::mod_attach
