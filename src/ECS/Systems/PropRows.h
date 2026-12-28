/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <algorithm>

// (openblack engine) The villagers' carried props' rows: the rows' walk visits the props after every other thing, so a
// prop made or gone moves only the walk's last places, and the ranges of the props' meshes keep spare room for them.
// Pure: values only.
namespace openblack::ecs::systems::prop_rows
{

/// The least spare room a range of a mesh with carried props keeps
constexpr uint32_t k_LeastSpare = 8;

/// The rows a range of `count` rows of a mesh with carried props has room for: a quarter more, at least k_LeastSpare
[[nodiscard]] constexpr uint32_t Capacity(uint32_t count) noexcept
{
	return count + std::max(k_LeastSpare, count / 4u);
}

/// The first walk place of the props' rows walked again: the start of the block of `blockRows` places that holds the
/// first prop's place (the blocks before it hold no prop)
[[nodiscard]] constexpr uint32_t FirstBlockRow(uint32_t firstPropRow, uint32_t blockRows) noexcept
{
	return blockRows == 0 ? 0 : (firstPropRow / blockRows) * blockRows;
}

/// Whether a range filled with `filled` rows, `props` of them carried props, fits it as a layout made now would lay it
/// out: a range with spare room (`spare`) holding at least one carried prop (a layout gives spare room only to the mesh
/// of a prop, and makes no empty range) and at most its room, any other filled to exactly its count
[[nodiscard]] constexpr bool Fits(uint32_t filled, uint32_t props, uint32_t count, uint32_t capacity, bool spare) noexcept
{
	return spare ? props > 0 && props <= filled && filled <= capacity : filled == count;
}

/// Whether a range of a mesh with carried props, its rows walked again with `unmapped` of them not drawn with the
/// environment map, is drawn with it as it was laid out (`laidOutMapped`: the layout draws a mesh with the environment
/// map only when every thing drawn with it is)
[[nodiscard]] constexpr bool KeepsEnvironmentMap(uint32_t unmapped, bool laidOutMapped) noexcept
{
	return (unmapped == 0) == laidOutMapped;
}

/// Whether destroying the entry at `place` of a storage of `size` entries keeps every other entry that is not a carried
/// prop at its place in a walk of the storage: the storage fills the gap with its last entry (`lastIsProp`: a carried
/// prop's), which moves unless it is the entry destroyed
[[nodiscard]] constexpr bool DestroyKeepsOtherPlaces(size_t place, size_t size, bool lastIsProp) noexcept
{
	return place + 1 >= size || lastIsProp;
}

} // namespace openblack::ecs::systems::prop_rows
