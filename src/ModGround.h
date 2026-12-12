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

#include <glm/vec2.hpp>

namespace openblack::lnd
{
struct LNDCell;
}

/// The ground at a point for the mods (docs/wiki/sdk/plants.md#the-ground-types-the-game-has): the land's cell of the
/// point, and that cell's flags as the SDK gives them. Pure rules
namespace openblack::mod_ground
{

/// The map cell of a point of the land (x and z in the game's units), as the game finds a point's; false off the map
[[nodiscard]] bool CellOf(float x, float z, glm::u16vec2& cell);

/// A cell's flags as the SDK gives them (src/ModSdk/ModSdkScripts.h): its water, its coast line, and its ambient type
/// (bits 2 to 5 of its flags) from k_ModSdkAmbientShift up
[[nodiscard]] uint32_t FlagsOf(const lnd::LNDCell& cell);

} // namespace openblack::mod_ground
