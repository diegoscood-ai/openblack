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

/// The mods' grass (docs/wiki/sdk/grass.md): a grass mod declares its tufts as a row of the data stage's `grass`
/// table, one field at a time (`data.grass.meadow.pictures = "a.png,b.png"`), and the grass pass draws them over all
/// the land round the camera. Rendering only: nothing of the game reads it, and it is not a placement (no habitat,
/// no edges, no ground types yet). Pure: the row read from the data entries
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

	bool operator==(const Row&) const = default;
};

/// The grass rows read from the data stage's entries: the first row of the grass table (by the order its first field
/// was set), its fields `pictures` (a text of file names, comma separated), `height_min`, `height_max` (centimetres)
/// and `density` (tufts per 100 m²); none without a row or without a picture. Every field out of its range, an
/// unknown field, a row after the first and a picture past k_MostPictures are reported in `errors`, one line each,
/// and left out
[[nodiscard]] std::optional<Row> RowOf(std::span<const mod_data::Entry> entries, std::vector<std::string>& errors);

/// The texture cache's name of the grass's pictures' array (graphics::plant_layers' layout, one array)
inline constexpr std::string_view k_ArrayName = "mods:grass:pictures";

/// The grass mod's draw distance setting (metres from the camera, along the ground) and its range: the tufts fade out
/// over its last fifth and none is drawn past it; a saved value out of it is clamped. Up to 410 m: the field's rows
/// grow with density times its square, and at the most density (twice the row's) and 410 m they take 248 MB, the most
/// kept under 256 MB (docs/wiki/sdk/grass.md#settings)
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
inline constexpr int64_t k_DefaultPatchesPercent = 30;
/// The grass with the patches of a strength (0 to 1): its clumping, its gaps' size and its size scale (measured over the
/// patches' fixed grid, grass_field::PatchSizeScale)
void SetPatches(Grass& grass, float strength);
/// The strength (0 to 1) of a setting's value (percent), clamped
[[nodiscard]] float PatchesStrengthOf(int64_t percent);

/// The entries of the grass table, which are not the game's tables' (ModScripts keeps them apart)
[[nodiscard]] bool IsGrassEntry(const mod_data::Entry& entry);

} // namespace openblack::mod_grass
