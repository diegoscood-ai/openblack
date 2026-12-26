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

#include <string>
#include <utility>

#include <entt/entity/fwd.hpp>

namespace openblack::ecs
{
namespace components
{
/// The value of the creation counter when the object was made
struct ObjectCreationIndex
{
	uint32_t value;
};
} // namespace components

/// The original's object creation counter:
/// every Object-derived thing takes the next number when it is made (abodes, trees, features, rocks, villagers,
/// animals, pots, the creature, lanterns, the town desire flags, and side objects openblack doesn't make: script
/// highlights, spell icons, citadel parts...). Towns, forests, mists, footpaths, streams, planned buildings and the hand don't
/// count. It only goes up; clearing the map sets it to 0 when a land is loaded, and on a fresh boot the first land
/// starts at 2 (the help system made two help spirits before it). A villager's speed setting reads it.
namespace object_index
{
/// A land is loaded: back to 0, or to 2 on the first land of the session
void OnLoadMap();
/// Gives the entity the next index
void Assign(entt::entity entity);
/// Takes numbers for objects openblack doesn't create
void Skip(uint32_t count);
/// A loaded game's counter: the next object takes that number
void Restore(uint32_t next);
/// The number the next object takes
[[nodiscard]] uint32_t Peek();
/// The entity's index, or none (-1)
[[nodiscard]] int64_t Of(entt::entity entity);
/// An order of things that a game played on and the same game saved and loaded give alike (a load hands the handles
/// out in its own order, the creation index it gives back): by the creation index (none last), then the handle
[[nodiscard]] std::pair<int64_t, uint32_t> CreationKey(entt::entity entity);

/// CREATE_NEW_TOWN_SPELL / the town centre's spell icons (TownCentreSpellIcons, at most 6): a town's distinct spell
/// seeds, and whether its centre exists; each new seed of a town with a centre makes an icon
void AddTownSpell(uint32_t town, const std::string& spell);
void OnTownCentre(uint32_t town);
/// A town centre's spell icon takes the next of the numbers its town's spells took for their icons, as the original's
/// icon takes the counter's number as it is made; once every one has been taken, the counter's next number
void AssignTownIcon(entt::entity icon, uint32_t town);
} // namespace object_index

} // namespace openblack::ecs
