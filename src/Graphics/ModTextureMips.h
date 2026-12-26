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

#include <span>
#include <vector>

/// The mip levels of a mod's picture (docs/wiki/sdk/plants.md#the-pictures-texture-arrays): pure rules, tested without a
/// renderer. The original's own textures never come here
namespace openblack::graphics::mod_texture_mips
{

/// The alpha a cut-out picture is drawn from (the plants' shader's), 128 of 255
inline constexpr uint8_t k_Cutout = 128;

/// A level's texels, 8-bit red, green, blue and alpha, row by row, and its size
struct Level
{
	uint16_t width {0};
	uint16_t height {0};
	std::vector<uint8_t> rgba;
};

/// Each texel with no alpha takes the colour of its neighbours that have some (the average of those of its eight that
/// do), over `passes` rings, so that filtering never brings the transparent texels' colour (often black) in at the
/// edges; the alpha is kept
void Dilate(Level& level, int passes = 4);

/// The picture's levels, level 0 its own (dilated), each next one half the size (at least 1), its colours the alpha-
/// weighted average of the four texels under it, its alpha scaled so that the share of its texels at or above the
/// cut-out stays the share level 0 has: a cut-out plant keeps its body at every distance instead of thinning to specks
[[nodiscard]] std::vector<Level> Chain(std::span<const uint8_t> rgba, uint16_t width, uint16_t height);

} // namespace openblack::graphics::mod_texture_mips
