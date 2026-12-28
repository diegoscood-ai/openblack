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
#include <unordered_map>
#include <vector>

#include <entt/entity/fwd.hpp>
#include <glm/vec2.hpp>

#include "ECS/DrawList/GameBlocks.h"
#include "ECS/MapCellsLinkTable.h"
#include "ECS/MapCellsLists.h"

namespace openblack::ecs::systems
{
/// The game's map cells: every cell's two lists, every object's map fields, and the snapshot a read batch shares
/// (ecs::map_cells walks and keeps them through this)
class MapCellsSystemInterface
{
public:
	virtual ~MapCellsSystemInterface() = default;

	/// The cell's lists, every cell made on the first use; null off the map
	[[nodiscard]] virtual map_cells::lists::Cell* CellAt(glm::ivec2 cell) = 0;
	/// The cell's lists; null off the map or while no cell has been made
	[[nodiscard]] virtual const map_cells::lists::Cell* CellIfAny(glm::ivec2 cell) const = 0;
	/// Every cell, x outer and z inner; empty while none has been made
	[[nodiscard]] virtual std::span<const map_cells::lists::Cell> Cells() const = 0;

	/// The object's map fields; null when it is not in the map
	[[nodiscard]] virtual map_cells::lists::Link* LinkOf(entt::entity object) = 0;
	/// Keeps the object's map fields and returns the kept ones (an object already linked keeps its own)
	virtual map_cells::lists::Link& AddLink(entt::entity object, map_cells::lists::Link link) = 0;
	/// The object is no longer in the map
	virtual void RemoveLink(entt::entity object) = 0;
	/// Every object in the map with its fields (walked in creation order)
	[[nodiscard]] virtual const map_cells::lists::LinkTable& Links() const = 0;
	/// Something the turn sync's first pass reads of the object may have changed (Link::changed); nothing for an object
	/// not in the map
	virtual void LinkChanged(entt::entity object) = 0;
	/// The objects whose links are marked changed, in creation order (LinkTable::ChangedInOrder)
	[[nodiscard]] virtual std::vector<entt::entity> ChangedLinksInOrder() = 0;
	/// Every object in the map is tested again at the next sync
	void AllLinksChanged()
	{
		std::vector<entt::entity> objects;
		objects.reserve(Links().size());
		for (const auto& [object, link] : Links().InOrder())
		{
			objects.push_back(object);
		}
		for (const auto object : objects)
		{
			LinkChanged(object);
		}
	}

	/// Empties every cell: no objects, no links
	virtual void Clear() = 0;
	/// The cells a side of the grid: the original's 512, or the island's when it has more (a bigger land), taken as the
	/// grid is made by the first object filed in it and kept until it is emptied; before that, what it would take
	[[nodiscard]] virtual uint32_t Side() const = 0;
	/// A count of the changes to the cells' lists (an object in or out of a cell, every cell emptied), never counted
	/// back, so a walk kept from before can tell it still holds (openblack's cost only)
	[[nodiscard]] virtual uint64_t Generation() const = 0;
	virtual void Changed() = 0;
	/// The registry the lists are read with; another one (or none) empties them first, as its entities are not these
	virtual void UseRegistry(const Registry* registry) = 0;

	/// A read batch opens / closes; they nest, the outermost takes the snapshot the readers share while it lives
	virtual void BeginReadBatch() = 0;
	virtual void EndReadBatch() = 0;
	/// The live batch's snapshot; null without one
	[[nodiscard]] virtual const map_cells::lists::ReadFilter* BatchFilter() const = 0;

	/// The object enters / leaves a cell of a land block's array (draw_list::BlockOf), or of the array outside every
	/// block for none. Clear empties the arrays too. A map that keeps no arrays ignores them
	virtual void InsertInBlock(entt::entity /*object*/, std::optional<uint16_t> /*slot*/) {}
	virtual void RemoveFromBlock(entt::entity /*object*/, std::optional<uint16_t> /*slot*/) {}
	/// The arrays, which the draw list reads; null for a map that keeps none
	[[nodiscard]] virtual const draw_list::GameBlocks* Blocks() const { return nullptr; }

	/// (debug, OPENBLACK_MAPCELLS_VERIFY=1) the counts of the check of the sync's second pass against the things told
	/// since the last sync: the syncs compared, the things the whole pass filed, those of them no tell named, and the
	/// misses logged
	struct SyncVerifyCounts
	{
		uint64_t syncs {0};
		uint64_t filed {0};
		uint64_t missed {0};
		uint32_t logged {0};
	};
	/// Its counts; null for a map that keeps none (the check is then not made)
	[[nodiscard]] virtual SyncVerifyCounts* SyncVerify() { return nullptr; }
	/// The objects not in the map that LinkChanged named since the last take (a component the sync probes gained or
	/// lost by a thing the map does not hold yet), each once, in the order named; a new list starts. None for a map that
	/// keeps no such list
	[[nodiscard]] virtual std::vector<entt::entity> TakeNamedUnlinked() { return {}; }
};
} // namespace openblack::ecs::systems
