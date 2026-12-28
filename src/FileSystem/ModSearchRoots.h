/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <algorithm>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

/// Where a data mod's files replace the game's: each switched-on mod's folder is a search root, looked in before the
/// game's own folder, for the same path below it. Pure rules, so that they are tested without folders
namespace openblack::filesystem::mod_roots
{

/// The path below the game's folder that a game data path names: itself when it is relative, its part below the game
/// folder when it is inside it; none for a path elsewhere, which no mod replaces
[[nodiscard]] inline std::optional<std::filesystem::path> GameRelative(const std::filesystem::path& path,
                                                                       const std::filesystem::path& gamePath)
{
	if (path.empty())
	{
		return std::nullopt;
	}
	if (path.is_relative())
	{
		return path;
	}
	if (gamePath.empty())
	{
		return std::nullopt;
	}
	const auto relative = path.lexically_normal().lexically_relative(gamePath.lexically_normal());
	if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
	{
		return std::nullopt;
	}
	return relative;
}

/// The order the roots are looked in, from the switched-on mods' folders in their load order: the last mod first, so
/// that of two mods replacing the same file the later one wins
[[nodiscard]] inline std::vector<std::filesystem::path> LookupOrder(std::vector<std::filesystem::path> loadOrder)
{
	std::ranges::reverse(loadOrder);
	return loadOrder;
}

/// The first root, in the roots' order, that holds `relative`, as the full path; none when no root holds it
template <typename Exists>
[[nodiscard]] std::optional<std::filesystem::path> FirstInRoots(std::span<const std::filesystem::path> roots,
                                                                const std::filesystem::path& relative, Exists exists)
{
	for (const auto& root : roots)
	{
		auto candidate = root / relative;
		if (exists(candidate))
		{
			return candidate;
		}
	}
	return std::nullopt;
}

/// A folder's files as the game lists them with data mods on: each file name once, the first root's (in the roots'
/// order) that holds one of that name in place of the game's own, the game's files first in their order, then the
/// mods' new ones in the roots' order. `game` the game folder's files, `inRoots` each root's files of the same folder
[[nodiscard]] inline std::vector<std::filesystem::path>
ListedWithRoots(std::span<const std::filesystem::path> game, std::span<const std::vector<std::filesystem::path>> inRoots)
{
	std::vector<std::filesystem::path> listed;
	const auto inAnyRoot = [&inRoots](const std::filesystem::path& name) -> std::optional<std::filesystem::path> {
		for (const auto& files : inRoots)
		{
			const auto found = std::ranges::find(files, name, &std::filesystem::path::filename);
			if (found != files.end())
			{
				return *found;
			}
		}
		return std::nullopt;
	};
	const auto listedAlready = [&listed](const std::filesystem::path& name) {
		return std::ranges::any_of(listed, [&name](const std::filesystem::path& one) { return one.filename() == name; });
	};
	for (const auto& file : game)
	{
		listed.push_back(inAnyRoot(file.filename()).value_or(file));
	}
	for (const auto& files : inRoots)
	{
		for (const auto& file : files)
		{
			if (!listedAlready(file.filename()))
			{
				listed.push_back(file);
			}
		}
	}
	return listed;
}

} // namespace openblack::filesystem::mod_roots
