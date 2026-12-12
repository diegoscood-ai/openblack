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

#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// What the mod loader reads of a mods folder, as pure functions of the files' text: each mod's manifest
// (`<mod>/mod.txt`) and the list of the mods switched on (`enabled.txt`). The library reads and writes the files.
namespace mod_loader
{

/// The manifests the loader reads. Format 1, mod.txt, is a flat data mod, whose whole folder stands for the game's
/// folder; format 2, mod.lua, is the SDK's mod folder (an id, data.lua, control.lua, override/...), read by the library's
/// Lua (LuaScripts.h)
inline constexpr int k_FlatFormat = 1;
inline constexpr int k_ManifestFormat = 2;
/// A format 2 mod's manifest, in its own folder
inline constexpr std::string_view k_LuaManifestFile = "mod.lua";
/// The side of a format 2 mod's preview picture, which is square
inline constexpr uint32_t k_PreviewSide = 256;
/// A format 2 mod's folder of replacements of the game's files, at the game's own paths
inline constexpr std::string_view k_OverrideFolder = "override";
/// A mod's manifest, in its own folder of the mods folder
inline constexpr std::string_view k_ManifestFile = "mod.txt";
/// The mods switched on, one folder name a line, in the mods folder
inline constexpr std::string_view k_EnabledFile = "enabled.txt";

/// A mod's role in an online game (D28, docs/wiki/sdk/online-roles.md): needed by every player, this machine's look
/// only, or a game of one player only
enum class OnlineRole : uint8_t
{
	Required,
	Client,
	Offline,
};

/// A role by its manifest's name (`required`, `client`, `offline`); nothing for any other text
[[nodiscard]] std::optional<OnlineRole> OnlineRoleNamed(std::string_view name);
/// A role's manifest name
[[nodiscard]] std::string_view NameOf(OnlineRole role);

/// Whether a file a data mod overrides cannot touch play, by its extension: a picture or a sound (case ignored)
[[nodiscard]] bool CannotTouchPlay(std::string_view file);

/// Why a mod's role is refused, when it is: a `client` code mod that changes play, or a `client` mod overriding a file
/// that can touch play (`overridden`: its override files, the first such named). Nothing when it is accepted
[[nodiscard]] std::optional<std::string> RoleRefusal(bool client, bool hasScripts, bool changesPlay,
                                                     std::span<const std::string> overridden);

/// A mod as its manifest names it
struct Manifest
{
	int format {k_ManifestFormat};
	/// format 2's mod id, which is also its folder's name; empty for format 1, whose id is its folder's name
	std::string id;
	std::string name;
	std::string version;
	std::string author;
	std::string description;
	/// the SDK's API level its scripts are written for; 0 when it gives none
	int api {0};
	/// the mods it requires, and those it loads after and before, by id (format 2)
	std::vector<std::string> requiredMods;
	std::vector<std::string> loadAfter;
	std::vector<std::string> loadBefore;
	/// whether it changes play; a code mod does unless it says not
	bool changesPlay {true};
	/// its role online (`online` of mod.lua or mod.txt): required unless it says otherwise
	OnlineRole online {OnlineRole::Required};
	/// what its manifest has that the loader does not read, one message each
	std::vector<std::string> warnings;
};

/// A format 1 manifest's text (mod.txt): `key: value` lines, whitespace around both trimmed, blank lines and lines
/// starting with `#` ignored. The first key must be `format`, holding k_FlatFormat; `name` is needed and not empty;
/// `version`, `author` and `description` may be missing (empty); other keys are ignored; a key given twice keeps its
/// first value. Nothing when the text is not such a manifest
[[nodiscard]] std::optional<Manifest> ParseManifest(std::string_view text);

/// The folder names enabled.txt switches on: one a line, trimmed, blank lines and `#` lines ignored
[[nodiscard]] std::set<std::string> ParseEnabled(std::string_view text);
/// enabled.txt's text for the folder names switched on, one a line in their order, each ended by a new line
[[nodiscard]] std::string WriteEnabled(const std::set<std::string>& enabled);

/// Whether a folder name can be a mod's: not empty, not `.` or `..`, and no path separator
[[nodiscard]] bool IsModFolderName(std::string_view name);

/// Whether a text is a mod id: lower case letters, digits and `_`, at least one
[[nodiscard]] bool IsModId(std::string_view id);

/// Whether a manifest read in a folder of that name is that folder's mod: a format 2 manifest's id must be the folder's
/// name; a format 1 manifest names no id
[[nodiscard]] bool BelongsToFolder(const Manifest& manifest, std::string_view folder);

/// The folder, below the mods folder, whose files replace the game's files of the same path: the mod's whole folder for
/// format 1, its override/ folder for format 2
[[nodiscard]] std::string OverrideRoot(const Manifest& manifest, std::string_view folder);

/// A PNG file's width and height, from its first bytes; nothing when they are not a PNG's
[[nodiscard]] std::optional<std::pair<uint32_t, uint32_t>> PngSize(std::span<const uint8_t> bytes);

/// What is wrong with a format 2 mod's folder, one message each: the names in it (files and folders) that the mod
/// folder has no place for, and a preview picture that is not a square of k_PreviewSide (its size given, or nothing
/// when there is no preview); none for format 1, whose folder is the game's
[[nodiscard]] std::vector<std::string> LayoutProblems(const Manifest& manifest, std::span<const std::string> entries,
                                                      std::optional<std::pair<uint32_t, uint32_t>> previewSize);

} // namespace mod_loader
