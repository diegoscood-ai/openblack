/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "PlacementLog.h"

#include <cassert>

#include <utility>

using namespace openblack::ecs::systems;

PlacementLog::PlacementLog()
    : _thread(std::this_thread::get_id())
{
}

void PlacementLog::List::Add(entt::entity entity)
{
	if (everything)
	{
		return;
	}
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	if (index >= listed.size())
	{
		listed.resize(index + 1, entt::null);
	}
	if (listed[index] != entity)
	{
		listed[index] = entity;
		moved.push_back(entity);
	}
}

PlacementLogInterface::Taken PlacementLog::List::Take()
{
	for (const auto entity : moved)
	{
		listed[static_cast<size_t>(entt::to_entity(entity))] = entt::null;
	}
	taken.swap(moved);
	moved.clear();
	return {.moved = taken, .everything = std::exchange(everything, false)};
}

void PlacementLog::Moved(entt::entity entity)
{
	assert(std::this_thread::get_id() == _thread && "a placement told off the game's thread");
	if (entity == entt::null)
	{
		return;
	}
	_pick.Add(entity);
	if (_cellsListed)
	{
		_cells.Add(entity);
	}
}

void PlacementLog::Everything()
{
	_pick.everything = true;
	_cells.everything = _cellsListed;
}

PlacementLogInterface::Taken PlacementLog::Take()
{
	return _pick.Take();
}

void PlacementLog::ListForMapCells()
{
	if (!_cellsListed)
	{
		_cellsListed = true;
		_cells.everything = true;
	}
}

PlacementLogInterface::Taken PlacementLog::TakeForMapCells()
{
	return _cells.Take();
}
