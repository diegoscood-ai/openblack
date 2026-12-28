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

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/LandIslandInterface.h"
#include "ModBiomes.h"
#include "ModGround.h"
#include "ModWater.h"

/// What the mods read of a land beyond its own reads (docs/wiki/sdk/api.md): its materials' words, its fresh water, its
/// drawn shore and river beds and the distance to their waterline, where the sea is near, whether it is a desert or a
/// volcanic land, its slope at a place and a place as the biomes read it. The Lua SDK's world reads (ModWorldReads),
/// the land's maps (LandMaps) and the ground-types overlay read them. Pure over the land's reads: no service is read,
/// so tools and tests feed their own land
namespace openblack::mod_nature_land
{

/// The land is flattened to the sea's level, 0, where it meets the sea: a foot no higher than this stands on the
/// water's surface
inline constexpr float k_SeaLevelFoot = 0.05f;

/// A land material's words, by their indices (k_ModSdkBiomeWords, k_ModSdkGroundWords), -1 for none
struct MaterialWord
{
	int8_t biome {-1};
	int8_t ground {-1};
};
/// A cell's words as the land draws them most: those of the material drawn most there (the painted first when its share
/// is at least a half, else the second), from the land's materials' words by index; none off the land's materials
[[nodiscard]] MaterialWord WordsDrawnMost(const mod_ground::DrawnMaterials& drawn, std::span<const MaterialWord> words);
/// A biome's colour as the ground-types overlay and a preview's ground show it (0 to 1 a channel)
[[nodiscard]] glm::vec3 BiomeColour(mod_biomes::Biome biome);
/// Whether a material's texture, by its mean colour (0 to 1 a channel), is green: a hue from 55 to 180 degrees
/// (olive to green) of saturation at least 0.5. The original lands' grass textures are (hues of 69 to 71 degrees,
/// saturations of 0.55 to 0.71), and so are Land 1's two green "earth" ones (61 and 66 degrees) and its green heath, its
/// heather (58 degrees, 0.75), not its brown earth (38 degrees) or its rocks, mossy or not (saturations below 0.46)
[[nodiscard]] bool GreenGround(glm::vec3 colour);
/// The land's slope at a place, in degrees, from its heights half a metre either side of it along x and along z
/// (a metre apart): the steepest way's rise over the metre
[[nodiscard]] float SlopeDegrees(glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ);
/// A place as the biomes read it (mod_biomes::Place), from what the mods read of it: the colour the land draws
/// there, its altitude and slope, how far fresh water is, and its cell's flags (k_ModSdkGroundWater, the coast and the
/// ambient type, as sdk.world.ground gives them), and the climates' temperature there when there is one
[[nodiscard]] mod_biomes::Place PlaceOf(glm::vec3 colour, float altitude, float slope, float freshWater, uint32_t flags,
                                        std::optional<float> temperature = std::nullopt);
/// A triangle of an object's footprint on the ground, x and z in the world
struct PrintTriangle
{
	glm::vec2 a {0.0f};
	glm::vec2 b {0.0f};
	glm::vec2 c {0.0f};
};
/// The distance along the ground from a place to a footprint's triangle: 0 on it or inside it
[[nodiscard]] float DistanceToTriangle(glm::vec2 place, const PrintTriangle& triangle);
/// No fresh water near a cell
inline constexpr float k_FarFromFreshWater = 1.0e9f;
/// The land's river beds' triangles, found by the cells they lie over (a cell `cellSize` metres across, the cell at
/// x, z from x times cellSize): each triangle in every cell its bounding box touches
struct RiverBedIndex
{
	float cellSize {10.0f};
	std::vector<PrintTriangle> triangles;
	/// by a cell's x << 16 | z, its triangles' indices
	std::unordered_map<uint32_t, std::vector<uint32_t>> cells;
};
/// The index of the triangles (three corners each, x and z, land_prints::RiverBedTriangles)
[[nodiscard]] RiverBedIndex RiverBedIndexOf(std::span<const glm::vec2> corners, float cellSize = 10.0f);
/// What a search for the waterline did, for the charge of the SDK's reading of the land (sdk.world.read): the shore's
/// squares it looked up (a block that holds none is skipped unlooked) and the shore's pieces and the river beds'
/// triangles it measured. A function of the land's maps and the place only, the same on every machine; counted only
/// when asked for
struct WaterlineSearch
{
	uint32_t squares {0};
	uint32_t pieces {0};
};
/// The metres from a place to the nearest river bed's triangle in its cell and its eight neighbours (0 on a bed),
/// k_FarFromFreshWater with none there; the triangles measured added to `search`'s pieces when given (its nine
/// look-ups, the same for every place, are not counted)
[[nodiscard]] float DistanceToRiverBed(const RiverBedIndex& index, glm::vec2 place, WaterlineSearch* search = nullptr);
/// The drawn shore of the land's fresh water, as it is seen: its pieces, each a line from one end to the other, found by the
/// squares of the land's cells they cross (a cell `cellSize` metres across), and which blocks of 16 by 16 cells hold any
struct ShoreIndex
{
	float cellSize {10.0f};
	int side {0};
	/// two ends a piece, x and z in metres
	std::vector<glm::vec2> ends;
	/// by a cell's x << 16 | z, the first of its square's pieces and how many (looked up, never walked)
	std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> cells;
	/// by a block's x times blocksASide plus its z, whether any of its squares holds a piece
	std::vector<bool> blocks;
	int blocksASide {0};
};
/// The cells a block of the shore's index holds along x and z
inline constexpr int k_ShoreBlockCells = 16;
/// The shore of a land's fresh water, of a map `side` cells a side: `drawnHeight(x, z)` the height (metres) the land's
/// mesh draws its corner at x and z with (none off the land), `fresh` its fresh-water map (FreshWaterMapOf; index x
/// times the side plus z). A corner is the water's where it is drawn no higher than k_SeaLevelFoot, as a thing there
/// stands in the water; a fresh-water corner where its cell is fresh too. On each edge of a square from a fresh-water
/// corner to a dry one (higher than k_SeaLevelFoot) the shore crosses where the edge's height is k_SeaLevelFoot, and a
/// square's crossings are joined as marching squares joins them: two, into a piece; four (two opposite corners the
/// water's, the others dry), each dry corner's two cut off when the four corners' mean height is the water's, else each
/// water corner's; one or three (a corner of the sea's or off the land among them), each alone. One pass over the
/// squares, once a land
[[nodiscard]] ShoreIndex ShoreIndexOf(const std::function<std::optional<float>(int x, int z)>& drawnHeight,
                                      const std::vector<bool>& fresh, int side, float cellSize = 10.0f);
/// The metres from a place to the nearest piece of the shore in the squares within `reach` of it (those of a block that
/// holds none skipped), k_FarFromFreshWater with none there; the squares looked up and the pieces measured added to
/// `search` when given
[[nodiscard]] float DistanceToShore(const ShoreIndex& index, glm::vec2 place, float reach, WaterlineSearch* search = nullptr);
/// The metres from a place to the waterline of the land's fresh water, the one distance the mods read it by (the beaches by
/// a lake, the SDK's ground reads): the nearer of its drawn shore's (DistanceToShore,
/// within `reach`) and a river bed's (DistanceToRiverBed), k_FarFromFreshWater with neither
[[nodiscard]] float WaterlineAt(const ShoreIndex& shore, const RiverBedIndex& beds, glm::vec2 place, float reach,
                                WaterlineSearch* search = nullptr);
/// The same through the land's shared indices (LandMaps::shore and bedIndex, made once a land), either none for none
[[nodiscard]] float WaterlineAt(const std::shared_ptr<const ShoreIndex>& shore,
                                const std::shared_ptr<const RiverBedIndex>& beds, glm::vec2 place, float reach,
                                WaterlineSearch* search = nullptr);

/// What the mods read of a land, as plain reads, so that the game (from its island) and a tool (from a land's file,
/// with no renderer) read the same: a cell's ground as the game reads it (terrain_material::AtCell), its land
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
	/// whether a cell is fresh water (FreshWaterMapOf's map, kept by the reader for its land); left empty, none
	std::function<bool(glm::u16vec2)> freshWater;
	/// the metres from a place to the waterline of the land's fresh water, searched within the reach given
	/// (mod_nature_land::WaterlineAt over the reader's maps); left empty, none anywhere
	std::function<float(glm::vec2, float)> waterline;
	std::span<const lnd::LNDCountry> countries;
	std::span<const LandMaterialInfo> materials;
	/// the land is volcanic (VolcanicLandOf, kept by the reader for its land): its generic ground is volcanic too
	bool volcanicLand {false};
	/// whether the sea is near a cell (SeaNearMapOf's map, kept by the reader for its land); left empty, nowhere
	std::function<bool(glm::u16vec2)> seaNear;
	/// the land's cells a side (LandIslandInterface::GetCellsPerSide): the maps below are side by side, a cell's index x
	/// times the side plus z. Every reader gives its land's: none is taken for it (0, no cell)
	int side {0};
	/// the land's materials' words, by material index (the mods' resolved words); empty, none
	std::span<const MaterialWord> words;
};
/// Whether a cell of a land map of `side` cells a side (by x then z, as FreshWaterMapOf makes them) is set; a cell off
/// the map is not
[[nodiscard]] bool MapAt(const std::vector<bool>& map, int side, int x, int z);
/// Whether a land is volcanic (mod_biomes::IsVolcanicLand): its cells above the sea's level and off the water, every
/// fourth along x and z, read volcanic by their drawn colour at their middle
[[nodiscard]] bool VolcanicLandOf(const LandReads& land);
/// Whether the sea is within mod_biomes::k_SeaShoreDistance of each of a land's cells, `side` by `side` (index x times
/// the side plus z): a cell at the sea's level that is no fresh water (the reads' fresh-water map, else its ambient type), or
/// one off the land's blocks, and the cells within that many cells of it along x and z
[[nodiscard]] std::vector<bool> SeaNearMapOf(const LandReads& land);
/// A land's fresh water, a cell each of its `side` by `side` (index x times the side plus z): mod_water::FreshWaterOf of its
/// cells as the reads give them, low where a cell is water or at the sea's level (land_heights::k_SeaLevelAltitude), its
/// fresh-water ambient types (mod_ground::IsFreshWater) marking the lakes they lie in, and the cells under the river
/// beds' triangles (land_prints::RiverBedTriangles) fresh
[[nodiscard]] std::vector<bool> FreshWaterMapOf(const LandReads& land, const mod_water::Rules& rules,
                                                std::span<const glm::vec2> riverBeds = {});
/// A land's maps the mods read, made together from its reads (their cells, altitudes, noise, countries and materials)
/// and its streams' beds' and channels' triangles: its fresh water by the rules, its drawn shore (ShoreIndexOf, the
/// corners' heights as the land's mesh draws them: DrawnCornerHeight), the beds' index by the channels, where the sea is
/// near by that fresh water, and whether it is a volcanic land, each as its own function
/// makes it, at the reads' side
struct LandMaps
{
	int side {0};
	std::vector<bool> fresh;
	/// (the two indices made once a land and shared by every reader, never copied)
	std::shared_ptr<const ShoreIndex> shore;
	std::shared_ptr<const RiverBedIndex> bedIndex;
	std::vector<bool> seaNear;
	bool volcanicLand {false};
};
/// The height (metres) the land's mesh draws a cell's first corner at, x and z among the reads' cells: its altitude in
/// land_heights::k_HeightUnit, 0 at the sea's level (land_heights::k_SeaLevelAltitude or less) as the mesh flattens it;
/// none off the land's blocks
[[nodiscard]] std::optional<float> DrawnCornerHeight(const LandReads& land, int x, int z);
[[nodiscard]] LandMaps LandMapsOf(const LandReads& land, const mod_water::Rules& rules, std::span<const glm::vec2> riverBeds,
                                  std::span<const glm::vec2> channels);

} // namespace openblack::mod_nature_land
