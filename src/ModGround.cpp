/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGround.h"

#include <LNDFile.h>

#include "3D/MapCoords.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

bool mod_ground::CellOf(float x, float z, glm::u16vec2& cell)
{
	// the cell as the game finds a point's (its map coordinates' high words), on the map only
	const auto found = map_coords::CellOf(glm::vec2(x, z));
	if (x < 0.0f || z < 0.0f || found.x >= static_cast<int>(map_coords::k_MapCells) ||
	    found.y >= static_cast<int>(map_coords::k_MapCells))
	{
		return false;
	}
	cell = {static_cast<uint16_t>(found.x), static_cast<uint16_t>(found.y)};
	return true;
}

uint32_t mod_ground::FlagsOf(const lnd::LNDCell& cell)
{
	constexpr uint32_t k_AmbientBits = 0xF;
	uint32_t flags = 0;
	if (cell.properties.hasWater != 0)
	{
		flags |= k_ModSdkGroundWater;
	}
	if (cell.properties.coastLine != 0)
	{
		flags |= k_ModSdkGroundCoast;
	}
	// the cell's ambient type, bits 2 to 5 of its flags
	flags |= ((static_cast<uint32_t>(cell.flags) >> 2) & k_AmbientBits) << k_ModSdkAmbientShift;
	return flags;
}
