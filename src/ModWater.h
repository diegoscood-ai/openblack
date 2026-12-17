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

#include <glm/vec2.hpp>

/// The land's fresh water as the mods' plants and serapeum_library.land's reads take it (docs/wiki/sdk/plants.md#fresh-water):
/// the original marks little of it (a few cells of the still or running fresh-water ambient types) and draws its
/// rivers as valleys whose floor is land at the sea's level, joined to the sea at their ends. So, from the land's own
/// cells only: a body of low cells (water, or land the land flattens to the water's level) cut off from the open sea is
/// fresh; so is a long narrow channel of them between higher land, a river, joined to the sea or not; and the cells
/// of the fresh-water ambient types. Pure: tested with synthetic maps
namespace openblack::mod_water
{

/// A cell as the rules read it
struct Cell
{
	/// the cell is on the land's blocks; one off them is the open sea's beyond
	bool onLand {false};
	/// it is water (its water bit) or land at the sea's level (altitude 3 or less, flattened to the water's level)
	bool low {false};
	/// it has the still or running fresh-water ambient type
	bool freshAmbient {false};
	/// a river bed lies over it (MarkRiverBeds): the land's streams, which its script makes
	bool riverBed {false};
};

/// Marks the cells a river bed's triangles lie over (x and z, three corners a triangle; a cell `cellSize` across, the
/// cell at x, z from x times cellSize): a cell whose centre, or a point a quarter of a cell from it towards a corner, is
/// in a triangle
void MarkRiverBeds(std::span<Cell> cells, int side, std::span<const glm::vec2> triangles, float cellSize);

/// The thresholds of a river (the Serapeum Library's nature settings): a low cell is a channel's when higher land lies within
/// `width` cells of it on both sides along an axis or a diagonal; channel cells joined (eight ways) are a river when
/// their extent is at least `length` cells and at least `lengthToWidth` times their width (their cells over their
/// extent), so a short neck or a wide strait between bays is not one
struct Rules
{
	int width {5};
	int length {40};
	float lengthToWidth {10.0f};

	bool operator==(const Rules&) const = default;
};

/// Each cell's fresh water, of a square map `side` cells a side (index x times side plus z): the low cells of a body
/// that touches no cell off the land nor the map's edge, the low cells of a river, and the cells of the fresh-water
/// ambient types, and the cells of the river beds
[[nodiscard]] std::vector<bool> FreshWaterOf(std::span<const Cell> cells, int side, const Rules& rules);

} // namespace openblack::mod_water
