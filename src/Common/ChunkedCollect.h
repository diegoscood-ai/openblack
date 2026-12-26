/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>

#include <algorithm>
#include <vector>

#include "Common/WorkerPool.h"

/// (openblack engine) A walk over a list cut into chunks that a worker pool does at once, each chunk listing what it
/// gives in its items' order and the chunks' lists joined in theirs: what a pass over the list in its order would give,
/// whatever thread did which chunk. Pure but for the pool
namespace openblack::chunked
{

/// `visit(first, end, out)` once for each chunk [first, end) of [0, count) of `chunkSize` items, on the pool when it
/// has more than one lane and there are two chunks or more (else in one pass, in order); the chunks' `out` lists joined
/// in the chunks' order
template <typename Out, typename Visit>
[[nodiscard]] std::vector<Out> Collect(size_t count, size_t chunkSize, WorkerPool* pool, Visit&& visit)
{
	const size_t chunks = chunkSize == 0 ? 0 : (count + chunkSize - 1) / chunkSize;
	std::vector<std::vector<Out>> lists(chunks);
	const auto chunkOf = [&](size_t chunk) {
		const size_t first = chunk * chunkSize;
		visit(first, std::min(count, first + chunkSize), lists[chunk]);
	};
	if (pool != nullptr && pool->GetLaneCount() > 1 && chunks > 1)
	{
		pool->ForEach(chunks, [&chunkOf](size_t chunk, size_t /*lane*/) { chunkOf(chunk); });
	}
	else
	{
		for (size_t chunk = 0; chunk < chunks; ++chunk)
		{
			chunkOf(chunk);
		}
	}
	std::vector<Out> joined;
	for (auto& list : lists)
	{
		joined.insert(joined.end(), list.begin(), list.end());
	}
	return joined;
}

/// `visit(i)` once for each item i of [0, count), in chunks of `chunkSize` items done on the pool when it has more
/// than one lane and there are two chunks or more (else in one pass, in order). For a walk whose items each fill a slot
/// of their own, read back in the items' order after it: what one pass gives, whatever thread did which chunk
template <typename Visit>
void ForEachInChunks(size_t count, size_t chunkSize, WorkerPool* pool, Visit&& visit)
{
	const size_t chunks = chunkSize == 0 ? 0 : (count + chunkSize - 1) / chunkSize;
	const auto chunkOf = [&](size_t chunk) {
		const size_t first = chunk * chunkSize;
		for (size_t i = first; i < std::min(count, first + chunkSize); ++i)
		{
			visit(i);
		}
	};
	if (pool != nullptr && pool->GetLaneCount() > 1 && chunks > 1)
	{
		pool->ForEach(chunks, [&chunkOf](size_t chunk, size_t /*lane*/) { chunkOf(chunk); });
		return;
	}
	for (size_t chunk = 0; chunk < chunks; ++chunk)
	{
		chunkOf(chunk);
	}
}
} // namespace openblack::chunked
