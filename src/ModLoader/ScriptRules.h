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
#include <string>
#include <string_view>

// The rules the mod loader applies to the mods' scripts and the names they use, as pure functions of their text, so
// that they are tested without Lua
namespace mod_loader
{

/// The line, from 1, of the first `^` operator in a Lua script's text, its strings and comments skipped; nothing when it
/// has none. Lua works `^` out with the C runtime's pow, which may round differently on another machine, so a script
/// using it is refused
[[nodiscard]] std::optional<int> FirstPowerOperator(std::string_view source);

/// Whether a string.format format asks for a `%p`, which would show an address
[[nodiscard]] bool FormatHasPointer(std::string_view format);

/// Whether a name can be a module's a mod requires: parts of lower case letters, digits and `_`, joined by dots
[[nodiscard]] bool IsModuleName(std::string_view name);

/// A module's file below its mod's folder: `scripts/`, its parts joined by `/`, then `.lua`
[[nodiscard]] std::string ModuleFile(std::string_view name);
/// A module that is a folder: `scripts/`, its parts joined by `/`, then `/init.lua`, which require takes when there is
/// no ModuleFile of that name
[[nodiscard]] std::string ModuleFolderFile(std::string_view name);
/// The folder of a mod's own files (pictures, models, sounds, animations), any sub-folders in it
inline constexpr std::string_view k_AssetsFolder = "assets";

/// Whether a path a mod names is one of its own files: assets/, then parts of letters, digits, `_` and `-` joined by
/// `/`, with no extension
[[nodiscard]] bool IsAssetFile(std::string_view path);

/// Whether a key of a mod's record can be saved: letters, digits and `_`, at least one
[[nodiscard]] bool IsRecordKey(std::string_view key);

/// Whether a name can be a mod component's or a field's: lower case letters, digits and `_`, at least one
[[nodiscard]] bool IsFieldName(std::string_view name);

/// A base id without its `base:` namespace, when it has it
[[nodiscard]] std::string_view WithoutBaseNamespace(std::string_view id);

} // namespace mod_loader
