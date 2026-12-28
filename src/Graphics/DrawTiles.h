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

#include <algorithm>

/// (openblack engine) The land's draw tiles, squares of map cells, by which the draw rows are counted (and later ordered
/// and listed) (docs/wiki/rendering/object-draw-list.md)
namespace openblack::graphics::draw_tiles
{

/// The map cells a side of a draw tile: one size for the rows' order and their lists by tile, so a change of it is one
/// visible change
constexpr int k_TileCells = 8;
/// A map cell's side (LandIslandInterface::k_CellSize)
constexpr float k_CellSize = 10.0f;

/// The draw tile of a place on the land: its column and row packed, those before the land's corner taken as the first
[[nodiscard]] inline uint32_t TileOf(float x, float z) noexcept
{
	const auto along = [](float metres) {
		const float tiles = metres / (k_CellSize * static_cast<float>(k_TileCells));
		return static_cast<uint32_t>(std::clamp(tiles, 0.0f, 65535.0f));
	};
	return (along(z) << 16u) | along(x);
}

} // namespace openblack::graphics::draw_tiles
