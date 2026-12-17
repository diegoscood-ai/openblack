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

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string_view>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace openblack::lnd
{
struct LNDCell;
struct LNDCountry;
struct LNDMaterial;
} // namespace openblack::lnd

namespace openblack
{
struct LandMaterialInfo;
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

/// Whether a cell, by its flags (FlagsOf), is fresh water: its ambient type is still fresh water or running water, the
/// land's own mark of its lakes and rivers (the sound of a lake or a stream), where the sea's cells are the sea's. The
/// water itself is one level everywhere, so this is the only way the land tells a lake from the sea
[[nodiscard]] bool IsFreshWater(uint32_t flags);

/// A material texture's colour about a place of the land (x and z in the game's units), from its 32 by 32 box averages
/// (LandMaterialInfo::small, rows along x): the texture spans a land block, 160 units, as the block texture reads it
/// (its texel at the place's x and z within the block); black for a texture with no boxes
[[nodiscard]] glm::vec3 MaterialColourAt(std::span<const uint8_t> small, glm::vec2 place);

/// What the engine keeps of a land's material (LandMaterialInfo): its type, its texels' mean colour and its small
/// boxes, as the land is made from its file and as the tools read it
[[nodiscard]] LandMaterialInfo MaterialInfoOf(const lnd::LNDMaterial& material);

/// A drawing painted in a material's own texture (Land 1's white figure by the Aztec village, its copies on Land 5, the
/// African skirmish land and four god lands), found by the texture alone, never by its type or a land's table: the
/// boxes of its small picture (LandMaterialInfo::small, 8 by 8 texels each) whose mean is pale (saturation below 0.3)
/// and lighter than the boxes' median by 0.2. A material is a figure when at least k_FigureBoxShare of its boxes are
/// (the figure 9.5%, a snowy top's streaks under 5%); then those boxes, else none (empty)
inline constexpr float k_FigureBoxShare = 0.07f;
[[nodiscard]] std::vector<bool> FigureBoxesOf(std::span<const uint8_t> small);
/// Whether a place lies on one of a material's figure boxes, by MaterialColourAt's mapping of a place to a box
[[nodiscard]] bool OnFigure(const std::vector<bool>& boxes, glm::vec2 place);

/// The metres from the centres of a cell and its eight neighbours (in mod_plants::Around's order, the cell at 4) to
/// the nearest fresh-water cell's centre within `reach` cells of the cell, a cell 10 m across; `flagsAt` gives a cell's
/// flags by its offset along x and z from the cell (0 off the land). Those with none within reach are `far`
[[nodiscard]] std::array<float, 9> FreshWaterAround(const std::function<uint32_t(int dx, int dz)>& flagsAt, int reach,
                                                    float far);
/// The same, `freshAt` telling a cell's fresh water by its offset (mod_water::FreshWaterOf's map: the land's bodies cut
/// off from the sea and its rivers too)
[[nodiscard]] std::array<float, 9> FreshWaterNear(const std::function<bool(int dx, int dz)>& freshAt, int reach, float far);

/// The family of a terrain material (k_ModSdkGrounds' numbers) the ground-type overlay draws it in: its name and its
/// colour (red, green, blue and alpha, a byte each, as ImGui's colours are packed)
struct GroundFamily
{
	std::string_view name;
	uint32_t colour {0};
};
/// meadow (grass, wet grass), dry grass (dry grass, scrub, corn), heather, forest (ferns, undergrowth), jungle, reeds
/// (rushes), earth (the earths and river mud), beach (sand, wet sand), rock (gravel, the rocks), snow (snow and the
/// ices), water (the waters and their rocks), built (pavement, metal, crystal, timber) and other (flesh, scales, cloud,
/// hair, none)
[[nodiscard]] GroundFamily FamilyOf(uint32_t material);

/// The two materials a cell's ground is drawn with at its altitude, as the land's block texture blends them: the first
/// weighing `firstShare` (its coefficient out of 256), the second the rest. The second is the one the game reads as the
/// cell's ground (the forest miracle's tree kinds, the Help key's ground line, the plants), before deep snow; each with
/// its texture's mean colour (0 to 1 a channel)
struct DrawnMaterials
{
	uint32_t first {0};
	uint32_t second {0};
	float firstShare {0.0f};
	glm::vec3 firstColour {0.0f};
	glm::vec3 secondColour {0.0f};
	/// the two materials' places in the land's materials, for their textures (LandMaterialInfo::small); none past them
	std::optional<size_t> firstIndex;
	std::optional<size_t> secondIndex;
};
/// The entry of its country's materials the land draws a cell's corner with: min((255 altitude >> 8) + noise, 255), its
/// altitude and the land's noise at the cell (LandIslandInterface::GetNoise), as the land's blocks pick it
[[nodiscard]] uint16_t DrawnEntry(uint16_t altitude, uint8_t noise);
/// A cell's drawn materials from its country's materials at that entry (DrawnEntry, 0 to 255) and the land's materials;
/// nothing drawn (both 0) for a country or a material past the tables
[[nodiscard]] DrawnMaterials DrawnOf(const lnd::LNDCell& cell, uint16_t entry, std::span<const lnd::LNDCountry> countries,
                                     std::span<const LandMaterialInfo> materials);

/// The colour the land draws at a place of a cell (no light): its two drawn materials' small boxes there, mixed by their
/// shares; nothing when either material is past the land's (the plants' biomes and serapeum_library.land's reads alike)
[[nodiscard]] std::optional<glm::vec3> DrawnColourAt(const DrawnMaterials& drawn, std::span<const LandMaterialInfo> materials,
                                                     glm::vec2 place);

} // namespace openblack::mod_ground
