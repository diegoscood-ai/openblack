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

#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../ModSdk/ModRefusal.h"

// What the mod loader reads of a mods folder, as pure functions of the files' text: each mod's manifest
// (`<mod>/mod.txt`) and the list of the mods switched on (`enabled.txt`). The library reads and writes the files.
namespace mod_loader
{

/// The side of a mod's preview picture, which is square
inline constexpr uint32_t k_PreviewSide = 256;
/// A mod's folder of replacements of the game's files, at the game's own paths
inline constexpr std::string_view k_ReplaceFolder = "replace";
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

/// Whether a file a mod replaces cannot touch play, by its extension: a picture or a sound (case ignored)
[[nodiscard]] bool CannotTouchPlay(std::string_view file);

/// Why a mod's role is refused, when it is: a `client` code mod that changes play, or a `client` mod overriding a file
/// that can touch play (`replaced`: its replace/ files, the first such named). Nothing when it is accepted
[[nodiscard]] std::optional<ModRefusal> RoleRefusal(bool client, bool hasScripts, bool affectsPlay,
                                                    std::span<const std::string> replaced);

/// A mod as its manifest names it
struct Manifest
{
	/// its id, which is also its folder's name
	std::string id;
	std::string name;
	std::string version;
	std::string author;
	std::string description;
	/// its web page and licence, shown on the Mods page; empty when it gives none
	std::string website;
	std::string license;
	/// the SDK's API level its scripts are written for; 0 when it gives none
	int api {0};
	/// the mods it requires, and those it loads after and before, by id
	std::vector<std::string> requiredMods;
	std::vector<std::string> loadAfter;
	std::vector<std::string> loadBefore;
	/// whether it is a library (`library: yes`): other mods build on it, and it is switched on with them
	bool library {false};
	/// whether it changes play (`affects: play`, or no affects line); `affects: look` for this machine's look only
	bool affectsPlay {true};
	/// its role online (`online`): required unless it says otherwise
	OnlineRole online {OnlineRole::Required};
	/// whether mod.txt gives it (an `online` line): the Mods tab says it only then
	bool onlineGiven {false};
	/// why its folder's manifest does not read (a line of mod.txt, or its id not the folder's name): such a mod is listed,
	/// refused with why, and never loads; empty for a manifest that reads
	std::string unreadable;
	/// what its manifest has that the loader does not read, one message each
	std::vector<std::string> warnings;
};

/// A mod.txt's text. Its lines are `key: value` (keys of lower case letters and `_`), a value going on over the
/// indented lines after it, joined with one space; blank lines and lines starting with `#` are left out. `id` and `name`
/// are needed; `version`, `author`, `description`, `website` and `license` are texts; `api` a whole number from 1;
/// `requires`, `load_after` and `load_before` lists of entries separated by commas (`serapeum_library >= 1.0, render_plus`);
/// `library` `yes` or `no`; `affects` `look` or `play`; `online` `required`, `client` or `offline`. A key given twice or a
/// value of the wrong form refuses it; a key it does not know is a warning.
/// Nothing, with the reason in `error`, when it is refused
[[nodiscard]] std::optional<Manifest> ReadModTxt(std::string_view text, std::string& error);

/// The folder names enabled.txt switches on: one a line, trimmed, blank lines and `#` lines ignored
[[nodiscard]] std::set<std::string> ParseEnabled(std::string_view text);
/// enabled.txt's text for the folder names switched on, one a line in their order, each ended by a new line
[[nodiscard]] std::string WriteEnabled(const std::set<std::string>& enabled);
/// enabled.txt's new text with one folder switched on or off, from its text now (empty for no file; none for a file
/// that is there but could not be read, which is never written over: none back, so no switch empties the list); none
/// too when nothing changes
[[nodiscard]] std::optional<std::string> SwitchedEnabled(const std::optional<std::string>& text, std::string_view folder,
                                                         bool on);

/// Whether a folder name can be a mod's: not empty, not `.` or `..`, and no path separator
[[nodiscard]] bool IsModFolderName(std::string_view name);

/// Whether a text is a mod id: lower case letters, digits and `_`, at least one
[[nodiscard]] bool IsModId(std::string_view id);

/// Whether a manifest read in a folder of that name is that folder's mod: its id is the folder's name
[[nodiscard]] bool BelongsToFolder(const Manifest& manifest, std::string_view folder);

/// The folder, below the mods folder, whose files replace the game's files of the same path: the mod's replace/
[[nodiscard]] std::string ReplaceRoot(std::string_view folder);

/// A PNG file's width and height, from its first bytes; nothing when they are not a PNG's
[[nodiscard]] std::optional<std::pair<uint32_t, uint32_t>> PngSize(std::span<const uint8_t> bytes);

/// What is wrong with a mod's folder, one message each: the names at its top (files and folders) that a mod's folder
/// has no place for (mod.txt, settings.lua, data.lua, control.lua, scripts/, assets/, replace/, text/, tests/,
/// preview.png, README.md, and the game's cache/ and shaders/), and a preview picture that is not a square of
/// k_PreviewSide (its size given, or nothing when there is no preview)
[[nodiscard]] std::vector<std::string> LayoutProblems(std::span<const std::string> entries,
                                                      std::optional<std::pair<uint32_t, uint32_t>> previewSize);

/// What is wrong with the files of a mod's own folders, one message each: a file of scripts/ or tests/ that is not a
/// .lua, of assets/ not a .png, .gif, .glb, .json, .mp3 or .tsv (case ignored), each given by its path below the mod's
/// folder with `/` (`scripts/names.lua`), in their paths' order
[[nodiscard]] std::vector<std::string> FolderFileProblems(std::span<const std::string> files);

} // namespace mod_loader
