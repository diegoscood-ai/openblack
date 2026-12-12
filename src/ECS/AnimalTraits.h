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

#include <optional>
#include <span>

#include <glm/vec2.hpp>

#include "ModData.h"

/// The built-in behaviours behind a mod's animal variants' traits (docs/wiki/sdk/game-data.md#traits-behaviour-without-code),
/// on the original's own states; only things of a mod's variant take them, so the game is the same without mods
namespace openblack::ecs::animal_traits
{

/// Of the places given, the index of the nearest to `at` within `distance` (metres, on the ground: x and z), the
/// first of equals; nothing when none is that near. Pure
[[nodiscard]] std::optional<size_t> NearestWithin(glm::vec2 at, std::span<const glm::vec2> places, float distance);

/// The variants' traits at the mods' step of the turn: each thing of a variant that fears people, free to react and
/// with a villager within its flee distance, takes up the original's flight from a frightening thing, the nearest
/// villager as the thing (animal_ai::FleeFromThing). The things in the registry's order, the villagers too
void ProcessTraits(std::span<const mod_data::Variant> variants);

} // namespace openblack::ecs::animal_traits
