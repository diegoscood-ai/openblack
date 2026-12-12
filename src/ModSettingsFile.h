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
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// A mod's settings as the player keeps them: `<profile>/mods_config/<modid>.txt`, one `name = value` a line (Lua
/// table syntax: `true` or `false`, a whole number, a quoted text), read without running any code, so the player may
/// edit it by hand (docs/wiki/sdk/mods.md#settings-d22). Pure rules, tested without the game
namespace openblack::mod_settings
{

/// The folder of the files, in the player's profile folder
inline constexpr std::string_view k_Folder = "mods_config";

/// A value the file gives, with its line
struct Entry
{
	std::string name;
	std::string value;
	int line {0};

	bool operator==(const Entry&) const = default;
};

struct Read
{
	std::vector<Entry> entries;
	/// The lines that are no `name = value`, one message each with its line
	std::vector<std::string> errors;
};

/// The file's entries; blank lines and lines starting with `--` or `#` are left out
[[nodiscard]] Read Parse(std::string_view text);

/// The file's text for its values, in the order given, one `name = value` a line
[[nodiscard]] std::string Write(std::span<const std::pair<std::string, std::string>> values);

/// A setting's value from its text: a toggle's `true` or `false`, a slider's whole number of its range and step, a
/// choice's name (quoted or not) as its index; nothing when the text is none of the setting's values
[[nodiscard]] std::optional<int64_t> ValueOf(std::string_view text, int kind, int64_t least, int64_t most, int64_t step,
                                             std::span<const std::string> choices);

/// A setting's value as the file writes it
[[nodiscard]] std::string TextOf(int64_t value, int kind, std::span<const std::string> choices);

} // namespace openblack::mod_settings
