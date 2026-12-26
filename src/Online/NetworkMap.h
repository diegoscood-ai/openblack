/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace openblack::filesystem
{
class FileSystemInterface;
}

// A network game's land comes from a ".map" file of the Online Maps folder, which holds the land's script and its
// landscape. The game unpacks the two into the game's folder, a landscape file and a script whose LOAD_LANDSCAPE names
// it, loads the script as a land, and removes both afterwards. Wiki: docs/wiki/online/README.md#the-start-game-data.
namespace openblack::online::network_map
{

/// The files a map unpacks into, in the game's folder
struct Unpacked
{
	std::filesystem::path script;
	std::filesystem::path landscape;
};

/// The map's script as it is written out: the text up to the first LOAD_LANDSCAPE(" kept, then the unpacked
/// landscape's path and a quote, then the rest from the script's own closing quote on, so that quote follows the new
/// one. None when the script has no LOAD_LANDSCAPE(" with a closing quote after it
[[nodiscard]] std::optional<std::string> ScriptNamingLandscape(std::string_view script, std::string_view landscapePath);

/// Unpacks the map's file (a path in the game's folder) into the game's folder, both files named after the map: none
/// when the file is missing, cannot be read as a map, or a part cannot be written
[[nodiscard]] std::optional<Unpacked> Unpack(filesystem::FileSystemInterface& fileSystem, const std::filesystem::path& mapFile);

/// Removes the two unpacked files once the land is loaded
void Remove(filesystem::FileSystemInterface& fileSystem, const Unpacked& unpacked);

} // namespace openblack::online::network_map
