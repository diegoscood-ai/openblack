/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// (openblack engine) The Black & White folder the game reads its data from. The command line's (-g) wins; else the
/// folder kept from an earlier start, in openblack's own settings file in the profiles' folder; else the player is
/// asked for it with the platform's folder dialog, until a folder holding the game is chosen, which is then kept. The
/// registry is never read (the chosen difference of 2026-12-01)
namespace openblack::game_path
{

/// openblack's own settings file, in the profiles' folder (not the original's: it keeps nothing the original kept)
constexpr std::string_view k_SettingsFile = "openblack.txt";
/// The files every Black & White install holds, whose presence makes a folder the game's
constexpr std::array<std::string_view, 3> k_InstallFiles {"Data/AllMeshes.g3d", "Data/AllAnims.anm", "Scripts/Land1.txt"};

using Exists = std::function<bool(const std::filesystem::path&)>;

/// The install files the folder lacks, in k_InstallFiles' order; none for a Black & White folder
[[nodiscard]] std::vector<std::string_view> MissingFiles(const std::filesystem::path& folder, const Exists& exists);

/// A path as UTF-8 text, and back: the settings file keeps the folder as UTF-8, whatever its characters
[[nodiscard]] std::string ToUtf8(const std::filesystem::path& path);
[[nodiscard]] std::filesystem::path FromUtf8(std::string_view text);

/// The folder kept in the settings file's text, none when it keeps none
[[nodiscard]] std::optional<std::filesystem::path> SavedFolder(std::string_view settings);
/// The settings file's text with the folder kept in it, its other lines as they were
[[nodiscard]] std::string WithSavedFolder(std::string_view settings, const std::filesystem::path& folder);

/// What the player is told when a chosen folder is not the game's: the folder and the files it lacks
[[nodiscard]] std::string NotAnInstall(const std::filesystem::path& folder, const std::vector<std::string_view>& missing);

/// Where the choice reads from and writes to
struct Sources
{
	/// The folder kept from an earlier start, if any
	std::function<std::optional<std::filesystem::path>()> saved;
	Exists exists;
	/// Asks the player for the folder: none when they cancel (or no dialog can be shown). The problem with the last
	/// folder chosen comes with every ask after the first
	std::function<std::optional<std::filesystem::path>(const std::optional<std::string>& problem)> ask;
	/// Keeps the folder chosen for the next start
	std::function<void(const std::filesystem::path&)> save;
};

/// The game's folder: the command line's as it is given, with nothing read, asked or kept; else the kept one when it
/// holds the game; else the one the player chooses, asked again until it holds the game, then kept. None when the
/// player cancels
[[nodiscard]] std::optional<std::filesystem::path> Choose(const std::optional<std::filesystem::path>& commandLine,
                                                          const Sources& sources);

} // namespace openblack::game_path
