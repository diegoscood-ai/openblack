/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

namespace openblack::ecs::components
{

/// A mod's variant drawn lower than it stands, by `metres` (sdk.world.set_drawn_depth: a sea turtle going under the
/// sand at the waterline, docs/wiki/sdk/game-data.md#drawn-depth): its drawn model's matrix only, after the placement the
/// game's logic reads, so it is drawing alone. Only a mod's command puts it on its own variant, so no thing has it
/// without mods; it is never saved (the mod sets it again from its own record)
struct ModDrawnDepth
{
	float metres {0.0f};
};

} // namespace openblack::ecs::components
