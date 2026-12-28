/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <span>
#include <vector>

#include "ModSdk/ModSdkModel.h"

/// A mod's model made lighter to draw as it loads (docs/wiki/sdk/models.md#the-load-step), its meshes only: the
/// original's meshes never go through it. Pure, tested with made models
namespace openblack::mod_model
{

/// A primitive's vertices and triangles as Optimise leaves them, with each vertex's joints and shares when it has them
struct OptimisedPrimitive
{
	std::vector<ModSdkVertex> vertices;
	std::vector<uint16_t> indices;
	std::vector<uint16_t> joints;
	std::vector<uint16_t> secondJoints;
	std::vector<float> secondShares;
};

/// A primitive welded and put in the vertex cache's order:
/// - its vertices that are the same in every field (position, texture coordinate, normal, joints and share, bit for
///   bit) become one;
/// - its triangles are ordered so that each reuses the vertices the ones just before it used (a vertex cache of 32,
///   each vertex scored by its place in the cache and by how few triangles it has left, the next triangle the best
///   scored of those the cache's vertices are in), each triangle keeping its corners' order, so its winding;
/// - its vertices are numbered in the order the triangles first use them, and those no triangle uses are left out
[[nodiscard]] OptimisedPrimitive Optimise(const ModSdkPrimitive& primitive);

/// A model with every primitive optimised; the model given lives in `kept`
struct OptimisedModel
{
	std::vector<OptimisedPrimitive> optimised;
	std::vector<ModSdkPrimitive> primitives;
	std::vector<ModSdkSubmesh> submeshes;
	ModSdkModel model {};
};
void Optimise(const ModSdkModel& model, OptimisedModel& kept);

/// How many vertex-cache misses a triangle list makes in a first-in first-out cache of `cacheSize` (a measure for
/// the tests)
[[nodiscard]] size_t CacheMisses(std::span<const uint16_t> indices, size_t cacheSize);

} // namespace openblack::mod_model
