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

/// The land's fresh water as serapeum_library.land's reads take it (docs/wiki/sdk/plants.md#fresh-water):
/// the original marks little of it (a few cells of the still or running fresh-water ambient types) and draws its
/// rivers as valleys whose floor is land at the sea's level, joined to the sea at their ends. So, from the land's own
/// cells only: a low cell (water, or land the land flattens to the water's level) is fresh when, through low cells, a
/// cell of the fresh-water ambient types is nearer than the open sea, or when its body is cut off from the sea; so is a
/// long narrow channel of them between higher land, a river, joined to the sea or not. Pure: tested with synthetic maps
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

/// Each cell's fresh water, of a square map `side` cells a side (index x times side plus z): the low cells nearer, in
/// steps through low cells joined by their sides, to a cell of the fresh-water ambient types than to the sea (a low
/// cell beside a cell off the land or the map's edge; as near to both, the sea's): a marked low cell at no step, a
/// marked cell above the water one step from each low cell beside it, so a lake marked only on its bank is fresh too;
/// the low cells of a body that reaches neither, the low cells of a river, and the cells of the river beds. A marked
/// cell above the water is no water itself. One fill, first in first out, once a land: as many steps as cells
[[nodiscard]] std::vector<bool> FreshWaterOf(std::span<const Cell> cells, int side, const Rules& rules);

} // namespace openblack::mod_water
