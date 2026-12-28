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
#include <vector>

#include <entt/core/fwd.hpp>
#include <entt/entity/entity.hpp>
#include <entt/entity/fwd.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "ECS/MapCells.h"
#include "ECS/MapCollide.h"
#include "Enums.h"

namespace openblack::ecs
{
class Registry;
}

/// The data of the map cells' object lists (ECS/MapCells.h), kept by the map cells system
namespace openblack::ecs::map_cells::lists
{
/// A map cell: the first mobile object and the first fixed one
struct Cell
{
	entt::entity mobile {entt::null};
	entt::entity fixed {entt::null};
};

/// A MultiMapFixed's next object in one cell, and that cell's x and z
struct MultiCellLink
{
	entt::entity next {entt::null};
	int16_t x {0};
	int16_t z {0};
};

/// An object's map fields: the next, whether it is in the fixed list, the mobile list's previous, and for a
/// MultiMapFixed one next per cell
struct Link
{
	InsertKind kind {InsertKind::None};
	ObjectType type {ObjectType::Invalid};
	bool fixedList {false};
	entt::entity next {entt::null};
	entt::entity prev {entt::null};
	glm::ivec2 cell {0};
	std::vector<MultiCellLink> children;
	// what the cells were worked out from (openblack: Sync's move test)
	int32_t x {0};
	int32_t z {0};
	glm::mat3 rotation {1.0f};
	glm::vec3 scale {1.0f};
	entt::id_type mesh {0};
	/// Where a plain position set left the object (its x, z MapCoords): while it stands there, Sync does not refile it
	std::optional<glm::ivec2> keptAt;
	/// The collide data (none for the Object class), built on insert, so kept here from the same insert
	std::optional<map_collide::Shape> collide;
	/// (openblack's cost only) something the turn sync's first pass reads of the object may have changed since that
	/// pass last tested it: a component it reads gained or lost, the entity gone, the read filter taking it out; true
	/// as the link is made, so a new link is tested at the next sync (map_cells::Sync)
	bool changed {true};
	/// The object's creation index (object_index::Of; -1 for none), taken as it is filed and kept as the index is given
	/// again (a saved game's load gives back the saved one after the thing is made and filed): the order the turn
	/// sync's first pass takes the objects in (LinkTable), known even once the thing is gone
	int64_t created {-1};
};

/// What the readers skip: what the original has already taken out of the map (on starting physics, from the hand or
/// not, on the hand's pick-up, on deletion). Taken when it is made (MapCells.cpp)
struct ReadFilter
{
	const Registry* registry {nullptr};
	std::optional<entt::entity> held;
	/// What the computer players' hands hold: out of the map as the player's hand's is
	std::vector<entt::entity> heldByComputerHands;
	/// What the creatures hold in their hands: out of the map from the take until they let go of it
	std::vector<entt::entity> heldByCreatures;
	std::vector<entt::entity> thrown;
	std::vector<entt::entity> flying;
	/// The four lists above as one, sorted, so Out finds an object in them in a few steps (the same answer as looking
	/// through each; openblack's cost only)
	std::vector<entt::entity> outOfMap;
	/// The registry's Unavailable and CarriedByTornado storages as the filter was made, null for one that did not exist
	/// yet (then the registry is asked each time), so each read asks a storage, not the registry's whole lookup
	/// (openblack's cost only)
	const entt::sparse_set* unavailable {nullptr};
	const entt::sparse_set* carried {nullptr};

	ReadFilter();
	[[nodiscard]] bool Out(entt::entity object) const;
};
} // namespace openblack::ecs::map_cells::lists
