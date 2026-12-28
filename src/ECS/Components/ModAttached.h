/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <string>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>

namespace openblack::ecs::components
{

/// A thing a mod attached to a living (sdk.world.attach, docs/wiki/sdk/api.md): a cart that follows its trader. At each
/// mods' step it is put at its offset from the living, turned with it (mod_attach::PlaceOf); it is released when the
/// living goes. Kept in the mods' side file by the things' numbers; only a mod's command puts it on a thing
struct ModAttached
{
	/// the mod that attached it
	std::string mod;
	entt::entity living {entt::null};
	/// its place from the living's, in the living's own frame: across (x) and ahead (z), in the game's units
	glm::vec2 offset {0.0f};
};

} // namespace openblack::ecs::components
