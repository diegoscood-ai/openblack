/*******************************************************************************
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

#include "ModSdkScripts.h"

struct lua_State;

namespace mod_loader
{

/// The first key of the table at `table` that is not among `known`; none when every one is
[[nodiscard]] std::optional<std::string> UnknownIn(lua_State* state, int table, std::span<const std::string_view> known);
/// The list of words at the table's `field` as bits of the words' indices (left out: none); why not, for one that is not
/// a word or a field that is no list
[[nodiscard]] std::optional<std::string> WordBits(lua_State* state, int table, const char* field,
                                                  std::span<const ModSdkWord> words, uint32_t& bits);
/// The number at the table's `field`, from `least` to `most`, in thousandths (left out: `into` as it is); why not
[[nodiscard]] std::optional<std::string> Thousandths(lua_State* state, int table, const char* field, double least, double most,
                                                     int64_t& into);

/// A plant definition's words, patch and slope (sdk.define.plant's `words = { biomes = {...}, grounds = {...} }`,
/// `patch = { metres = m, mean = share }` and `slope = { full = degrees, none = degrees }`), read from the table at
/// `table` into `into`. The words are the SDK's own (k_ModSdkBiomeWords, k_ModSdkGroundWords). Nothing when they read,
/// else why not (an unknown word or key, a number out of its range)
[[nodiscard]] std::optional<std::string> ReadPlantWords(lua_State* state, int table, ModSdkPlantWords& into);

} // namespace mod_loader
