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
#include <bitset>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "ModBiomes.h"
#include "ModGround.h"

struct ModSdkPlantWords;

/// The mods' plants (docs/wiki/sdk/plants.md): a plant kind as the game keeps it, and where a cell grows its plants.
/// The plants are a decoration drawn only: they are placed by a hash of the cell, the kind and the plant's number, the
/// same every time, with no draw from the game's random streams, and nothing of the game reads them. Pure rules
namespace openblack::mod_plants
{

/// A plant kind a mod defined, its grounds and conditions read
struct Kind
{
	/// `<modid>:<name>`
	std::string id;
	std::string mod;
	/// its sprite's or its mesh's path in its mod (`assets/<name>`, `assets/<name>`); one of them empty
	std::string texture;
	std::string mesh;
	/// the terrain materials it grows on, by their numbers (k_ModSdkGrounds)
	std::bitset<64> grounds;
	/// the conditions a cell meets for it, any one of them (none: every cell of its grounds): the cell's water, its
	/// coast line, and its ambient types, as the cell's flags hold them
	bool nearWater {false};
	bool nearCoast {false};
	std::bitset<16> nearAmbients;
	/// its plants a cell, a fraction kept by each cell's hash (its definition's whole number scaled by its settings)
	float density {0.0f};
	/// the share of its plants (0 to 1) kept in the shallows, where the land meets the water and is flattened to its
	/// level (its group's `<group>_shallows`, percent): none by default, every plant there left out as on the sea
	float inShallows {0.0f};
	/// its height from and to, in metres; for a flat sprite, its length along the ground
	float least {0.0f};
	float most {0.0f};
	/// a sprite that lies on the ground, on the land's slope, rather than standing upright
	bool flat {false};
	/// an upright sprite that turns to face the camera (`shape = "billboard"`), rather than a plane turned and leant by
	/// its plant (`"plane"`, the default)
	bool billboard {false};
	/// an upright sprite's planes, not a billboard's: 1 (a plane), or 2 or 3 crossed about its upright at fixed angles,
	/// a half turn shared among them (`shape = "cross"`, `"cross3"`), turned together by its plant's turn
	uint8_t planes {1};
	/// the steepest ground it grows on, in degrees (90: any)
	float maxSlope {90.0f};
	/// a sprite that grows only where the land's own colour at its foot is dark ground (DarkGround)
	bool darkGround {false};
	/// a kind that grows only on the materials of its grounds whose texture is green (GreenGround of its mean colour;
	/// `on_ground_colour = "green"`), so on a land whose "earth" is drawn as grass
	bool greenGround {false};
	/// a sprite's saturation about its luminance: 1 its own colours, 0 grey, up to 2
	float saturation {1.0f};
	/// the group of its mod's settings that adjust it (GroupSettings); none when empty
	std::string group;
	/// a sprite whose leaves take the ground's colour at its foot (its tint picture, TintOf), rather than its own
	bool tinted {false};
	/// the most metres from fresh water it grows (`near_fresh_water`: a cell whose centre is that near a fresh-water
	/// cell's, mod_ground::IsFreshWater); 0 anywhere
	float nearFreshWater {0.0f};
	/// its share of the Serapeum Library's draw distance (its group's `<group>_distance`, percent, 10 to 100): it is drawn
	/// to that much of it
	float distanceShare {1.0f};
	/// what its tint picture's luminance is multiplied by, so its leaves' mean is the ground's colour (TintPicture)
	float tintGain {1.0f};
	/// the biomes it grows in (mod_biomes::Biome's bits; none for any), each plant's read at its foot as its cell is made;
	/// with `biomeReplace` they alone decide where it grows, its grounds left aside (`biome_mode = "replace"`)
	std::bitset<mod_biomes::k_BiomeNames.size()> biomes;
	bool biomeReplace {false};
	/// it grows only on a desert land (`land = "desert"`, mod_plants::DesertLandOf): the cacti (user, 2026-12-15)
	bool desertLand {false};
	/// it grows only on the lands that are not desert lands (`land = "not_desert"`): the green grass, the meadows' and
	/// forests' kinds (user, 2026-12-16: the desert lands showed grass everywhere)
	bool notDesertLand {false};
	/// the words it grows by (`words = { biomes, grounds }`): the biome words (k_ModSdkBiomeWords' indices) and the ground
	/// words (k_ModSdkGroundWords') of the land's materials it grows on, each set none for any. A kind with words grows
	/// by its cell's materials' words alone (WordShareOf), its grounds and biomes left aside
	std::bitset<16> wordBiomes;
	std::bitset<16> wordGrounds;
	/// a kind's own patches (`patch = { metres, mean }`): their size and the share of its ground they cover; 0 for the
	/// Serapeum Library's own size and k_PatchMean
	float patchMetres {0.0f};
	float patchMean {0.0f};
	/// the slope its plants start to thin at (`slope = { full, none }`, degrees): all of them up to it, then fewer evenly to
	/// none at maxSlope; at or past maxSlope, none
	float slopeFull {90.0f};

	/// It grows by its words (wordBiomes, wordGrounds)
	[[nodiscard]] bool ByWords() const noexcept { return wordBiomes.any() || wordGrounds.any(); }
};

/// A kind's words, patches and slope as its mod gave them (ModSdkPlantWords: word bits, thousandths), set on it: its word
/// sets, its patches' size and mean when given, and its soft slope (its max slope the one it grows none at)
void ApplyWords(Kind& kind, const ModSdkPlantWords& words);

/// A group's amount preset as a percent of its plants (`<group>_amount`): off 0, sparse or few 50, normal 100, lush or
/// many 160; none for another word
[[nodiscard]] std::optional<int64_t> AmountPercent(std::string_view word);
/// A choice setting's amount as a percent, by the word it chose among its values (in whatever order they are listed);
/// none for a value out of its list or a word that is not an amount
[[nodiscard]] std::optional<int64_t> ChosenAmountPercent(int64_t value, std::span<const std::string> choices);

/// A land material's words, by their indices (k_ModSdkBiomeWords, k_ModSdkGroundWords), -1 for none
struct MaterialWord
{
	int8_t biome {-1};
	int8_t ground {-1};
};
/// Whether a material of these words is one a kind of words grows on: a word of each of its sets (a set of none takes any,
/// and a material with no word at all is none's)
[[nodiscard]] bool GrowsOnWords(const Kind& kind, MaterialWord words);
/// The same rule for any word sets (a critter kind's)
[[nodiscard]] bool WordsMatch(const std::bitset<16>& biomes, const std::bitset<16>& grounds, MaterialWord words);
/// A cell's words as the plants read them most: those of the material drawn most there (the painted first when its share
/// is at least a half, else the second), from the land's materials' words by index; none off the land's materials
[[nodiscard]] MaterialWord WordsDrawnMost(const mod_ground::DrawnMaterials& drawn, std::span<const MaterialWord> words);

/// The ground's colour a kind grows on (`on_ground_colour`): any (the default), dark ground at a sprite's foot
/// (DarkGround), or a green material (GreenGround)
inline constexpr int64_t k_AnyGroundColour = 0;
/// An upright sprite's shape (`shape`): a plane of its own turn (the default), a billboard facing the camera, or two or
/// three planes crossed
inline constexpr int64_t k_PlaneShape = 0;
inline constexpr int64_t k_BillboardShape = 1;
inline constexpr int64_t k_CrossShape = 2;
inline constexpr int64_t k_Cross3Shape = 3;
/// A shape by its name ("plane", "billboard", "cross", "cross3"); nothing for another
[[nodiscard]] std::optional<int64_t> ShapeOf(std::string_view name);
inline constexpr int64_t k_DarkGroundColour = 1;
inline constexpr int64_t k_GreenGroundColour = 2;

/// A kind from a mod's definition: its grounds and conditions by their names (one a line); nothing, with the reason,
/// for a ground or a condition the game has not
[[nodiscard]] std::optional<Kind> MakeKind(std::string_view mod, std::string_view name, std::string_view texture,
                                           std::string_view mesh, std::string_view grounds, std::string_view near,
                                           int64_t density, int64_t sizeLeast, int64_t sizeMost, std::string& error,
                                           bool flat = false, bool tinted = false, int64_t shape = k_PlaneShape,
                                           int64_t maxSlope = 90, int64_t groundColour = k_AnyGroundColour,
                                           int64_t saturation = 100, std::string_view group = {}, int64_t nearFreshWater = 0,
                                           std::string_view biomes = {}, bool biomeReplace = false, bool desertLand = false);

/// What a group of a plant mod's settings sets for its kinds (each read from the mod's `<group>_<what>` setting, and
/// nothing where the mod declares none): their density and size in percent of their own, their steepest ground in
/// degrees, whether a sprite takes the ground's colour, its saturation in percent of its own, and whether an upright
/// sprite faces the camera (`<group>_shape`, a choice of "plane" and "billboard")
struct GroupSettings
{
	std::optional<int64_t> density;
	std::optional<int64_t> size;
	std::optional<int64_t> maxSlope;
	std::optional<bool> tint;
	std::optional<int64_t> saturation;
	std::optional<bool> billboard;
	/// with `billboard` false, an upright sprite's planes (1, 2 or 3; Kind::planes)
	std::optional<uint8_t> planes;
	/// the share of its plants kept in the shallows, percent (Kind::inShallows)
	std::optional<int64_t> shallows;
};
/// A kind as its definition gave it, with what its group's settings set: its density and both its heights scaled (a
/// density at least 0) and its saturation scaled (at most 2), its max_slope, tint (only for a sprite with its tint
/// picture, `tintable`) and shape (an upright sprite's) in their place; the rest as defined
[[nodiscard]] Kind Adjusted(const Kind& defined, const GroupSettings& settings, bool tintable);

/// A mod's settings for all its plant kinds at once, in percent, over each kind's group's: its plants a cell and its
/// size (docs/wiki/sdk/plants.md#a-mods-settings-for-all-its-kinds)
inline constexpr std::string_view k_AllDensitySetting = "all_density";
inline constexpr std::string_view k_AllSizeSetting = "all_size";
/// A mod's preset over all its kinds: a choice of off, sparse, normal and lush (AmountPercent)
inline constexpr std::string_view k_AllAmountSetting = "all_amount";

/// A plant kind's own settings, its mod's list setting `kinds` (docs/wiki/sdk/plants.md#each-kinds-own-settings), each
/// absent where the mod declares no such field: whether it grows at all, its density and size (percent of what its
/// group left), the steepest ground (degrees) and the biomes it may grow in (the set's bits, mod_biomes::Biome's order)
struct KindSettings
{
	std::optional<bool> enabled;
	std::optional<int64_t> density;
	std::optional<int64_t> size;
	std::optional<int64_t> maxSlope;
	std::optional<uint64_t> biomes;
};
inline constexpr std::string_view k_KindsList = "kinds";
/// A kind with its own settings over its group's: off, no plant; its density and heights scaled; the steeper of its
/// slopes kept out; its biomes narrowed to those checked (every biome checked leaves it as it was; none, no plant)
[[nodiscard]] Kind WithKindSettings(Kind kind, const KindSettings& settings);
/// A kind's own settings from its list item's fields by name (enabled, density, size, max_slope, biomes), as the Mods
/// tab's preview is given them
[[nodiscard]] KindSettings KindSettingsOf(std::span<const std::pair<std::string, int64_t>> values);

/// The Mods tab's preview of a kind (graphics::ModPlantPreview): a patch about the origin (`patch` metres a side, its
/// size by PreviewFrameOf), its ground in the biome's colour, and the kind's plants on it as many as its density gives
/// that patch (at least 8, at most 60), each placed, sized and turned by a hash of its number; a row each (a row for each
/// of an upright kind's crossed planes, turned apart as the land's): foot and height, width and turn (cosine, sine) and 1
/// for a flat sprite lying on the patch, colour and 1 for a plant swaying
inline constexpr float k_PreviewPatch = 4.0f;
struct PreviewPlant
{
	glm::vec4 foot {0.0f};
	glm::vec4 shape {0.0f};
	glm::vec4 colour {1.0f};
};
[[nodiscard]] std::vector<PreviewPlant> PreviewPlantsOf(const Kind& kind, float aspect, float patch = k_PreviewPatch);
/// How the preview frames a kind: its patch's side (four times the kind's tallest, or longest lying flat, from 0.8 to
/// 4 m), the camera's eye and the point it looks at, about the origin and turned by `yaw` about the upright: the
/// kind's tallest (a flat kind's patch) filling about 60% of the preview's 45 degree view, from 20 degrees above for an
/// upright or mesh kind and 55 for a flat one
struct PreviewFrame
{
	float patch {k_PreviewPatch};
	glm::vec3 eye {0.0f};
	glm::vec3 target {0.0f};
};
[[nodiscard]] PreviewFrame PreviewFrameOf(const Kind& kind, float yaw);
/// The biome a preview's ground shows: the first of the kind's biomes, a meadow for a kind of any; and its colour
[[nodiscard]] mod_biomes::Biome PreviewBiomeOf(const Kind& kind);
[[nodiscard]] glm::vec3 BiomeColour(mod_biomes::Biome biome);

/// Whether a colour of the land (its block texture's, 0 to 255 a channel) is dark ground: grey to black (value and
/// saturation below 0.35), or brown (a hue from 15 to 45 degrees, saturation at least 0.2, value at most 0.65).
/// vs_plant.sc's DarkGround is the same rule
[[nodiscard]] bool DarkGround(uint8_t red, uint8_t green, uint8_t blue);

/// Whether a material's texture, by its mean colour (0 to 1 a channel), is green: a hue from 55 to 180 degrees
/// (olive to green) of saturation at least 0.5. The original lands' grass textures are (hues of 69 to 71 degrees,
/// saturations of 0.55 to 0.71), and so are Land 1's two green "earth" ones (61 and 66 degrees) and its green heath, its
/// heather (58 degrees, 0.75), not its brown earth (38 degrees) or its rocks, mossy or not (saturations below 0.46)
[[nodiscard]] bool GreenGround(glm::vec3 colour);

/// The land's slope at a place, in degrees, from its heights half a metre either side of it along x and along z
/// (a metre apart): the steepest way's rise over the metre
[[nodiscard]] float SlopeDegrees(glm::vec2 heightsAlongX, glm::vec2 heightsAlongZ);
/// Whether a kind grows on ground of that slope, in degrees: no steeper than its max_slope
[[nodiscard]] bool GrowsOnSlope(const Kind& kind, float degrees);
/// Whether a plant of a kind with a soft slope (`slope = { full, none }`) is kept on ground that steep: always up to its
/// slopeFull, never from its maxSlope, and between them by a hash of its place against the share left, falling evenly
[[nodiscard]] bool KeptOnSlope(const Kind& kind, float degrees, glm::vec2 place);

/// What a tinted sprite's tint picture is kept under in the texture cache, after the sprite's own name
inline constexpr std::string_view k_TintSuffix = "#tint";

/// The share (0 to 1) of a sprite's texel that takes the ground's colour when the sprite has no mask: its leaves,
/// the green to yellow-green hues of some saturation; the reds, yellows, purples, blues, whites and greys keep their own
/// colour. Each bound is a short ramp, so no hard edge runs through a blade
[[nodiscard]] float TintShare(uint8_t red, uint8_t green, uint8_t blue);

/// A tinted sprite's second picture, the same size: each texel's luminance in red, the share of it that takes the
/// ground's colour in green (0 to 255), its alpha as the sprite's; and the gain that brings the mean luminance of the
/// tinted texels drawn by the cut-out to 1, so the leaves are on the whole the ground's colour, their own light and
/// dark kept (1 when there are none, at most 4)
struct TintPicture
{
	std::vector<uint8_t> texels;
	float gain {1.0f};
};
/// From the sprite's RGBA texels, and its mask's (white tinted, black kept; its red read) or none, when the share
/// comes from TintShare
[[nodiscard]] TintPicture TintOf(std::span<const uint8_t> rgba, std::span<const uint8_t> mask);

/// Whether a cell of that terrain material and flags (as sdk.world.ground gives them) grows the kind
[[nodiscard]] bool Grows(const Kind& kind, uint32_t material, uint32_t flags);

/// What the kinds give the plants a cell makes, as one number: their densities, heights, slopes and shapes (billboard,
/// flat, planes), each kind in its order; a cell's plants are made again when it changes (a group's setting changed in
/// the Mods tab), so a shape changed in play takes effect at once
[[nodiscard]] uint64_t CellsToken(std::span<const Kind> kinds);

/// A place as the biomes read it (mod_biomes::Place), from what the plants read of it: the colour the land draws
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
/// The plants' share and height at a distance from the nearest footprint, across a margin of that many metres: none on
/// a footprint, then a smooth rise to all at the margin's outer side (all where the margin is 0)
[[nodiscard]] float FootprintRamp(float distance, float margin);
/// The triangles of a block's corners (three a triangle) whose box meets the box (x, z) from `low` to `high`, added to
/// `into`: with a cell's box grown by the margin, those its plants may lie within the margin of
void TrianglesNear(std::span<const glm::vec2> corners, glm::vec2 low, glm::vec2 high, std::vector<PrintTriangle>& into);
/// How far a place lies from the nearest of the triangles, as a share of the margin: 0 on one, 1 at the margin or
/// farther (1 with none); with no margin, 0 on one and 1 off them. The plants' footprints' share before its ramp
/// (FootprintRamp of it across a margin of 1)
[[nodiscard]] float FootprintDistanceShare(glm::vec2 place, std::span<const PrintTriangle> near, float margin);

/// Whether a colour of the land at a plant's foot (0 to 255 a channel) is near white, as a drawing printed on the land
/// is (value at least 0.8 and saturation at most 0.2): a tinted sprite takes no colour from it, keeping its own.
/// vs_plant.sc's NearWhite is the same rule
[[nodiscard]] bool NearWhite(uint8_t red, uint8_t green, uint8_t blue);

/// Whether a plant whose foot is on the land flattened to the water's level is kept there, in the shallows: only for a
/// kind with a share in them (Kind::inShallows), not on a water cell (its flags' k_ModSdkGroundWater: the sea or a
/// lake itself), and by the plant's turn against that share. Its shader fades it into the water as the land fades
/// (vs_plant.sc, the block texture's coast alpha)
[[nodiscard]] bool KeptInShallows(const Kind& kind, float turn, uint32_t flags);

/// The land is flattened to the sea's level, 0, where it meets the sea: a plant's foot no higher than this stands on
/// the water's surface, and is left out
inline constexpr float k_SeaLevelFoot = 0.05f;
/// Whether a plant whose foot is at that height of the land grows: above the sea's surface only
[[nodiscard]] constexpr bool AboveTheSea(float ground)
{
	return ground > k_SeaLevelFoot;
}

/// A plant placed in a cell
struct Plant
{
	/// the kind, by its index in the kinds given
	size_t kind {0};
	/// its place in the game's units
	glm::vec2 position {0.0f};
	/// its height in metres, its turn about its upright in turns (0 to 1), and a shade of its colour (0 to 255)
	float height {0.0f};
	float turn {0.0f};
	uint8_t shade {0};
	/// the lean of its upright along x and z, each within k_MostLean of upright (a plane's)
	glm::vec2 lean {0.0f};
	/// its pick (0 to 1) when the drawing thins the plants out with the distance and to its budget, from a hash of its
	/// own (the other draws stay as they were)
	float pick {0.0f};
};

/// The most a plant's upright leans along x or along z, for each unit up (about 8 degrees)
inline constexpr float k_MostLean = 0.15f;

/// No fresh water near a cell
inline constexpr float k_FarFromFreshWater = 1.0e9f;

/// A cell's ground: its terrain material and its flags, as sdk.world.ground gives them, and the other material the land
/// draws it with (mod_ground::DrawnOf): the first, weighing `drawnShare` of the cell's colour, the terrain material
/// (the second) the rest (none: drawnShare 0); and whether each one's texture is green (GreenGround)
struct Ground
{
	uint32_t material {0};
	uint32_t flags {0};
	uint32_t drawn {0};
	float drawnShare {0.0f};
	bool green {false};
	bool drawnGreen {false};
	/// the metres from the cell's centre to the nearest fresh-water cell's (0 for one itself), k_FarFromFreshWater
	/// where none is near
	float freshWater {k_FarFromFreshWater};
	/// a river bed lies over it (mod_water::MarkRiverBeds): its fresh water is the bed's, whose edge is read from the
	/// bed's own triangles (DistanceToRiverBed) rather than from the cell's
	bool riverBed {false};
	/// the sea is within mod_biomes::k_SeaShoreDistance of the cell (a cell at the sea's level and not fresh water, or
	/// off the land's blocks); read for the cell itself only
	bool nearSea {false};
	/// the two materials the land draws at the cell's corner (its first, at its x and z) and their shares, none off the
	/// land; a plant's foot reads its biome by its cell's four corners' blended as the land blends them (BlendedColour),
	/// so a biome's edge follows the ground's drawn one instead of the cells
	std::optional<mod_ground::DrawnMaterials> painted;
	/// the words of the two painted materials (painted's first, then its second), from the land's materials' words
	MaterialWord firstWords;
	MaterialWord secondWords;
};

/// The share of a cell (0 to 1) drawn with materials a kind of words grows on (GrowsOnWords): the painted first's share
/// where it grows on its words, plus the second's where it grows on that one's; 0 off the land
[[nodiscard]] float WordShareOf(const Kind& kind, const Ground& ground);

/// The share of a cell (0 to 1) drawn with materials a kind grows on: the terrain material's share (1 - drawnShare)
/// where the kind grows on it, and the drawn material's where it grows on that, each only where it is green for a kind
/// of green ground (for which a material of a ground the game has not, past k_ModSdkGrounds, counts as one of its
/// grounds); 1 or 0, as Grows, for a cell drawn with its terrain material alone; 0 for a kind of near_fresh_water on a
/// cell whose nearest edge along its row or column (its centre's distance less a cell) is farther from fresh water
[[nodiscard]] float ShareOf(const Kind& kind, const Ground& ground);

/// A cell and its eight neighbours, by their offsets along x and z from -1 to 1: [(dz + 1) * 3 + (dx + 1)], the cell
/// itself at 4
using Around = std::array<Ground, 9>;

/// How far into a cell, in cells, its plants of a kind thin out towards a neighbour that does not grow the kind
inline constexpr float k_BorderFade = 0.5f;

/// The share of a kind's plants kept at a place in a cell (0 to 1 along x and z) whose neighbours do (true) or do not
/// grow the kind, as Around orders them: 0 on the edge of a neighbour that does not, rising evenly to 1 at
/// k_BorderFade from it, and 1 where every neighbour does
[[nodiscard]] float BorderShare(glm::vec2 inCell, const std::array<bool, 9>& grows);
/// A kind's share at a place in a cell (0 to 1 along x and z) blended from its share of the cell and its neighbours'
/// (as Around orders them), each at its cell's middle: bilinear between the four middles about the place, so the share
/// runs on across a cell's edge with no step (user, 2026-12-16: patches showed as squares)
[[nodiscard]] float BlendedShare(glm::vec2 inCell, const std::array<float, 9>& shares);
/// The colour the land draws at a place in a cell (0 to 1 along x and z, `world` the place in metres): its four corners'
/// drawn colours there (Ground::painted, its own and its neighbours' at +x, +z and both) blended as the land blends
/// them, bilinear across the cell; none when a corner has none
[[nodiscard]] std::optional<glm::vec3> BlendedColour(glm::vec2 inCell, glm::vec2 world, const Around& around,
                                                     std::span<const LandMaterialInfo> materials);
/// The place in a cell a kind's share is read at: its own, moved by up to k_PatchWarp of a cell by a slow noise of its
/// place in the world (metres), so a patch's edge winds instead of running along the cells
inline constexpr float k_PatchWarp = 0.3f;
inline constexpr float k_PatchNoiseMetres = 14.0f;
[[nodiscard]] glm::vec2 PatchPlace(glm::vec2 inCell, glm::vec2 world, uint64_t seed);
/// A plant's size by its share of its patch (its kept share over the most about it): smaller towards a patch's edge,
/// whole within it
[[nodiscard]] float PatchSize(float share);
/// The patches' noise at a place in the world (metres): three octaves of a smoothed value noise from `metres` across,
/// 0 to 1, seeded (the kind); and how much of a kind grows there by it (0 in a gap, 1 at a patch's heart), its mean
/// over the land about k_PatchMean (user, 2026-12-16: the noise leads the plants' density, the ground its envelope)
[[nodiscard]] float PatchNoise(glm::vec2 world, float metres, uint64_t seed);
inline constexpr float k_PatchMean = 0.5f;
/// (`mean`: a kind's own share of its ground its patches cover, its `patch` key's; the library's k_PatchMean by default)
[[nodiscard]] float PatchDensity(float noise, float mean = k_PatchMean);
/// How wide a kind's patches are (metres): `metres` for a kind of 10 plants a cell, wider for denser kinds (grass),
/// narrower for sparser ones (shrubs), from half to twice
[[nodiscard]] float PatchMetres(const Kind& kind, float metres);

/// The share of its reach from the waterline over which a kind of near_fresh_water keeps all its plants
inline constexpr float k_WaterlineFull = 0.5f;

/// The share of a kind of near_fresh_water's plants kept `metres` from the waterline (the edge of the nearest
/// fresh-water cell): all of them within k_WaterlineFull of its `reach`, then fewer evenly to none at the reach, so they
/// stand in a band along the water; 1 for a reach of 0 (no such rule)
[[nodiscard]] float WaterlineShare(float metres, float reach);

/// The metres from a place in a cell (0 to 1 along x and z) to the waterline of the cells' fresh water but the river
/// beds' (Ground::riverBed): 0 in such a fresh-water cell, else to the nearest edge or corner of such a neighbour
/// (Ground::freshWater 0), else, with no river bed among the nine, the cell's own distance less a cell, and
/// k_FarFromFreshWater with one (the bed's own distance decides there)
[[nodiscard]] float WaterlineDistance(glm::vec2 inCell, const Around& around);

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
/// The metres from a place to the nearest river bed's triangle in its cell and its eight neighbours (0 on a bed),
/// k_FarFromFreshWater with none there
[[nodiscard]] float DistanceToRiverBed(const RiverBedIndex& index, glm::vec2 place);

/// The plants of a cell (its x and z among the map's cells) and its neighbours' grounds: for each kind that grows
/// there, its density times `density` (0 to 1) times its share of the cell (ShareOf) plants, the fraction left given to one
/// more plant by the hash, each placed in the cell, sized between its kind's heights, turned and shaded by the hash, and kept
/// by the hash with the share BorderShare gives its place times BlendedShare's of the most about it (its size by
/// PatchSize of that), so a kind thins out towards a ground it does not grow on and runs on round between cells, and a kind
/// of near_fresh_water with the share WaterlineShare gives its place; added to `plants`
void PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, const Around& around, float density, std::vector<Plant>& plants);
/// The same, a kind of near_fresh_water's place also as near the river beds as `riverBedDistance` says (metres to the
/// nearest bed, DistanceToRiverBed) where a river bed is among the cell and its neighbours; with `patchMetres`, each
/// kind's plants also led by the patches' noise at their place (PatchNoise, PatchDensity), sized by it; with `onlyKind`,
/// that kind's alone (the plants of every kind in turn are those of all at once)
/// and with `candidates` (a kind's alone), its plants from that candidate on, at most `mostCandidates` of them: true once its
/// last is made, else `candidates` the next to make (the plants of every part in turn are those of all at once)
bool PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, const Around& around, float density,
              const std::function<float(glm::vec2)>& riverBedDistance, std::vector<Plant>& plants, float patchMetres = 0.0f,
              std::optional<size_t> onlyKind = std::nullopt, uint32_t* candidates = nullptr,
              uint32_t mostCandidates = std::numeric_limits<uint32_t>::max());
/// The same with every neighbour of the cell's own ground
void PlantsOf(glm::u16vec2 cell, std::span<const Kind> kinds, uint32_t material, uint32_t flags, float density,
              std::vector<Plant>& plants);

} // namespace openblack::mod_plants
