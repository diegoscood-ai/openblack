/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ListOrderRuns.h"

#include <algorithm>

namespace openblack::graphics::list_order_runs
{

std::vector<uint32_t> InDrawOrder(std::span<const instance_runs::Run> runs, std::span<const object_order::Key> keys)
{
	std::vector<uint32_t> rows;
	InDrawOrder(runs, keys, rows);
	return rows;
}

void InDrawOrder(std::span<const instance_runs::Run> runs, std::span<const object_order::Key> keys, std::vector<uint32_t>& rows)
{
	rows.clear();
	size_t total = 0;
	for (const auto& run : runs)
	{
		total += run.count;
	}
	rows.reserve(total);
	for (const auto& run : runs)
	{
		for (uint32_t i = 0; i < run.count; ++i)
		{
			rows.push_back(run.offset + i);
		}
	}
	const auto keyOf = [&keys](uint32_t row) {
		return row < keys.size() ? keys[row] : object_order::Key {.band = object_order::Band::NotPlaced};
	};
	// the runs come in row order, so a stable sort keeps the rows of equal keys in their row order
	std::ranges::stable_sort(rows, [&keyOf](uint32_t a, uint32_t b) { return keyOf(a) < keyOf(b); });
}

bool InRowOrder(std::span<const uint32_t> rows) noexcept
{
	return std::ranges::is_sorted(rows);
}

std::vector<Group> Groups(std::span<const uint32_t> rows, const RowMap<uint8_t>& forcedAlphaRefs)
{
	std::vector<Group> groups;
	const auto count = static_cast<uint32_t>(rows.size());
	uint32_t first = 0;
	const auto flush = [&groups, &first](uint32_t at) {
		if (at > first)
		{
			groups.push_back({.first = first, .count = at - first});
		}
	};
	if (!forcedAlphaRefs.empty())
	{
		for (uint32_t i = 0; i < count; ++i)
		{
			const auto forced = forcedAlphaRefs.find(rows[i]);
			if (forced == forcedAlphaRefs.end())
			{
				continue;
			}
			flush(i);
			groups.push_back({.first = i, .count = 1, .forcedAlphaRef = forced->second});
			first = i + 1;
		}
	}
	flush(count);
	return groups;
}

} // namespace openblack::graphics::list_order_runs
