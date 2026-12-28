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

#include <glm/vec2.hpp>

#include "ModNatureGround.h"

/// The ground probe (docs/wiki/sdk/plants.md#the-ground-a-point-is-on), a debugging aid of the mods' nature: a readout
/// by the cursor of the ground under it as mod_nature::ground reads it (its materials, their weights and classes, the
/// height above the sea, the slope and the shore). Only with the mod loader, in debug mode, when the debug bar's Mods
/// menu switches it on (off by default). It places nothing
namespace openblack::debug::ground_probe
{

/// The readout's lines for a sample at a point: the point, the height above the sea, the slope and the shore, then each
/// material's index, weight and class words (k_ModSdkBiomeWords, k_ModSdkGroundWords; "-" for none), what the sample
/// left out and the clear share
[[nodiscard]] std::string TextOf(const mod_nature::ground::GroundSample& sample, glm::vec2 point);

/// Draws the readout by the cursor when it is switched on and the cursor is over the land
void Draw();

} // namespace openblack::debug::ground_probe
