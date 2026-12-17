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

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <LNDFile.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/LandIslandInterface.h"
#include "ModPlants.h"
#include "ModWater.h"

/// The plants' rules as plain reads of a land (docs/wiki/sdk/plants.md#the-rules-as-plain-reads), apart from
/// ModPlants.h so that its many includers need not the land's types: the game's plants' pass and the tools include it
namespace openblack::mod_plants
{

/// What the plants read of a land, as plain reads, so that the game (from its island) and a tool (from a land's file,
/// with no renderer) grow the same plants: a cell's ground as the game reads it (terrain_material::AtCell), its land
/// data (none off the land's blocks), its altitude (LandIslandInterface::GetCellAltitude), the land's height at a
/// place, the climates' temperature at a place (weather::PeekClimateTemperatureAt; left empty, or giving none, where
/// there is no climate, as for a tool reading a land's file) and the land's countries and materials
struct LandReads
{
	std::function<uint32_t(glm::u16vec2)> material;
	std::function<const lnd::LNDCell*(glm::u16vec2)> cell;
	std::function<uint16_t(const lnd::LNDCell&)> altitude;
	/// the land's noise at a cell (LandIslandInterface::GetNoise), which picks the material entry it is drawn with
	/// (mod_ground::DrawnEntry); left empty, none
	std::function<uint8_t(glm::u16vec2)> noise;
	std::function<float(glm::vec2)> heightAt;
	std::function<std::optional<float>(glm::vec3)> temperatureAt;
	/// whether a cell is fresh water (FreshWaterMapOf's map, kept by the reader for its land); left empty, the cells of
	/// the fresh-water ambient types alone
	std::function<bool(glm::u16vec2)> freshWater;
	/// whether a river bed lies over a cell (RiverBedMapOf's map); left empty, none
	std::function<bool(glm::u16vec2)> riverBed;
	std::span<const lnd::LNDCountry> countries;
	std::span<const LandMaterialInfo> materials;
	/// the land is volcanic (VolcanicLandOf, kept by the reader for its land): its generic ground is volcanic too
	bool volcanicLand {false};
	/// whether the sea is near a cell (SeaNearMapOf's map, kept by the reader for its land); left empty, nowhere
	std::function<bool(glm::u16vec2)> seaNear;
	/// the land is a desert land (DesertLandOf, kept by the reader for its land): a kind of desert lands grows there
	bool desertLand {false};
	/// the land's cells a side (LandIslandInterface::GetCellsPerSide): the maps below are side by side, a cell's index x
	/// times the side plus z
	int side {512};
	/// the land's materials' words, by material index (the mods' resolved words); empty, none
	std::span<const MaterialWord> words;
};
/// Whether a land is volcanic (mod_biomes::IsVolcanicLand): its cells above the sea's level and off the water, every
/// fourth along x and z, read volcanic by their drawn colour at their middle
[[nodiscard]] bool VolcanicLandOf(const LandReads& land);
/// Whether the sea is within mod_biomes::k_SeaShoreDistance of each of a land's 512 by 512 cells (index x times 512
/// plus z): a cell at the sea's level that is no fresh water (the reads' fresh-water map, else its ambient type), or
/// one off the land's blocks, and the cells within that many cells of it along x and z
[[nodiscard]] std::vector<bool> SeaNearMapOf(const LandReads& land);
/// Whether a land is a desert land (mod_biomes::IsDesertLand): of its cells above the sea's level and off the water,
/// every fourth along x and z, those below mod_biomes::k_MountainAltitude whose drawn colour at their middle is sand
/// with no sea near (the reads' seaNear)
[[nodiscard]] bool DesertLandOf(const LandReads& land);
/// A cell's ground and its eight neighbours' (Around), so a kind thins out towards a ground it does not grow on: each
/// its material, its flags, the two materials the land draws it with (their share and whether each is green) and,
/// within `freshWaterReach` cells, how near fresh water it is; a neighbour off the map counts as the cell's own
[[nodiscard]] Around AroundOf(glm::u16vec2 cell, const LandReads& land, int freshWaterReach);
/// A land's fresh water, a cell each of its 512 by 512 (index x times 512 plus z): mod_water::FreshWaterOf of its cells
/// as the reads give them, low where a cell is water or at the sea's level (land_heights::k_SeaLevelAltitude), its
/// fresh-water ambient types (mod_ground::IsFreshWater) kept, and the cells under the river beds' triangles
/// (land_prints::RiverBedTriangles) fresh
[[nodiscard]] std::vector<bool> FreshWaterMapOf(const LandReads& land, const mod_water::Rules& rules,
                                                std::span<const glm::vec2> riverBeds = {});
/// The cells a river bed lies over, a cell each of the 512 by 512 (index x times 512 plus z): mod_water::MarkRiverBeds
[[nodiscard]] std::vector<bool> RiverBedMapOf(std::span<const glm::vec2> riverBeds, int side);
/// Why a plant a cell grows is left out as the cell is made, in the order the rules are read (KeptPlantFoot): kept, on a
/// figure painted in a material, on the sea's surface, on ground steeper than its kind's max_slope, or in a biome not
/// its kind's
enum class PlantDrop : uint8_t
{
	Kept,
	Figure,
	Sea,
	Slope,
	Biome,
};
/// A plant's place as the cell is made: why it is left out (PlantDrop::Kept when it is not), and the height of its foot
struct PlantFoot
{
	PlantDrop why {PlantDrop::Kept};
	float height {0.0f};
};
/// Where a plant a cell grows stands, or why it is left out: on a figure painted in a material (by the share the cell
/// draws it with, against the plant's turn; `figures` each material's figure boxes, mod_ground::FigureBoxesOf), on the
/// sea's surface, on ground steeper than its kind's max_slope, or, for a kind of some biomes, where its foot's biome is
/// none of them; the first of these that holds
[[nodiscard]] PlantFoot KeptPlantFoot(const Kind& kind, const Plant& plant, glm::u16vec2 cell, const Around& around,
                                      const LandReads& land, std::span<const std::vector<bool>> figures);

} // namespace openblack::mod_plants
