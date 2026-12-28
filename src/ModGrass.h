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

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Graphics/PlantLayout.h"
#include "ModData.h"
#include "ModHabitat.h"

/// The mods' grass (docs/wiki/sdk/grass.md): a grass mod declares its tufts as rows of the data stage's `grass` table,
/// one field at a time (`data.grass.meadow.pictures = "a.png,b.png"`), and the grass pass draws them over the land round
/// the camera, each row where its likes keep it (docs/wiki/sdk/grass.md#placement). Rendering only: nothing of the game
/// reads it. Pure: the rows read from the data entries
namespace openblack::mod_grass
{

/// The table a mod's grass rows are in
inline constexpr std::string_view k_Table = "grass";
/// The most pictures a grass takes (the grass shader's u_grassPictures)
inline constexpr size_t k_MostPictures = 3;
/// A tuft's height, least and most, centimetres; and the grass's density, tufts per 100 square metres
inline constexpr int64_t k_LeastHeightCm = 5;
inline constexpr int64_t k_MostHeightCm = 500;
inline constexpr int64_t k_LeastDensity = 1;
inline constexpr int64_t k_MostDensity = 6400;

/// A grass as its mod declared it: its mod, its row's name, its pictures (file names in the mod's assets/, each with
/// .png), the tufts' height from the least to the most (metres) and their density (tufts a square metre)
struct Row
{
	std::string mod;
	std::string name;
	std::vector<std::string> pictures;
	float leastHeight {0.45f};
	float mostHeight {0.85f};
	float density {2.0f};
	/// where it grows (its `<value>_min` and `_max` fields): none for the catch-all
	mod_habitat::Likes likes;
	/// an over row (`over = 1`): drawn in a sparse draw of its own over the other rows, which stay (flowers, bushes); and
	/// whether it grows on sand too (`on_sand = 1`, an over row's: the sand thins the others)
	bool over {false};
	bool onSand {false};

	bool operator==(const Row&) const = default;
};
/// A grass's rows: the catch-all, which grows wherever no other row's share takes the grass, and the rows with likes,
/// in their order (at most mod_habitat::k_MostLikedRows)
struct Rows
{
	Row catchAll;
	std::vector<Row> liked;
	/// the over rows, in their order (at most k_MostOverRows)
	std::vector<Row> over;
};
/// The most over rows a grass takes (its over draw's rows, mod_habitat::k_MostShaderRows)
inline constexpr size_t k_MostOverRows = mod_habitat::k_MostShaderRows;

/// The grass rows read from the data stage's entries, one mod's (the first grass row's mod), each in the order its first
/// field was set: its fields `pictures` (a text of file names, comma separated), `height_min`, `height_max`
/// (centimetres) and `density` (tufts per 100 m²), and its likes, `fresh_min`, `fresh_max`, `sea_min`, `sea_max`
/// (metres to fresh water, to the sea), `sand_min`, `sand_max`, `fertility_min`, `fertility_max` (percent) and
/// `slope_min`, `slope_max` (degrees). A row with no likes is the catch-all: one only (a second is an error, left out);
/// without one, the first row is taken as the catch-all and its likes are dropped, with an error. A row without a
/// picture is left out; none without a catch-all that has pictures. Every field out of its range, an unknown field, a
/// row past the most, another mod's row and a picture past k_MostPictures are reported in `errors`, one line each, and
/// left out
[[nodiscard]] std::optional<Rows> RowsOf(std::span<const mod_data::Entry> entries, std::vector<std::string>& errors);

/// The texture cache's name of the grass's pictures' arrays (graphics::plant_layers' layout): the catch-all's class's
/// first; the rows of one class (one picture size) share an array (ArrayNameOf), so a row's pictures never change
/// another class's layers and their mips; at most k_MostArrays (the shader's samplers)
inline constexpr std::string_view k_ArrayName = "mods:grass:pictures";
inline constexpr size_t k_MostArrays = 4;
/// The heights (texels) a row's layers take: its tallest picture's rounded up to the next, so rows of pictures a little
/// unlike in height share one array and adding a row never changes another's layer height; a picture taller than the
/// last is left out (2026-12-27)
inline constexpr std::array<uint16_t, 3> k_ClassHeights = {128, 192, 256};
/// The class height a picture's height takes; none past the last
[[nodiscard]] std::optional<uint16_t> ClassHeightOf(uint32_t height);
/// The array of a row: the catch-all's (0) k_ArrayName, liked row r's k_ArrayName and ":r"
[[nodiscard]] std::string ArrayNameOf(size_t array);

/// The grass mod's draw distance setting (metres from the camera, along the ground) and its range: the tufts fade out
/// over its last fifth and none is drawn past it; a saved value out of it is clamped. Up to 410 m: the field's rows
/// grow with density times its square, and at the most density (twice the row's) and 410 m they took 248 MB with the
/// row of 2026-12-25, the most kept under 256 MB (198 MB with today's) (docs/wiki/sdk/grass.md#settings)
inline constexpr std::string_view k_DrawDistanceSetting = "draw_distance";
inline constexpr int64_t k_LeastDrawMetres = 80;
inline constexpr int64_t k_MostDrawMetres = 410;
inline constexpr int64_t k_DefaultDrawMetres = 250;

/// A grass as the mods' scripts imported it: its row, each picture's place in the one array (k_ArrayName), from the
/// sparsest to the fullest (a picture that did not read is left out), and the player's settings
struct Grass
{
	Row row;
	std::vector<graphics::plant_layers::Placed> pictures;
	/// the rows with likes, each with its pictures in the same array, in their order
	struct Liked
	{
		Row row;
		std::vector<graphics::plant_layers::Placed> pictures;
		/// its array's layer height (texels), and which array it is (ArrayNameOf: the rows of one class share one)
		uint16_t layerHeight {0};
		uint8_t array {0};
	};
	std::vector<Liked> liked;
	/// the over rows, the same way, drawn in their own sparse draw over the others
	std::vector<Liked> over;
	/// how many picture arrays the rows' classes made (the catch-all's first)
	size_t arrays {1};
	/// the texture array's layer height (texels), for the tufts' mip level
	uint16_t layerHeight {0};
	/// the patches (the grass mod's "patches" setting, grass_field::PatchesOf): how much the tufts gather in them, the
	/// tufts' size in their gaps, and the scale holding the mean tuft area (grass_field::PatchSizeScale); 0, 1 and 1 every
	/// patch alike
	float clumping {0.0f};
	float leastPatchSize {1.0f};
	float pull {0.0f};
	float patchSizeScale {1.0f};
	/// the player's draw distance setting (the grass mod's "draw_distance", metres): the tufts end there
	float drawDistance {static_cast<float>(k_DefaultDrawMetres)};
	/// the player's density setting (the grass mod's "density", a share of the row's), what the field draws
	float densityScale {1.0f};
	/// the player's size setting (the grass mod's "size", a share of the row's heights), what the tufts are drawn at
	float sizeScale {1.0f};
	/// the player's slope setting (the grass mod's "slope", 0 to 1): how strongly the slope thins the grass
	/// (mod_habitat::SlopeCoverOf)
	float slopeStrength {mod_habitat::k_DefaultSlopeStrength};
};

/// The grass mod's density setting and its range, 0 to 100: half of it is the row's own density, 100 twice it, 0 no
/// grass; a saved value out of it is clamped. The row states the grass's look; the setting only scales it. High values
/// are for strong machines: the field's GPU time grows with density times the draw distance squared
/// (docs/wiki/sdk/grass.md#settings)
inline constexpr std::string_view k_DensitySetting = "density";
inline constexpr int64_t k_LeastDensityPercent = 0;
inline constexpr int64_t k_MostDensityPercent = 100;
inline constexpr int64_t k_DefaultDensityPercent = 50;
/// The density scale of a setting's value (0 to 100: the row's density times it over 50), clamped to its range
[[nodiscard]] float DensityScaleOf(int64_t percent);
/// The draw distance (metres) of a setting's value, clamped to its range
[[nodiscard]] float DrawDistanceOf(int64_t metres);
/// The grass mod's size setting (percent of the row's heights) and its range; a saved value out of it is clamped. The
/// tufts' cost is their vertices', which their size does not change
inline constexpr std::string_view k_SizeSetting = "size";
inline constexpr int64_t k_LeastSizePercent = 25;
inline constexpr int64_t k_MostSizePercent = 200;
/// The size scale of a setting's value (percent), clamped to its range
[[nodiscard]] float SizeScaleOf(int64_t percent);
/// The grass mod's patches setting: the patches' strength (percent, grass_field::PatchesOf), 0 a uniform prairie, 100 the
/// strongest; a saved value out of 0 to 100 is clamped
inline constexpr std::string_view k_PatchesSetting = "patches";
inline constexpr int64_t k_DefaultPatchesPercent = 70;
/// The grass with the patches of a strength (0 to 1): its clumping, its gaps' size and its size scale (measured over the
/// patches' fixed grid, grass_field::PatchSizeScale)
void SetPatches(Grass& grass, float strength);
/// The strength (0 to 1) of a setting's value (percent), clamped
[[nodiscard]] float PatchesStrengthOf(int64_t percent);
/// The grass mod's slope setting: how strongly the slope thins the grass (percent, mod_habitat::SlopeFalloffOf),
/// 0 not at all (the cliffs from 60 degrees aside), 100 the grass on gentle ground alone; a saved value out of 0 to 100
/// is clamped. Its strength is PatchesStrengthOf's
inline constexpr std::string_view k_SlopeSetting = "slope";
inline constexpr int64_t k_DefaultSlopePercent = 50;

/// The entries of the grass table, which are not the game's tables' (ModScripts keeps them apart)
[[nodiscard]] bool IsGrassEntry(const mod_data::Entry& entry);

} // namespace openblack::mod_grass
