/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstdint>

#include <algorithm>

#include <glm/vec2.hpp>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "Common/GameRandom.h"
#include "Locator.h"

// The land queries of the weather code.

namespace openblack::weather
{
/// The land's altitude (0 without a land or outside it)
[[nodiscard]] inline float LandHeightAt(float x, float z)
{
	if (!Locator::terrainSystem::has_value())
	{
		return 0.0f;
	}
	try
	{
		return Locator::terrainSystem::value().GetHeightAt(glm::vec2(x, z));
	}
	catch (...)
	{
		return 0.0f; // no island
	}
}

/// The original's water test compared with 1, as the climates' storm placement does: the cell's water bit is 0x10, so
/// only a point off the map's cells (the island's, 512 a side on the original's) or in a cell of no land block (the
/// test returns 1 there) counts, whatever the cell holds
[[nodiscard]] inline bool IsOffMapOrNoLand(float x, float z)
{
	if (!Locator::terrainSystem::has_value())
	{
		return true;
	}
	// the high word of the 16.16 coordinate x 6553.6 is the 10 m cell (unsigned), against the map's cells (the original's
	// 512; the island's own, whose blocks are read)
	const auto at = map_coords::CellOf(glm::vec2(x, z));
	if (!map_coords::InBounds(at, Locator::terrainSystem::value().GetCellsPerSide()))
	{
		return true;
	}
	return !Locator::terrainSystem::value().HasBlockAt(glm::u16vec2(at));
}

/// The game's synced random numbers (Common/GameRandom.h)
using game_random::GameFloatRand;
using game_random::GameRand;

/// The map's 10 m cells a side the world climate places its storms over: the original's 512 (0x200), or a bigger land's
/// own (the island's cells a side, never fewer than the original's)
[[nodiscard]] inline uint16_t StormCellsSide()
{
	constexpr uint16_t k_OriginalCells = 0x200;
	if (!Locator::terrainSystem::has_value())
	{
		return k_OriginalCells;
	}
	return std::max(Locator::terrainSystem::value().GetCellsPerSide(), k_OriginalCells);
}
} // namespace openblack::weather
