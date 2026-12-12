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

#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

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
	/// its mod id: a format 2 mod's own, which is its folder's name too; a format 1 mod's folder name
	std::string id;
	/// its manifest's format: 1 for a flat data mod, 2 for the SDK's mod folder
	int format {2};
	/// what is wrong with its folder, one message a line; empty when nothing is
	std::string problems;
	/// why the load order refuses it, switched on (docs/wiki/sdk/mods.md#load-order); empty when it loads or is off
	std::string refused;
	/// its role in an online game (D28): 0 required, 1 client, 2 offline
	int online {0};
	/// whether it runs in this game: switched on and not refused at start-up (a switch counts from the next start)
	bool active {false};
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
	/// Keeps a mod's switch through the library, true when it did; it holds the library loaded while the service lives
	std::function<bool(const std::string& folder, bool on)> setEnabled;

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
