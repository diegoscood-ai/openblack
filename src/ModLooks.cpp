/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModLooks.h"

#include <cmath>

using namespace openblack;

uint32_t mod_looks::RollOf(glm::vec2 position)
{
	// 64-bit FNV-1a over the place's whole thousandths
	const auto x = static_cast<int64_t>(std::llround(static_cast<double>(position.x) * 1000.0));
	const auto z = static_cast<int64_t>(std::llround(static_cast<double>(position.y) * 1000.0));
	uint64_t hash = 0xcbf29ce484222325ULL;
	for (const auto value : {x, z})
	{
		auto bits = static_cast<uint64_t>(value);
		for (int byte = 0; byte < 8; ++byte)
		{
			hash = (hash ^ (bits & 0xFFU)) * 0x100000001b3ULL;
			bits >>= 8U;
		}
	}
	// mixed through (splitmix64's finaliser), so that near places spread over the hundred
	hash = (hash ^ (hash >> 30U)) * 0xbf58476d1ce4e5b9ULL;
	hash = (hash ^ (hash >> 27U)) * 0x94d049bb133111ebULL;
	hash ^= hash >> 31U;
	return static_cast<uint32_t>(hash % 100U);
}

std::optional<size_t> mod_looks::Chosen(std::span<const uint8_t> shares, glm::vec2 position)
{
	const auto roll = RollOf(position);
	uint32_t passed = 0;
	for (size_t look = 0; look < shares.size(); ++look)
	{
		passed += shares[look];
		if (roll < passed)
		{
			return look;
		}
	}
	return std::nullopt;
}
