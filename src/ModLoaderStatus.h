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

#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ModConflicts.h"
#include "ModLog.h"
#include "ModMemory.h"
#include "ModSdk/ModRefusal.h"

namespace openblack
{

/// A mod of the mods folder, as the mod loader lists it
struct ModLoaderMod
{
	std::string folder; ///< its folder's name, which names it to the library
	std::string name;
	std::string version;
	std::string author;
	bool enabled {false};
	/// its mod id, which is its folder's name too
	std::string id;
	/// what is wrong with its folder, one message a line; empty when nothing is
	std::string problems;
	/// why the load order refuses it, switched on (docs/wiki/sdk/mods.md#load-order); empty when it loads or is off
	std::string refused;
	/// the same as one value, which the Mods tab says in the game's language (none when it loads or is off)
	ModRefusal refusal;
	/// its role in an online game (D28): 0 required, 1 client, 2 offline
	int online {0};
	std::string description;
	/// its manifest's `requires` entries as written (`grass >= 1.0`), in their order
	std::vector<std::string> required;
	/// it is a library, switched on with the mods that require it
	bool library {false};
	/// whether it runs in this game: switched on and not refused at start-up (a switch counts from the next start)
	bool active {false};
	/// whether its manifest gives its online role (an `online` line): the Mods tab says it only then
	bool onlineGiven {false};
	/// its preview picture, 8-bit red, green, blue and alpha; none (0 by 0) when it has none that decodes
	uint32_t previewWidth {0};
	uint32_t previewHeight {0};
	std::vector<uint8_t> preview;
};

/// What the mod loader library (src/ModLoader) reported at start-up. The service (Locator::modLoader) exists only when
/// the library was found and loaded; the debug menu shows it then, and the game's menu a Mods page when the mods
/// folder is read
struct ModLoaderStatus
{
	int version {0};    ///< the library's version
	std::string result; ///< its one line about the mods folder
	/// Whether the mods folder is read (its version.txt matches); the Mods page shows only then
	bool folderRead {false};
	/// The mods the library lists, by their folder names; none when the folder is not read
	std::vector<ModLoaderMod> mods;
	/// The switched-on mods' folders that the file system looks in first (a mod's file replaces the game's of the same
	/// path), the last in the load order first, so that it wins; taken at start-up, so a switch counts from the next
	/// start
	std::vector<std::filesystem::path> modRoots;
	/// What the loader and the mods' scripts said, mod by mod (the debug Mods window, mods_report.txt)
	mod_log::Buffer log;
	/// The files of the game's each switched-on mod replaces, in the load order (the Mods tab's conflict marks)
	std::vector<mod_conflicts::Claim> fileClaims;
	/// The switched-on mods' set as one number (mod_set::Hash over the running mods' ids, versions, roles and files),
	/// taken at start-up: what an online game's players must share (the online check to come compares it)
	uint64_t setHash {0};
	/// The run's mods_report.txt, beside its log file
	std::filesystem::path reportPath;
	/// The memory the game and the mods use, sampled once a second in debug mode (mod_memory::Tracker)
	mod_memory::Tracker memory;
	/// Keeps a mod's switch through the library, true when it did; it holds the library loaded while the service lives
	std::function<bool(const std::string& folder, bool on)> setEnabled;
	/// A mod's texts in a language (its code, `en`, `es`...), falling back to its English ones, by key; none without
	/// them (docs/wiki/sdk/mods.md#translations-text)
	std::function<std::map<std::string, std::string>(const std::string& folder, std::string_view language)> textsOf;
	/// The mods folder, and a PNG file's bytes decoded through the library (8-bit RGBA, row by row); none when they do
	/// not decode
	std::filesystem::path modsFolder;
	struct Picture
	{
		uint32_t width {0};
		uint32_t height {0};
		std::vector<uint8_t> rgba;
	};
	std::function<std::optional<Picture>(std::span<const uint8_t> bytes)> decodePng;
	/// An 8-bit RGBA picture compressed by the library (BC1, or BC3 with `alpha`); none without the
	/// library's encoder or when it cannot be made
	std::function<std::optional<std::vector<uint8_t>>(std::span<const uint8_t> rgba, uint32_t width, uint32_t height,
	                                                  bool alpha)>
	    encodeBc;

	/// The mods running in this game, their ids and versions, as a save records them
	[[nodiscard]] std::vector<std::pair<std::string, std::string>> ActiveMods() const
	{
		std::vector<std::pair<std::string, std::string>> active;
		for (const auto& mod : mods)
		{
			if (mod.active)
			{
				active.emplace_back(mod.id, mod.version);
			}
		}
		return active;
	}

	/// Switches the mod at `index` on or off; the list follows only when the library kept it
	bool SetEnabled(size_t index, bool on)
	{
		if (index >= mods.size() || !setEnabled || !setEnabled(mods[index].folder, on))
		{
			return false;
		}
		mods[index].enabled = on;
		return true;
	}
};

} // namespace openblack
