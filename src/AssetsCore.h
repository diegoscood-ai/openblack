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
#include <string>
#include <string_view>
#include <vector>

// The retexture rules (docs/wiki/sdk/land-textures.md): a retexture mod's folders hold the game's own textures,
// exported once and never overwritten, and a file is used only once the user has changed it. Pure, over a fake file
// system in the tests: the catalog, the export plan, the changed check and the load plan (size cap, format, VRAM
// budget)
namespace openblack::assets_core
{

/// The catalog's version: a folder whose catalog is older is exported again (its files kept)
inline constexpr int k_CatalogVersion = 2;

/// A texture of a folder: its file's name, the original's key (sha1), its place in its source (a material's index),
/// its kind, and the exported file's size and modification time as the export left them
struct CatalogEntry
{
	std::string name;
	std::string key;
	size_t index {0};
	std::string kind;
	uint64_t size {0};
	int64_t mtime {0};

	bool operator==(const CatalogEntry&) const = default;
};
/// A folder's catalog.tsv: its version line, a header and a line an entry
[[nodiscard]] std::string CatalogText(std::span<const CatalogEntry> entries);
struct Catalog
{
	int version {0};
	std::vector<CatalogEntry> entries;

	bool operator==(const Catalog&) const = default;
};
/// A catalog's text read back; version 0 for a text without the version line (an older tool's)
[[nodiscard]] Catalog ParseCatalog(std::string_view text);

/// A file as the file system tells it
struct FileStat
{
	uint64_t size {0};
	int64_t mtime {0};

	bool operator==(const FileStat&) const = default;
};

/// What a folder's export writes: the source's textures whose files are not there (never one that is), and the
/// catalog, when the folder has none or an older one; nothing for a folder whose catalog is current
struct ExportPlan
{
	std::vector<std::string> files;
	bool catalog {false};

	bool operator==(const ExportPlan&) const = default;
};
[[nodiscard]] ExportPlan PlanExport(std::span<const std::string> names, const std::optional<Catalog>& catalog,
                                    std::span<const std::string> present);

/// Whether two file names name the same file on a disk that ignores case, as Windows' does (`texture_14.png` is
/// `Texture_14.png`): equal but for the case of A to Z. The export never writes over a file there in any case
[[nodiscard]] bool SameFileName(std::string_view a, std::string_view b) noexcept;

/// Whether a folder's file is used: its size and time as the catalog has them, the untouched export (the original, no
/// decode, no upload); else its hash, when it is the original's again (saved unchanged: the original, and the catalog
/// takes its new size and time), or another (the file replaces the original)
enum class Use : uint8_t
{
	Original,
	OriginalNewStat,
	Replacement,
};
[[nodiscard]] Use CheckFile(const CatalogEntry& entry, const FileStat& stat, const std::function<std::string()>& hashOf);

/// The size and time a catalog entry is written with: the catalog's own, kept for the same picture (`kept`); the
/// file's when this start's export has just written it (`exportedNow`); else none, so that CheckFile hashes the file:
/// a file that was there before the catalog knew it (no catalog, an older one, a lost row) may be the player's own, and
/// only its hash tells
[[nodiscard]] std::optional<FileStat> StatToKeep(const CatalogEntry* kept, bool exportedNow,
                                                 const std::optional<FileStat>& stat);

/// The max texture size setting's default (512, 1024, 2048 or 4096)
inline constexpr uint32_t k_DefaultCap = 2048;
/// A picture's size halved, both sides at once and each at least 1, until neither is past the cap (none for 0)
struct Size
{
	uint32_t width {0};
	uint32_t height {0};

	bool operator==(const Size&) const = default;
};
[[nodiscard]] Size ScaledToCap(uint32_t width, uint32_t height, uint32_t cap);

} // namespace openblack::assets_core
