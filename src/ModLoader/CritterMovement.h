/*******************************************************************************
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

#include "ModSdkScripts.h"

struct lua_State;

namespace mod_loader
{

/// A critter definition's words and movement (sdk.define.critter's `words = { biomes = {...}, grounds = {...} }` and
/// `movement = { routine = "own" | "swim" | "hover" | "walk", speed = { least, most }, loop, rest = { least, most },
/// reach, flee, sideways }`), read from the table at `table` into `into`; nothing when they read, else why not
[[nodiscard]] std::optional<std::string> ReadCritterMovement(lua_State* state, int table, ModSdkCritterMovement& into);

} // namespace mod_loader
