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

namespace openblack::ecs::components
{

/// A thing a mod gave an owner (sdk.world.set_owner, docs/wiki/sdk/api.md): an animal of a house, a tool of a villager.
/// Kept in the mods' side file by the things' numbers, so that it holds through a save and a load; the game's own logic
/// never reads it. Only with the mods' scripts
struct ModOwner
{
	/// the mod that set it
	std::string mod;
	entt::entity owner {entt::null};
};

} // namespace openblack::ecs::components
