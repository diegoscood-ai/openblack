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

#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <LNDFile.h>

// The land's textures by their content (land_textures, docs/wiki/sdk/land-textures.md): a land's material is known by
// the SHA-1 of its texels as the file stores them, so one texture shared by many lands has one key, and a mod's
// replacement in assets/textures/lands/_all/ replaces it everywhere. Pure; the tools' catalog and the loader's
// replacement read it
namespace openblack::land_textures
{

/// A material's key: the SHA-1 of its texels' bytes (B5G5R5A1, 256 by 256, rows along the file's order), in hex
[[nodiscard]] std::string KeyOf(const lnd::LNDMaterial& material);

/// A material's texels as RGBA8, each 5-bit channel widened to round(v x 255 / 31) (the nearest 8-bit value to its
/// 5-bit unorm) and the bit of alpha as 0 or 255
[[nodiscard]] std::vector<uint8_t> RgbaOf(const lnd::LNDMaterial& material);

/// The key a 256 by 256 RGBA8 picture has as a material: its texels narrowed back to the file's 16 bits (each channel's
/// top 5 bits, alpha from 128 up) and hashed as KeyOf hashes a material, so an exported picture saved again unchanged
/// has its material's key; none for another size
[[nodiscard]] std::optional<std::string> KeyOfRgba(std::span<const uint8_t> rgba, uint32_t width, uint32_t height);

/// An RGBA8 picture of 256 by 256 as a material's texels (each channel's top 5 bits, alpha from 128 up), the land's
/// own format; nothing for another size
[[nodiscard]] std::optional<std::vector<uint16_t>> TexelsOfRgba(std::span<const uint8_t> rgba, uint32_t width, uint32_t height);

/// An RGBA8 picture resized to `side` by `side` by the nearest texel (each target texel the source texel under its
/// centre): a material scaled up keeps its look, each texel an even block
[[nodiscard]] std::vector<uint8_t> NearestResize(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, uint32_t side);

/// A land's materials, named as the catalog shows the land
struct LandMaterials
{
	std::string land;
	std::span<const lnd::LNDMaterial> materials;
};

/// Whether a land is one of the game's own (k_ModSdkLands), by its file's stem in any case
[[nodiscard]] bool IsGameLand(std::string_view stem);
/// A land's readable name, its folder's and the start of its textures' names: the game's own lands by their files'
/// stems (Land1, Tutorial, NorseGod, EgyptianGod, TwoPlayers...); any other land (a mod's, a 64 by 64 one) its stem in
/// CamelCase, each run of letters and digits a word with its first letter capital ("big land_2" BigLand2), "Land" for
/// none
[[nodiscard]] std::string ReadableLandName(std::string_view stem);
/// A game land's file under Data/Landscape by its stem (case ignored), in the folder the game's scripts load it from
/// (`Multi_Player/MPM_2P_1.lnd`, `Land1.lnd`); none for a land not of the game's
[[nodiscard]] std::optional<std::filesystem::path> LandFileOf(std::string_view stem);
/// The catalog's name a file of a land's folder stands for: its own name when it is one of `names`, else the rest of a
/// name that starts with words (`<Words>_<name>`, the words a part with no `_`, case ignored); none for another file
[[nodiscard]] std::optional<std::string> CatalogNameOf(std::string_view file, std::span<const std::string> names);
/// The word for a material's type in a texture's name: Water, Earth, Sand, Rock, Grass or Snow, Ground for any other
[[nodiscard]] std::string_view KindOf(uint16_t type);

/// A land's material in its folder's catalog: its texture's readable file name (<Land>_<Kind>_<n>.png, the land's
/// readable name, Figure for a figure,
/// n counting the land's textures of that kind in their materials' order; two materials of one texture share the
/// name), its key, its material index, its kind and type, and whether it is a figure (mod_ground::FigureBoxesOf: a
/// drawing the tiling scale leaves alone)
struct CatalogRow
{
	std::string name;
	std::string key;
	size_t index {0};
	std::string kind;
	bool figure {false};

	bool operator==(const CatalogRow&) const = default;
};
/// A land's folder of textures (assets/textures/lands/<folder>/), its name the land's readable name (a second land of
/// one name "-2"), and its materials' rows in their order
struct LandCatalog
{
	std::string folder;
	std::vector<CatalogRow> rows;

	bool operator==(const LandCatalog&) const = default;
};
/// Each land's catalog, in the lands' order; `figureOf` tells a figure (the engine's own rule in the tools). A texture
/// several lands share is in each of their folders
[[nodiscard]] std::vector<LandCatalog> Catalogs(std::span<const LandMaterials> lands,
                                                bool (*figureOf)(const lnd::LNDMaterial& material));
/// Each material's repeats over a block for a land repeated `repeats` times (1 to 4): every material's but a figure's,
/// which keeps 1; empty (the game's own drawing) for 1 or less. In the rows' material order
[[nodiscard]] std::vector<uint8_t> TilingOf(std::span<const CatalogRow> rows, uint8_t repeats);

/// A land's catalog.tsv: tab separated lines under a header, name, sha1, index, kind
[[nodiscard]] std::string CatalogText(const LandCatalog& catalog);
/// The folder every land looks in after its own
inline constexpr std::string_view k_AllLands = "_all";
/// A catalog's names and their keys, from its text; lines that are not a row are passed over
[[nodiscard]] std::map<std::string, std::string, std::less<>> KeysByName(std::string_view catalog);
/// The key a mod's texture file stands for: its name's in the catalog, else its own name when that is a bare key
/// (<sha1>.png), else none
[[nodiscard]] std::optional<std::string> KeyOfFile(std::string_view fileName,
                                                   const std::map<std::string, std::string, std::less<>>& keysByName);
/// A folder's replacements by key: each file's key (KeyOfFile against the folder's catalog), the first file of a key
/// kept
using Replacements = std::map<std::string, std::string, std::less<>>;
[[nodiscard]] Replacements ReplacementsOf(std::span<const std::string> fileNames,
                                          const std::map<std::string, std::string, std::less<>>& keysByName);

} // namespace openblack::land_textures
