/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "RowRefill.h"

#include <algorithm>

using namespace openblack::graphics;

row_refill::RowsToWrite row_refill::Of(const KeptRows& kept, std::span<const entt::entity> marked, row_inputs::Mask moved)
{
	RowsToWrite out;
	const size_t rows = std::min(kept.entities.size(), kept.inputs.size());
	out.rows.assign(rows, 0);
	// the marked entities, then the entities that read one (the edges by source), by entity index
	size_t indices = 0;
	for (size_t row = 0; row < rows; ++row)
	{
		indices = std::max(indices, static_cast<size_t>(entt::to_entity(kept.entities[row])) + 1);
	}
	std::vector<uint8_t> isMarked(indices, 0);
	std::vector<uint8_t> readsMarked(indices, 0);
	for (const auto entity : marked)
	{
		if (const auto index = static_cast<size_t>(entt::to_entity(entity)); index < indices)
		{
			isMarked[index] = 1;
		}
		const auto first = std::ranges::lower_bound(kept.readsBySource, entt::to_integral(entity), {},
		                                            [](const auto& edge) { return entt::to_integral(edge.first); });
		for (auto it = first; it != kept.readsBySource.end() && it->first == entity; ++it)
		{
			if (const auto index = static_cast<size_t>(entt::to_entity(it->second)); index < indices)
			{
				readsMarked[index] = 1;
			}
		}
	}
	for (size_t row = 0; row < rows; ++row)
	{
		const auto index = static_cast<size_t>(entt::to_entity(kept.entities[row]));
		if (isMarked[index] != 0)
		{
			++out.own;
		}
		else if (readsMarked[index] != 0)
		{
			++out.read;
		}
		else if (const auto hit = kept.inputs[row] & moved; hit != 0)
		{
			++out.inputs;
			for (size_t input = 0; input < out.byInput.size(); ++input)
			{
				out.byInput.at(input) += (hit >> input) & 1u;
			}
		}
		else
		{
			continue;
		}
		out.rows[row] = 1;
	}
	return out;
}

void row_refill::PatchReads(std::vector<std::pair<entt::entity, entt::entity>>& readsBySource,
                            std::span<const uint8_t> readerWritten, std::vector<std::pair<entt::entity, entt::entity>> added)
{
	std::erase_if(readsBySource, [&readerWritten](const auto& edge) {
		const auto index = static_cast<size_t>(entt::to_entity(edge.second));
		return index < readerWritten.size() && readerWritten[index] != 0;
	});
	const auto key = [](const auto& edge) { return std::pair(entt::to_integral(edge.first), entt::to_integral(edge.second)); };
	std::ranges::sort(added, {}, key);
	const auto middle = static_cast<std::ptrdiff_t>(readsBySource.size());
	readsBySource.insert(readsBySource.end(), added.begin(), added.end());
	std::inplace_merge(readsBySource.begin(), readsBySource.begin() + middle, readsBySource.end(),
	                   [&key](const auto& a, const auto& b) { return key(a) < key(b); });
	const auto [from, to] = std::ranges::unique(readsBySource);
	readsBySource.erase(from, to);
}
