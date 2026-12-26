/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <optional>
#include <span>

#include <glm/vec2.hpp>

/// Which of a mod's looks a building is drawn with (docs/wiki/sdk/game-data.md#a-buildings-looks): pure rules, tested
/// without the game. Drawing only: the game's logic keeps its own mesh
namespace openblack::mod_looks
{

/// A number from 0 to 99 of a building's place, the same for the same place every time (a hash of its x and z in
/// thousandths of the game's unit): the building keeps its look through a save and a load, and no random stream is
/// drawn from
[[nodiscard]] uint32_t RollOf(glm::vec2 position);

/// The look a building at `position` takes among its base mesh's looks, each with its share of the buildings in
/// percent, in the mods' order: the first whose shares so far pass the building's roll; none when the shares, together
/// below 100, leave it the base's own
[[nodiscard]] std::optional<size_t> Chosen(std::span<const uint8_t> shares, glm::vec2 position);

} // namespace openblack::mod_looks
