/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>
#include <string_view>

#include <bgfx/bgfx.h>

/// The mods' shaders, which only the Serapeum Library holds (docs/wiki/sdk/shaders.md): compiled at the game's
/// build into its folder, shaders/<profile>/<name>.sc.bin, one folder a bgfx backend, with the version they were built
/// for in shaders/version.txt (the SDK version and the base shader files they include). The game embeds none of them.
/// Pure rules, tested without a renderer
namespace openblack::graphics::mod_shaders
{

/// The id of the library mod that holds them
inline constexpr std::string_view k_ModId = "serapeum_library";

/// The folder of a backend's builds, as bgfx's shader build names it; none for a backend no build is made for
[[nodiscard]] std::optional<std::string_view> ProfileOf(bgfx::RendererType::Enum type) noexcept;

/// Whether a version.txt's text names the mods' shaders' version the game was built with (its first line, spaces and
/// line ends taken off)
[[nodiscard]] bool VersionMatches(std::string_view versionText, std::string_view sdkVersion) noexcept;

} // namespace openblack::graphics::mod_shaders
