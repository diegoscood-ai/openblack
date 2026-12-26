/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectOrder.h"

#include <algorithm>
#include <numeric>
#include <unordered_map>
#include <utility>

namespace openblack::graphics::object_order
{

PhysicsSplit SplitPhysics(std::span<const Row> rows, std::span<const uint8_t> drawn, size_t rowCount,
                          std::span<const entt::entity> physics, std::span<const entt::entity> sunk)
{
	enum class Part : uint8_t
	{
		List,
		Physics,
		Sunk,
	};
	std::vector<entt::entity> flying(physics.begin(), physics.end());
	std::ranges::sort(flying);
	std::vector<entt::entity> under(sunk.begin(), sunk.end());
	std::ranges::sort(under);
	std::vector<Part> parts(rowCount, Part::List);
	for (const auto& row : rows)
	{
		if (row.index >= rowCount)
		{
			continue;
		}
		if (std::ranges::binary_search(flying, row.object))
		{
			parts[row.index] = Part::Physics;
		}
		// a sunk one in neither draw
		if (std::ranges::binary_search(under, row.object))
		{
			parts[row.index] = Part::Sunk;
		}
	}
	PhysicsSplit split {.list = std::vector<uint8_t>(rowCount, 0),
	                    .physics = std::vector<uint8_t>(rowCount, 0),
	                    .queued = std::vector<uint8_t>(rowCount, 0)};
	for (size_t row = 0; row < rowCount; ++row)
	{
		const bool isDrawn = row >= drawn.size() || drawn[row] != 0;
		split.list[row] = isDrawn && parts[row] == Part::List ? 1 : 0;
		split.physics[row] = isDrawn && parts[row] == Part::Physics ? 1 : 0;
		split.queued[row] = isDrawn && parts[row] != Part::Sunk ? 1 : 0;
	}
	return split;
}

Places::Places(const FrameOrder& order)
    : _tailStart(static_cast<uint32_t>(order.visited.size()))
    , _physicsStart(static_cast<uint32_t>(order.visited.size() + order.tail.size()))
{
	// the three parts one after the other, each object's first place in them kept by its entity index
	// (list_places::Places): the list's, else the tail's, else the physics objects'
	std::vector<entt::entity> all;
	all.reserve(order.visited.size() + order.tail.size() + order.physics.size());
	all.insert(all.end(), order.visited.begin(), order.visited.end());
	all.insert(all.end(), order.tail.begin(), order.tail.end());
	all.insert(all.end(), order.physics.begin(), order.physics.end());
	_places.Make(all);
}

Key Places::KeyOf(entt::entity object, uint8_t step) const
{
	const auto place = _places.Of(object);
	if (!place.has_value())
	{
		return {.band = Band::NotPlaced, .place = 0, .step = step};
	}
	if (*place < _tailStart)
	{
		return {.band = Band::List, .place = *place, .step = step};
	}
	if (*place < _physicsStart)
	{
		return {.band = Band::Tail, .place = *place - _tailStart, .step = step};
	}
	return {.band = Band::AfterLeashes, .place = *place - _physicsStart, .step = step};
}

std::vector<Key> Places::RowKeys(std::span<const Row> rows, size_t rowCount) const
{
	std::vector<Key> keys(rowCount, Key {.band = Band::NotPlaced, .place = 0, .step = k_OwnStep});
	for (const auto& row : rows)
	{
		if (row.index < rowCount)
		{
			keys[row.index] = KeyOf(row.object, row.step);
		}
	}
	return keys;
}

std::vector<entt::entity> TailOrder(std::span<const entt::entity> roots, std::span<const entt::entity> walkers,
                                    std::span<const entt::entity> souls, std::span<const entt::entity> fallingChests,
                                    std::span<const entt::entity> marks)
{
	std::vector<entt::entity> tail;
	tail.reserve(roots.size() + walkers.size() + souls.size() + fallingChests.size() + marks.size());
	for (const auto part : {roots, walkers, souls, fallingChests, marks})
	{
		tail.insert(tail.end(), part.begin(), part.end());
	}
	return tail;
}

size_t SegmentOf(Key key, std::span<const Key> blendedKeys)
{
	// the blended ones strictly before it: one at the same key is drawn after it
	return static_cast<size_t>(std::ranges::lower_bound(blendedKeys, key) - blendedKeys.begin());
}

std::vector<uint8_t> SegmentRows(std::span<const Key> keys, std::span<const Key> breakKeys, std::span<const uint8_t> listed,
                                 std::span<const uint32_t> ownRows, size_t segment)
{
	std::vector<uint8_t> rows(keys.size());
	for (uint32_t row = 0; row < rows.size(); ++row)
	{
		const bool drawn = row >= listed.size() || listed[row] != 0;
		rows[row] = drawn && SegmentOf(keys[row], breakKeys) == segment ? 1 : 0;
	}
	for (const auto row : ownRows)
	{
		if (row < rows.size())
		{
			rows[row] = 0;
		}
	}
	return rows;
}

std::vector<std::vector<uint32_t>> RowsBySegment(std::span<const Key> keys, std::span<const Key> breakKeys,
                                                 std::span<const uint8_t> listed, std::span<const uint32_t> ownRows)
{
	std::vector<std::vector<uint32_t>> segments(breakKeys.size() + 1);
	std::vector<uint8_t> own(keys.size());
	for (const auto row : ownRows)
	{
		if (row < own.size())
		{
			own[row] = 1;
		}
	}
	for (uint32_t row = 0; row < keys.size(); ++row)
	{
		const bool drawn = row >= listed.size() || listed[row] != 0;
		if (drawn && own[row] == 0)
		{
			segments[SegmentOf(keys[row], breakKeys)].push_back(row);
		}
	}
	return segments;
}

Key QueueKey(std::span<const Key> keys, uint32_t row, bool hand, bool held)
{
	if (hand)
	{
		return {.band = Band::Hand, .step = k_OwnStep};
	}
	if (held)
	{
		return {.band = Band::Hand, .step = 0};
	}
	return row < keys.size() ? keys[row] : Key {.band = Band::NotPlaced};
}

std::vector<size_t> ArrivalOrder(std::span<const Key> keys)
{
	std::vector<size_t> order(keys.size());
	std::iota(order.begin(), order.end(), size_t {0});
	std::ranges::stable_sort(order, {}, [keys](size_t i) { return keys[i]; });
	return order;
}

} // namespace openblack::graphics::object_order
