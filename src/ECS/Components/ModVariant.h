/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

namespace openblack::ecs::components
{

/// A thing made as a mod's variant (docs/wiki/sdk/game-data.md#new-kinds-are-variants): the variant by its index among
/// the variants the mods' data stage made (ModScriptsInterface::Variants). The thing is its base kind for everything
/// else, and the parts of the game that read a variant's row take it instead of the base's. Only a mod's command puts
/// it on a thing, so no thing has it without mods; a saved game keeps it in its side file
struct ModVariant
{
	uint32_t index {0};
	/// its own size, in thousandths of its base's (mod_data::SizeOf), which its scale is multiplied by as it is made and
	/// as it grows: 1000 for a variant that gives no size range
	uint32_t size {1000};
};

} // namespace openblack::ecs::components
