/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "TiledLand.h"

namespace openblack
{

LandData tiled_land::Tiled(const LandData& land, uint16_t copies)
{
	if (copies <= 1)
	{
		return land;
	}
	LandData tiled = land;
	tiled.blocks.clear();
	tiled.blocks.reserve(land.blocks.size() * copies * copies);
	tiled.blocksPerSide = static_cast<uint16_t>(land.blocksPerSide * copies);
	for (uint16_t x = 0; x < copies; ++x)
	{
		for (uint16_t z = 0; z < copies; ++z)
		{
			const uint32_t offsetX = static_cast<uint32_t>(x) * land.blocksPerSide;
			const uint32_t offsetZ = static_cast<uint32_t>(z) * land.blocksPerSide;
			for (auto block : land.blocks)
			{
				block.blockX += offsetX;
				block.blockZ += offsetZ;
				block.mapX += static_cast<float>(offsetX) * k_BlockSize;
				block.mapZ += static_cast<float>(offsetZ) * k_BlockSize;
				// (the file's own numbering, counted on by whole lands: the first copy's are the land's)
				block.index += static_cast<uint32_t>((x * copies + z) * land.blocks.size());
				tiled.blocks.push_back(block);
			}
		}
	}
	return tiled;
}

} // namespace openblack
