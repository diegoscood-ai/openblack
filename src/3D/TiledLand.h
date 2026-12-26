/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include "3D/LandData.h"

/// (openblack engine, debug only) A land of more blocks a side made in memory from one of the original's: its blocks
/// laid side by side `copies` times along each side, for timing the engine on a big land. The original can load no
/// such land, so it is never a reference nor in a check's run: a debug run asks for it (OPENBLACK_TILED_LAND).
namespace openblack::tiled_land
{
/// A block's side, in map units (16 cells of 10)
constexpr float k_BlockSize = 160.0f;

/// `land` laid `copies` x `copies` times: each copy's blocks moved by whole lands along x and z (their grid place,
/// map place and number), in the order copy (0, 0), (0, 1), ... (1, 0), ..., each copy's blocks in the land's order; the
/// countries, materials, low-resolution pages and noise and bump maps are the land's own, shared by every copy. The
/// file's block table keeps the first copy's blocks only (the land finds its blocks by their own places). A copy meets
/// the next one where the land's own edges are: a land whose edge blocks hold ground has a seam there. One copy (or
/// none) gives the land as it is
[[nodiscard]] LandData Tiled(const LandData& land, uint16_t copies);
} // namespace openblack::tiled_land
