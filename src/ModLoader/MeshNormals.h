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

#include <span>

#include "../ModSdk/ModSdkModel.h"

namespace mod_loader
{

/// Faces meeting at a corner further apart than this (the cosine of 60 degrees) keep a hard edge between them
inline constexpr float k_HardEdgeCosine = 0.5f;

/// Normals for a primitive whose file gives none, made smooth: each vertex's normal is the sum of the faces, weighted
/// by their area, of every vertex at its place (a file's vertices split along a texture seam count as one), less the
/// faces turned more than 60 degrees from its own, so a leaf's fold is lit smoothly while its sharp edges stay crisp.
/// A face whose corners are not among the vertices is left out.
void MakeSmoothNormals(std::span<ModSdkVertex> vertices, std::span<const uint16_t> indices);

} // namespace mod_loader
