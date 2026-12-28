/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "NetworkMap.h"

#include <cstddef>
#include <cstdint>

#include <span>
#include <vector>

#include <OnlineMapFile.h>

#include "FileSystem/FileSystemInterface.h"

namespace openblack::online::network_map
{
namespace
{
constexpr std::string_view k_LoadLandscape = "LOAD_LANDSCAPE(\"";
} // namespace

std::optional<std::string> ScriptNamingLandscape(std::string_view script, std::string_view landscapePath)
{
	const auto start = script.find(k_LoadLandscape);
	if (start == std::string_view::npos)
	{
		return std::nullopt;
	}
	const auto pathStart = start + k_LoadLandscape.size();
	const auto closingQuote = script.find('"', pathStart);
	if (closingQuote == std::string_view::npos)
	{
		return std::nullopt;
	}
	std::string text(script.substr(0, pathStart));
	text += landscapePath;
	text += '"';
	text += script.substr(closingQuote);
	return text;
}

std::optional<Unpacked> Unpack(filesystem::FileSystemInterface& fileSystem, const std::filesystem::path& mapFile)
{
	const auto gamePath = fileSystem.GetGamePath();
	const auto mapPath = gamePath / mapFile;
	if (!fileSystem.Exists(mapPath))
	{
		return std::nullopt;
	}
	const auto bytes = fileSystem.ReadAll(mapPath);
	const auto map = onlinemap::Parse(std::as_bytes(std::span(bytes)));
	if (!map.has_value())
	{
		return std::nullopt;
	}
	// Both files take the map's name, in the game's folder, which the script names as the current folder
	const auto name = mapFile.stem().string();
	const auto landscapeText = ".\\" + name + ".lnd";
	const auto script = ScriptNamingLandscape(map->script, landscapeText);
	if (!script.has_value())
	{
		return std::nullopt;
	}
	const Unpacked unpacked {.script = gamePath / (name + ".txt"), .landscape = gamePath / (name + ".lnd")};
	const auto landscape = std::span(reinterpret_cast<const uint8_t*>(map->landscape.data()), map->landscape.size());
	const auto scriptBytes = std::span(reinterpret_cast<const uint8_t*>(script->data()), script->size());
	if (fileSystem.WriteFile(unpacked.landscape, landscape) != filesystem::FileSystemInterface::WriteResult::Written ||
	    fileSystem.WriteFile(unpacked.script, scriptBytes) != filesystem::FileSystemInterface::WriteResult::Written)
	{
		Remove(fileSystem, unpacked);
		return std::nullopt;
	}
	return unpacked;
}

void Remove(filesystem::FileSystemInterface& fileSystem, const Unpacked& unpacked)
{
	static_cast<void>(fileSystem.Remove(unpacked.script));
	static_cast<void>(fileSystem.Remove(unpacked.landscape));
}

} // namespace openblack::online::network_map
