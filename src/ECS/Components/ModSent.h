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

namespace openblack::ecs::components
{

/// A villager or an animal a mod sent somewhere (sdk.world.send, docs/wiki/sdk/api.md): the game's own walk to a place,
/// the script's, takes it there. Only with the mods' scripts; never saved
struct ModSent
{
	/// the mod that sent it, the one told of its arrival and of its loss
	std::string mod;
	/// it got there, the turn the game marked it, and waits in the script's state until the mod releases it
	bool arrived {false};
	/// the mod let it go, so that its going is no loss
	bool released {false};
};

} // namespace openblack::ecs::components
