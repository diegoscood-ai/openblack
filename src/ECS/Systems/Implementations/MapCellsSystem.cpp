/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "MapCellsSystem.h"

#include <cstddef>

#include <algorithm>
#include <utility>

#include <entt/entity/entity.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "EngineConfig.h"
#include "Locator.h"

using namespace openblack::ecs;
using namespace openblack::ecs::systems;
namespace map_coords = openblack::map_coords;
using map_cells::lists::Cell;
using map_cells::lists::Link;
using map_cells::lists::ReadFilter;

namespace
{
/// The place of a cell on the map (InBounds) in the cells of a grid `side` cells a side, x outer and z inner
std::size_t IndexOf(glm::ivec2 cell, uint32_t side)
{
	return static_cast<std::size_t>(cell.x) * side + static_cast<std::size_t>(cell.y);
}

/// The island's cells a side, 0 with no island
uint32_t IslandCellsPerSide()
{
	using openblack::Locator;
	return Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetCellsPerSide() : 0U;
}

/// The grid's side for an island of `island` cells a side: the original's 512 cells, or the island's when it has more
/// (an island of fewer, as a test's, still has the original's 512: its map, not its land)
uint32_t SideFor(uint32_t island)
{
	return std::max(island, map_coords::k_MapCells);
}

uint32_t SideForTheIsland()
{
	return SideFor(IslandCellsPerSide());
}

/// Whether the game runs in debug mode (--debug), where the grid tells of a side made without the land it is for
bool DebugMode()
{
	using openblack::Locator;
	return Locator::config::has_value() && Locator::config::value().debugMode;
}
} // namespace

Cell* MapCellsSystem::CellAt(glm::ivec2 cell)
{
	if (_cells.empty())
	{
		// made by the first object filed in it, at the island's size, and kept until the cells are emptied
		const uint32_t island = IslandCellsPerSide();
		_side = SideFor(island);
		if (island == 0 && DebugMode())
		{
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				SPDLOG_LOGGER_INFO(logger, "Map cells: the grid is made at {} cells a side with no island loaded", _side);
			}
		}
		if (!map_coords::InBounds(cell, _side))
		{
			return nullptr;
		}
		_cells.resize(static_cast<std::size_t>(_side) * _side);
		// and the land blocks' arrays, a table of the grid's blocks a side
		_blocks.SetSide(draw_list::BlockTableSide(_side));
	}
	if (!map_coords::InBounds(cell, _side))
	{
		return nullptr;
	}
	return &_cells[IndexOf(cell, _side)];
}

const Cell* MapCellsSystem::CellIfAny(glm::ivec2 cell) const
{
	if (_cells.empty() || !map_coords::InBounds(cell, _side))
	{
		return nullptr;
	}
	return &_cells[IndexOf(cell, _side)];
}

uint32_t MapCellsSystem::Side() const
{
	// the grid keeps its side until it is emptied; before it is made, what the island there now would make it
	return _cells.empty() ? SideForTheIsland() : _side;
}

std::span<const Cell> MapCellsSystem::Cells() const
{
	return _cells;
}

Link* MapCellsSystem::LinkOf(entt::entity object)
{
	const auto index = static_cast<std::size_t>(entt::to_entity(object));
	if (index >= _index.size())
	{
		return nullptr; // no entity of this index has been linked
	}
	const auto& slot = _index[index];
	if (slot.link != nullptr && slot.entity == object)
	{
		return slot.link;
	}
	if (!slot.shared)
	{
		return nullptr; // the slot's entity, if any, is the only linked one of this index
	}
	return _links.Find(object);
}

Link& MapCellsSystem::AddLink(entt::entity object, Link link)
{
	const auto [found, inserted] = _links.Add(object, std::move(link));
	if (inserted)
	{
		const auto index = static_cast<std::size_t>(entt::to_entity(object));
		if (index >= _index.size())
		{
			_index.resize(index + 1);
		}
		auto& slot = _index[index];
		if (slot.link == nullptr)
		{
			slot.entity = object;
			slot.link = found;
		}
		else
		{
			slot.shared = true; // another version of this index is still linked: the map answers for this one
		}
	}
	return *found;
}

void MapCellsSystem::RemoveLink(entt::entity object)
{
	_links.Remove(object);
	const auto index = static_cast<std::size_t>(entt::to_entity(object));
	if (index < _index.size() && _index[index].link != nullptr && _index[index].entity == object)
	{
		_index[index].entity = entt::null;
		_index[index].link = nullptr; // a shared slot stays shared: another version may still be in the map
	}
}

const map_cells::lists::LinkTable& MapCellsSystem::Links() const
{
	return _links;
}

void MapCellsSystem::LinkChanged(entt::entity object)
{
	if (auto* link = LinkOf(object); link != nullptr)
	{
		_links.NoteChanged(object, *link);
		return;
	}
	// not in the map: named for the next sync, which may now find it fileable
	if (object == entt::null)
	{
		return;
	}
	const auto index = static_cast<size_t>(entt::to_entity(object));
	if (index >= _namedUnlinkedAt.size())
	{
		_namedUnlinkedAt.resize(index + 1, entt::null);
	}
	if (_namedUnlinkedAt[index] != object)
	{
		_namedUnlinkedAt[index] = object;
		_namedUnlinked.push_back(object);
	}
}

std::vector<entt::entity> MapCellsSystem::TakeNamedUnlinked()
{
	for (const auto object : _namedUnlinked)
	{
		_namedUnlinkedAt[static_cast<size_t>(entt::to_entity(object))] = entt::null;
	}
	return std::exchange(_namedUnlinked, {});
}

std::vector<entt::entity> MapCellsSystem::ChangedLinksInOrder()
{
	return _links.ChangedInOrder();
}

void MapCellsSystem::Clear()
{
	// as the land changes: told in debug mode when the grid emptied was another side than the island there now
	if (!_cells.empty() && DebugMode())
	{
		const uint32_t island = IslandCellsPerSide();
		if (island != 0 && SideFor(island) != _side)
		{
			if (auto logger = spdlog::get("game"); logger != nullptr)
			{
				SPDLOG_LOGGER_INFO(logger, "Map cells: the grid emptied was {} cells a side, the island there now {}", _side,
				                   island);
			}
		}
	}
	++_generation;
	_cells.clear();
	_side = map_coords::k_MapCells;
	_links.Clear();
	_index.clear();
	_blocks.Clear();
	_blocks.SetSide(draw_list::BlockTableSide(_side));
	_namedUnlinked.clear();
	_namedUnlinkedAt.clear();
}

void MapCellsSystem::UseRegistry(const Registry* registry)
{
	if (registry != _registry)
	{
		Clear();
		_registry = registry;
	}
}

void MapCellsSystem::BeginReadBatch()
{
	if (_batchDepth++ == 0)
	{
		_batchFilter.emplace();
	}
}

void MapCellsSystem::EndReadBatch()
{
	if (--_batchDepth == 0)
	{
		_batchFilter.reset();
	}
}

const ReadFilter* MapCellsSystem::BatchFilter() const
{
	return _batchFilter ? &*_batchFilter : nullptr;
}

void MapCellsSystem::InsertInBlock(entt::entity object, std::optional<uint16_t> slot)
{
	_blocks.Of(slot).Insert(object);
}

void MapCellsSystem::RemoveFromBlock(entt::entity object, std::optional<uint16_t> slot)
{
	_blocks.Of(slot).Remove(object);
}

const openblack::ecs::draw_list::GameBlocks* MapCellsSystem::Blocks() const
{
	return &_blocks;
}
