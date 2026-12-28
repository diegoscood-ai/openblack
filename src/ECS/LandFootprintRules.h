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

#include <array>
#include <functional>
#include <span>
#include <vector>

#include <entt/core/fwd.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

/// The rules of the prints that things give the land without being in the map's cells: where such a print lies, when the
/// land takes it and the order the land paints them in. No registry and no render dependencies.
/// docs/wiki/world/terrain.md#the-prints-the-16th-step
namespace openblack::ecs::land_footprints
{

/// A thing that shows only as a print of its model on the land, as the land's list of prints holds it
struct GroundPrintThing
{
	entt::id_type mesh {0};
	/// Where its print lies (GroundPrintPlacement)
	std::array<float, 12> placement {};
	/// The order in which the prints were made
	uint32_t made {0};
	/// Whether the land took its print (IsNewGroundPrint when it was made)
	bool printed {true};

	bool operator==(const GroundPrintThing&) const = default;
};

/// Where the print of a thing lies: at its place, with no turn and no scale. The right, up and forward axes are the
/// world's, then the place, whose x and z go through the map's fixed point first, as the game keeps them; y is kept.
[[nodiscard]] std::array<float, 12> GroundPrintPlacement(const glm::vec3& position);

/// Whether the land takes a new print of `mesh` at `placement`: not when one of the prints it took has the same model
/// and the same twelve numbers of its placement. A print left out stays out, also once the older one is gone.
[[nodiscard]] bool IsNewGroundPrint(std::span<const GroundPrintThing> prints, entt::id_type mesh,
                                    const std::array<float, 12>& placement);

/// The prints the land took, in the order that it paints them, as indices into `prints`: the newest first
[[nodiscard]] std::vector<size_t> GroundPrintOrder(std::span<const GroundPrintThing> prints);

/// Whether an object's footprint keeps the mods' plants off: one the prints step prints (its mesh carries a footprint,
/// and it casts a shadow or asks for its print), but not vegetation's: a tree's (the patch under its crown) or a
/// forest's (one quad about all its trees, some 200 m across), which are no paving or field (docs/wiki/sdk/plants.md)
[[nodiscard]] constexpr bool KeepsPlantsOff(bool printsFootprint, bool shadowOrPrintBit, bool vegetation)
{
	return printsFootprint && shadowOrPrintBit && !vegetation;
}

/// A corner of a print's footprint (x and z on its mesh) on the ground through its placement, x and z
[[nodiscard]] glm::vec2 GroundPrintPoint(glm::vec2 corner, const std::array<float, 12>& placement);

/// The parts of a footprint's picture (ARGB 4444, `width` texels a row) whose alpha nibble (0 to 15) passes `kept`, as
/// triangles in the footprint's own place (x and z on the mesh, three corners a triangle): one quad for each run of kept
/// texels along a row, its corners mapped as the picture's first triangle maps its texels to its corners (a footprint's
/// triangles share one mapping); none for a picture without a triangle or whose mapping is flat
[[nodiscard]] std::vector<glm::vec2> PictureRuns(int32_t width, int32_t height, std::span<const uint16_t> texels,
                                                 std::span<const glm::vec2, 3> corners, std::span<const glm::vec2, 3> uv,
                                                 const std::function<bool(uint8_t)>& kept);

/// The box of a print on the ground (min x, min z, max x, max z): the corners of its footprint's triangles through the
/// placement, x and z only; all zero for a footprint with no corners, as the game's record starts
[[nodiscard]] glm::vec4 GroundPrintBox(std::span<const glm::vec2> corners, const std::array<float, 12>& placement);

/// The block places (map x and z / 160) the land marks out of date for a new print, from its box: each side x 1/160
/// truncated toward zero, both ends in
[[nodiscard]] std::array<glm::ivec2, 2> GroundPrintBlocks(const glm::vec4& box);

} // namespace openblack::ecs::land_footprints
