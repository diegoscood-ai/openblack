/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>

#include "ModData.h"

/// The grass's habitat map (docs/wiki/sdk/grass.md#placement): what the land offers a grass row at each 5 m of it, one
/// RGBA8 texel each, x-major ([(x * side + z) * 4 + channel]): R the metres to fresh water, G the metres to the sea, B
/// the ground's fertility, A the slope. Made from the land's own reads, given as plain inputs here, so a test builds it
/// from a synthetic land; the water channels once a land, the others a tile (a block of 16 x 16 cells, 32 x 32 texels)
/// at a time
namespace openblack::mod_habitat
{

/// A texel's side in metres, and a tile's in texels (one block of the land, 160 m)
inline constexpr float k_TexelMetres = 5.0f;
inline constexpr int k_TileTexels = 32;
/// R and G hold metres in steps of a quarter, up to 63.75 m (255); A holds degrees in steps of a half, up to 127.5
inline constexpr float k_MetresStep = 0.25f;
inline constexpr float k_SlopeStep = 0.5f;
inline constexpr float k_MostMetres = 255.0f * k_MetresStep;
/// The fertility's blur: a Gaussian 12 m across at half its height (its sigma 12 / 2.355 m), out to three sigmas
inline constexpr float k_FertilityBlurMetres = 12.0f;

/// A value as its channel holds it: rounded to the channel's step, clamped to 0 to 255; and back
[[nodiscard]] uint8_t MetresByte(float metres);
[[nodiscard]] float MetresOf(uint8_t byte);
[[nodiscard]] uint8_t SlopeByte(float degrees);
/// The slope's byte from its normal's y (its cosine) by the fixed table k_SlopeCosines, with no acos: what SlopeByte of
/// its degrees gives, the same on every machine
[[nodiscard]] uint8_t SlopeByteOfCosine(float cosine);
[[nodiscard]] float SlopeOf(uint8_t byte);
[[nodiscard]] uint8_t ShareByte(float share);

/// A water feature on the ground (x and z, metres): a piece of a drawn shore, or a triangle of a river's water
struct Segment
{
	glm::vec2 a {0.0f};
	glm::vec2 b {0.0f};
};
struct Triangle
{
	glm::vec2 a {0.0f};
	glm::vec2 b {0.0f};
	glm::vec2 c {0.0f};
};
[[nodiscard]] float DistanceToSegment(glm::vec2 point, const Segment& segment);
/// 0 on or inside the triangle
[[nodiscard]] float DistanceToTriangle(glm::vec2 point, const Triangle& triangle);

/// The metres from each texel's centre ((x + 0.5, z + 0.5) times `texelMetres`) of a `side` by `side` grid to the
/// nearest of the features, clamped to `reach`: the texels a feature touches are its seeds, an exact Euclidean distance
/// transform finds each texel's nearest seed (by the seeds' centres), and the distance is measured exactly to the
/// features of that seed and its eight neighbours, the same rule at every distance (no band where one method meets
/// another); `reach` where none is near. x-major
[[nodiscard]] std::vector<float> DistanceField(int side, float texelMetres, std::span<const Segment> segments,
                                               std::span<const Triangle> triangles, float reach);

/// A separable Gaussian blur of a `side` by `side` grid (x-major) by `sigma` texels, out to three sigmas, the edges
/// held (each value past an edge the edge's)
[[nodiscard]] std::vector<float> Blurred(std::span<const float> values, int side, float sigma);

/// The fertility of a material the map knows nothing of: no mod's value, no colour read and no word the habitat's data
/// gives (WordFertilityOf); the fertility is to choose the rows' types, never to thin the grass
inline constexpr float k_AverageFertility = 0.6f;

/// The habitat's data table (docs/wiki/sdk/habitat.md#its-data): `data.habitat.<ground word>.fertility`, a whole
/// percent, the fertility of a land texture of that ground word whose colour was not read
inline constexpr std::string_view k_HabitatTable = "habitat";
inline constexpr std::string_view k_FertilityField = "fertility";
/// Whether a data entry is the habitat's (kept apart from the game's tables, as the grass's are)
[[nodiscard]] bool IsHabitatEntry(const mod_data::Entry& entry);
/// Each ground word's fertility (0 to 1) as the habitat's data gives it, in `words`' order (k_ModSdkGroundWords); none
/// where no entry gives one, the last entry of a word winning (the load order). An entry of another word or field, or
/// a value past 0 to 100, is left out with a line
struct WordFertility
{
	std::vector<std::optional<float>> fertility;
	std::vector<std::string> lines;
};
[[nodiscard]] WordFertility WordFertilityOf(std::span<const mod_data::Entry> entries, std::span<const std::string_view> words);

/// The habitat mod's id: the map is made only while it is on (its own mod, docs/wiki/sdk/habitat.md); the grass loads
/// after it and, without it, draws with the coast fade alone
inline constexpr std::string_view k_HabitatMod = "habitat";
/// Whether the habitat mod runs in this game: a mod of its id switched on and not refused (ModLoaderStatus::mods)
template <typename Mods>
[[nodiscard]] bool HabitatModOn(const Mods& mods)
{
	return std::ranges::any_of(mods, [](const auto& mod) { return mod.id == k_HabitatMod && mod.active; });
}

/// The building mask's soft edge (metres)
inline constexpr float k_BuiltEdge = 2.0f;
/// The farthest a footprint or field is measured from a texel (R holds no more): enough for the edge, and near enough
/// that a texel's value comes from its own tile and its neighbours' footprints alone
inline constexpr float k_BuiltReach = 8.0f;
/// The share of the grass a sparse print keeps on it (the temple's courtyard): a look constant, the grass thin there rather
/// than gone, as the user chose (2026-12-27)
inline constexpr float k_SparsePrintCover = 0.3f;
/// The height the grass keeps on a sparse print, so the courtyard reads as a short lawn (the temple's door and the hand
/// before it stay in sight): a look constant (2026-12-27)
inline constexpr float k_SparsePrintHeight = 0.35f;
/// A path's width when its source gives none (the land's footpaths), metres
inline constexpr float k_PathWidth = 3.0f;

/// The map: the ground the grass's shader reads, four bytes a texel (R the metres to the nearest building's footprint or
/// field, 0 on one, up to k_BuiltReach; G the sand word's share; B the fertility; A the slope), and the water the rows' types
/// will read, two a texel (the metres to fresh water, to the sea)
struct Map
{
	int side {0};
	std::vector<uint8_t> ground;
	std::vector<uint8_t> water;
	/// the masks, four bytes a texel: the metres to the nearest path's edge (0 on it, a quarter a step, up to
	/// k_BuiltReach), that path's strength (0 to 255), the painted vegetation's share (255 all, the land's .habitat
	/// NOVG), and the metres to the nearest sparse print (the temple's footprint; a quarter a step, 255 with none near)
	std::vector<uint8_t> paths;
};
/// A stretch of path on the ground (docs/wiki/sdk/grass.md#placement): its two ends (x and z), its width (metres) and
/// how worn it is, 0 to 1 (how bare the grass is on it). The land's footpaths give their links at full strength today;
/// worn ground or a mod's own paths would add theirs to the same list
struct PathSegment
{
	glm::vec2 a {0.0f};
	glm::vec2 b {0.0f};
	float width {k_PathWidth};
	float strength {1.0f};
	bool operator==(const PathSegment&) const = default;
};
/// A painted plane of the land's .habitat (mod_habitat::HabitatFile, its vertices' bytes) and its feather (FeatherOf)
struct PaintedPlane
{
	std::span<const uint8_t> plane;
	std::span<const float> feather;
};
/// What lies over a rectangle of the map: the footprints and fields (triangles), the paths, and what the land's .habitat
/// paints over the fertility and the vegetation (none where it paints nothing)
struct Over
{
	std::span<const Triangle> built;
	std::span<const PathSegment> paths;
	std::optional<PaintedPlane> fertility;
	std::optional<PaintedPlane> vegetation;
	/// the prints where the grass grows sparse (the temple's footprint), kept apart from `built`
	std::span<const Triangle> sparse;
};
/// What the ground is at a point, as a tile reads it: its fertility (0 to 1, before the blur) and its sand word's share
struct GroundRead
{
	float fertility {0.0f};
	float sand {0.0f};
};
struct TileReads
{
	std::function<GroundRead(glm::vec2)> ground;
	/// the slope's byte (half degrees from the vertical, SlopeByte; from the ground's normal by SlopeByteOfCosine)
	std::function<uint8_t(glm::vec2)> slopeByte;
};
/// A texel's ground before the blur: the mean of the reads at four points a quarter of a texel from its centre each way,
/// each clamped to 0 to 1
[[nodiscard]] GroundRead RawGroundOf(const TileReads& reads, int x, int z);
/// An empty map of `side` texels (nothing built, no sand, no fertility, flat), the water from the two fields
/// (DistanceField's, `side` squared each, metres)
[[nodiscard]] Map MapOf(int side, std::span<const float> fresh, std::span<const float> sea);
/// The ground of the texels from `least` to `most` (both in) made again from the reads and the footprints and fields
/// near them (triangles on the ground): the metres to the nearest footprint at each texel's centre; the sand and the
/// fertility read at four points of each texel, the fertility over a border of the blur's reach and blurred; the slope at
/// each texel's centre. The same bytes for a texel whichever rectangle made it and whatever was made before
void BuildRect(Map& map, glm::ivec2 least, glm::ivec2 most, const TileReads& reads, const Over& over);
/// A tile (k_TileTexels a side) made again: BuildRect over it
void BuildTile(Map& map, glm::ivec2 tile, const TileReads& reads, const Over& over);
/// Every tile built (BuildTile each), for the test that a whole build equals the tiles'
void BuildAll(Map& map, const TileReads& reads, const Over& over);

/// A texel's values as the shader reads them
struct Texel
{
	float built {k_BuiltReach};
	float sand {0.0f};
	float fertility {0.0f};
	float slope {0.0f};
	float fresh {k_MostMetres};
	float sea {k_MostMetres};
	float path {k_BuiltReach};
	float pathStrength {0.0f};
	float vegetation {1.0f};
	float sparse {k_MostMetres};
};
[[nodiscard]] Texel TexelAt(const Map& map, int x, int z);

/// A texel's values in whole numbers, from its bytes alone with no float (the scripts' read, sdk.habitat.at): metres in
/// thousandths (a byte a quarter metre: 250 each), shares 0 to 1000 (rounded, (byte x 1000 + 127) / 255), the slope in
/// thousandths of a degree (500 a byte)
struct WholeTexel
{
	int64_t built {0};
	int64_t sand {0};
	int64_t fertility {0};
	int64_t slope {0};
	int64_t fresh {0};
	int64_t sea {0};
	int64_t path {0};
	int64_t pathStrength {0};
	int64_t vegetation {0};
	int64_t sparse {0};
	bool operator==(const WholeTexel&) const = default;
};
/// The texel under x, z (thousandths of a metre, x-major as the map), none off the map
[[nodiscard]] std::optional<WholeTexel> WholeTexelAt(const Map& map, int64_t x, int64_t z);

/// 1 within `least` to `most`, down to 0 over `ease` outside them by a smooth step (no end: the open side)
[[nodiscard]] float Ease(float value, float least, float most, float ease);

/// The slope setting's strength the grass draws with unless the player chose another (the grass mod's "slope", 50 %)
inline constexpr float k_DefaultSlopeStrength = 0.5f;
/// Where the slope starts to thin the grass (degrees) and how much it has taken at 60, for a strength from 0 to 1: from
/// 40 degrees taking none (0) to 10 degrees taking all (1); at the default 25 degrees and 0.6 taken
struct SlopeFalloff
{
	float start {25.0f};
	float taken {0.6f};
};
[[nodiscard]] SlopeFalloff SlopeFalloffOf(float strength);
/// How much of the grass a slope keeps (degrees from the vertical) at a strength: all up to the falloff's start, easing
/// down to 1 - taken at 60, then to none at 75 (cliffs, at every strength), by smooth steps; one rule of the slope alone
[[nodiscard]] float SlopeCoverOf(float degrees, float strength = k_DefaultSlopeStrength);
/// Steep and poor ground together (grey rock faces, the user's "few dry bushes on rock walls", 2026-12-27): from 25
/// degrees on, easing to 45 by a smooth step, the cover takes the ground's fertility too, mix(1, fertility, ease); flat
/// ground and green slopes keep theirs. The meadow's and the liked rows', not the over rows'
[[nodiscard]] float SteepPoorOf(float degrees, float fertility);
/// The building mask by the metres to the nearest footprint or field: 0 on one, rising to 1 over k_BuiltEdge by a
/// smooth step
[[nodiscard]] float NotBuiltOf(float metres);
/// How much of the sand keeps grass: all up to a share of 0.3, none from 0.6, by a smooth step
[[nodiscard]] float NotSandOf(float sand);
/// The share of the grass a texel keeps where it grows today (the coast fade aside): off the buildings and fields, off
/// the paths by their strength, off sand, by the slope, and times the land's painted vegetation; the ground's fertility does
/// not thin it (it is to choose the type). vs_grass.sc's twin
[[nodiscard]] float CoverOf(const Texel& texel, float slopeStrength = k_DefaultSlopeStrength);
/// How much of the grass a sparse print keeps by the metres to its edge: k_SparsePrintCover on it, rising to all over
/// k_BuiltEdge by a smooth step (exactly all from there)
[[nodiscard]] float SparseCoverOf(float metres);
/// The share of its height a tuft keeps by the metres to a sparse print's edge: k_SparsePrintHeight on it, rising to
/// all over the same k_BuiltEdge
[[nodiscard]] float SparseHeightOf(float metres);
/// How much of the grass a path keeps by the metres to its edge and its strength: 1 - strength on it, rising to all over
/// k_BuiltEdge by a smooth step
[[nodiscard]] float NotPathOf(float metres, float strength);
/// The metres from a point to the nearest path's edge (its distance less half its width, 0 on it) and that path's
/// strength (the strongest of those as near); `reach` and 0 with none nearer
struct NearestPath
{
	float metres {0.0f};
	float strength {0.0f};
};
[[nodiscard]] NearestPath NearestPathOf(glm::vec2 point, std::span<const PathSegment> paths, float reach);

/// A grass row's likes (docs/wiki/sdk/grass.md#placement): a range of each of the map's values it grows in, each end
/// open by default, and the soft edge outside them fixed by the engine for each value (the metres to fresh water, to the
/// sea, the sand's share, the slope in degrees, the fertility's share). A row with no likes at all is the catch-all
struct Range
{
	float least {-std::numeric_limits<float>::infinity()};
	float most {std::numeric_limits<float>::infinity()};
	bool operator==(const Range&) const = default;
	[[nodiscard]] bool Open() const { return std::isinf(least) && std::isinf(most); }
};
struct Likes
{
	Range fresh;
	Range sea;
	Range sand;
	Range slope;
	Range fertility;
	bool operator==(const Likes&) const = default;
	[[nodiscard]] bool Any() const
	{
		return !fresh.Open() || !sea.Open() || !sand.Open() || !slope.Open() || !fertility.Open();
	}
	/// any of its water's ranges set: the water is read for it
	[[nodiscard]] bool OfWater() const { return !fresh.Open() || !sea.Open(); }
};
inline constexpr float k_FreshEase = 2.0f;
inline constexpr float k_SeaEase = 10.0f;
inline constexpr float k_SandEase = 0.3f;
inline constexpr float k_SlopeEase = 5.0f;
inline constexpr float k_FertilityEase = 0.1f;
/// The most rows with likes a grass takes besides its catch-all
inline constexpr size_t k_MostLikedRows = 3;
/// The most rows the grass's shader takes in one draw besides row 0 (the catch-all's place): the liked rows, or the
/// over rows in their own draw (docs/wiki/sdk/grass.md); its uniforms' arrays are this long
inline constexpr size_t k_MostShaderRows = 7;
/// How much a row likes a texel: the product of its ranges' eases
[[nodiscard]] float WeightOf(const Texel& texel, const Likes& likes);
/// The rows with likes' shares of a texel's grass, in their order, each its weight but no more than what the ones before
/// it left (their sum at most 1); the catch-all takes the rest
[[nodiscard]] std::array<float, k_MostShaderRows> SharesOf(const Texel& texel, std::span<const Likes> liked);
/// The over rows' shares of a texel: each its weight, all of them over their sum where it passes 1, so the rows that
/// like a texel split it (four flowers liking a meadow alike a quarter each) rather than the first taking it
[[nodiscard]] std::array<float, k_MostShaderRows> OverSharesOf(const Texel& texel, std::span<const Likes> over);
/// The row a draw from 0 to 1 picks by the shares: the first whose shares so far pass it (1 the first liked row), 0 the
/// catch-all past them all
[[nodiscard]] size_t RowPicked(std::span<const float> shares, float draw);

/// The metres from a point to the nearest of the triangles, 0 on or inside one, `reach` with none nearer
[[nodiscard]] float DistanceToNearest(glm::vec2 point, std::span<const Triangle> triangles, float reach);

} // namespace openblack::mod_habitat
