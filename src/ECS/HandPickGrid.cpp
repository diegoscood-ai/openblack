/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "HandPickGrid.h"

#include <cmath>

#include <algorithm>

#include <glm/geometric.hpp>

namespace openblack::ecs::hand_pick_grid
{

namespace
{
/// The cell a coordinate in metres falls in (may be off the grid; a coordinate past a billion metres either way, or
/// not a number, is taken as that far off it)
int32_t CellOf(double metres)
{
	constexpr double k_Far = 1.0e9;
	if (!(metres > -k_Far))
	{
		return -1;
	}
	return static_cast<int32_t>(std::floor(std::min(metres, k_Far) / static_cast<double>(k_CellMetres)));
}
} // namespace

void Grid::Reset(uint32_t mapCells)
{
	_side = SideFor(mapCells);
	_cells.assign(static_cast<size_t>(_side) * static_cast<size_t>(_side), {});
	_linear.clear();
	_entries.clear();
	_count = 0;
	_seen.clear();
	_query = 0;
}

const Grid::Entry* Grid::EntryOf(entt::entity entity) const
{
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	if (index >= _entries.size() || _entries[index].entity != entity)
	{
		return nullptr;
	}
	return &_entries[index];
}

void Grid::File(entt::entity entity, glm::vec2 centreXZ, float radius, bool linear)
{
	Unfile(entity);
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	if (index >= _entries.size())
	{
		_entries.resize(index + 1);
	}
	auto& entry = _entries[index];
	entry.entity = entity;
	entry.filed = {.centreXZ = centreXZ, .radius = radius};
	const double reach = static_cast<double>(ReachOf(radius)) + static_cast<double>(k_FiledMargin);
	const auto x0 = CellOf(static_cast<double>(centreXZ.x) - reach);
	const auto x1 = CellOf(static_cast<double>(centreXZ.x) + reach);
	const auto z0 = CellOf(static_cast<double>(centreXZ.y) - reach);
	const auto z1 = CellOf(static_cast<double>(centreXZ.y) + reach);
	// a reach not wholly on the grid (a thing off the map, or a place or a radius not a number, which the pick's first
	// test never drops) is tested at every pick
	const bool onGrid = std::isfinite(reach) && std::isfinite(centreXZ.x) && std::isfinite(centreXZ.y) && x0 >= 0 && z0 >= 0 &&
	                    x1 < _side && z1 < _side;
	entry.filed.linear = linear || !onGrid;
	++_count;
	if (entry.filed.linear)
	{
		entry.linearAt = static_cast<uint32_t>(_linear.size());
		_linear.push_back(entity);
		return;
	}
	entry.filed.firstCell = {x0, z0};
	entry.filed.lastCell = {x1, z1};
	for (int32_t z = z0; z <= z1; ++z)
	{
		for (int32_t x = x0; x <= x1; ++x)
		{
			CellAt(x, z).push_back(entity);
		}
	}
}

void Grid::Unfile(entt::entity entity)
{
	const auto* found = EntryOf(entity);
	if (found == nullptr)
	{
		return;
	}
	auto& entry = _entries[static_cast<size_t>(entt::to_entity(entity))];
	if (entry.filed.linear)
	{
		const auto at = entry.linearAt;
		const auto last = _linear.back();
		_linear[at] = last;
		_linear.pop_back();
		if (last != entity)
		{
			_entries[static_cast<size_t>(entt::to_entity(last))].linearAt = at;
		}
	}
	else
	{
		for (int32_t z = entry.filed.firstCell.y; z <= entry.filed.lastCell.y; ++z)
		{
			for (int32_t x = entry.filed.firstCell.x; x <= entry.filed.lastCell.x; ++x)
			{
				auto& cell = CellAt(x, z);
				if (const auto it = std::ranges::find(cell, entity); it != cell.end())
				{
					*it = cell.back();
					cell.pop_back();
				}
			}
		}
	}
	entry = {};
	--_count;
}

void Grid::Collect(const std::vector<entt::entity>& from, std::vector<entt::entity>& out) const
{
	for (const auto entity : from)
	{
		const auto index = static_cast<size_t>(entt::to_entity(entity));
		if (index >= _seen.size())
		{
			_seen.resize(index + 1, 0);
		}
		if (_seen[index] != _query)
		{
			_seen[index] = _query;
			out.push_back(entity);
		}
	}
}

void Grid::Along(glm::vec2 originXZ, glm::vec2 directionXZ, std::vector<entt::entity>& out) const
{
	if (++_query == 0)
	{
		// the marks wrapped: none of them is this query's
		std::ranges::fill(_seen, 0u);
		_query = 1;
	}
	Collect(_linear, out);
	if (_side <= 0)
	{
		return;
	}
	// a line not a number: the pick's first test drops nothing, so every thing is taken
	if (!std::isfinite(originXZ.x) || !std::isfinite(originXZ.y) || !std::isfinite(directionXZ.x) ||
	    !std::isfinite(directionXZ.y))
	{
		for (const auto& cell : _cells)
		{
			Collect(cell, out);
		}
		return;
	}
	const double ox = originXZ.x;
	const double oz = originXZ.y;
	const double dx = directionXZ.x;
	const double dz = directionXZ.y;
	// the pick's own test then takes the origin's distance alone
	if (!(glm::dot(directionXZ, directionXZ) > 1e-12f))
	{
		const auto x = CellOf(ox);
		const auto z = CellOf(oz);
		if (x >= 0 && z >= 0 && x < _side && z < _side)
		{
			Collect(_cells[static_cast<size_t>(z * _side + x)], out);
		}
		return;
	}
	// along the line's longer axis seen from above, one row of cells at a time: in each, the cells between where the
	// line enters and leaves it on the other axis (the filed reaches carry the margin for the floats)
	const bool alongX = std::abs(dx) >= std::abs(dz);
	const double slope = alongX ? dz / dx : dx / dz;
	const double start = alongX ? ox : oz;
	const double across = alongX ? oz : ox;
	const auto size = static_cast<double>(k_CellMetres);
	for (int32_t row = 0; row < _side; ++row)
	{
		const double a = across + (static_cast<double>(row) * size - start) * slope;
		const double b = across + (static_cast<double>(row + 1) * size - start) * slope;
		const auto first = std::max(CellOf(std::min(a, b)), 0);
		const auto last = std::min(CellOf(std::max(a, b)), _side - 1);
		for (int32_t other = first; other <= last; ++other)
		{
			const auto x = alongX ? row : other;
			const auto z = alongX ? other : row;
			Collect(_cells[static_cast<size_t>(z * _side + x)], out);
		}
	}
}

std::optional<placement_verify::FiledGeometry> Grid::Filed(entt::entity entity) const
{
	if (const auto* entry = EntryOf(entity); entry != nullptr)
	{
		return entry->filed;
	}
	return std::nullopt;
}

} // namespace openblack::ecs::hand_pick_grid
