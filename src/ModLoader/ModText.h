/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

// A mod's translations (docs/wiki/sdk/mods.md#translations-text): one plain text file a language in its text/
// folder, as pure functions of the files' text. The library reads the files.
namespace mod_loader
{

/// The language every mod's texts fall back to, and its file
inline constexpr std::string_view k_FallbackLanguage = "en";
/// A mod's folder of translations
inline constexpr std::string_view k_TextFolder = "text";
/// A translation file's extension, after the language's code (text/es.txt)
inline constexpr std::string_view k_TextExtension = ".txt";

/// Whether a text is a language's code as the text files are named: lower case letters, then optionally `_` and more
/// (`en`, `es`, `zh_cn`)
[[nodiscard]] bool IsLanguageCode(std::string_view code);

/// A translation file's texts by key. Its lines are `key = value` (keys of lower case letters, digits, `_` and `.`),
/// spaces around both dropped; a value goes on over the indented lines after it, joined with one space; `\n` in a value
/// is a new line; blank lines and lines starting with `#` are left out. A line of another form, an indented line with
/// no key before it, or a key given twice (its first value kept) is a warning, named by its line; so is the first line that is
/// not UTF-8 (a file saved in another encoding), whose lines are still read as they are
[[nodiscard]] std::map<std::string, std::string, std::less<>> ParseModText(std::string_view text,
                                                                           std::vector<std::string>& warnings);

/// The texts of a language: its own, and for a key it has not, the fallback language's
[[nodiscard]] std::map<std::string, std::string, std::less<>>
MergeTexts(const std::map<std::string, std::string, std::less<>>& language,
           const std::map<std::string, std::string, std::less<>>& fallback);

} // namespace mod_loader
