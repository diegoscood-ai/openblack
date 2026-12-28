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

#include <optional>
#include <span>
#include <vector>

#include "ECS/DrawList/BlockCull.h"
#include "ECS/DrawList/LandClip.h"

namespace openblack
{
class LandBlock;
class LandIslandInterface;
class WorkerPool;
struct LandVertex;
} // namespace openblack

namespace openblack::graphics::land_lod
{

/// One block's vertices at its level of detail to make: the block, its level, the land pass's triangles of it where that
/// pass made them (null to make them here), and the list they go into
struct VertexJob
{
	const LandBlock* block {nullptr};
	ecs::draw_list::BlockLod lod {};
	const std::optional<ecs::draw_list::BlockMesh>* shared {nullptr};
	std::vector<LandVertex>* into {nullptr};
};

/// A block's vertices at its level of detail into `into` (cleared first): its triangles, the land pass's where given,
/// else BlockTriangles' from its cells, its level and the lines, each taken last point first (the original winds them
/// the other way round from openblack's land mesh), and LandBlock::BuildLodVertexList over them. Empty for a block
/// whose level gives no triangles. It reads the block, the lines and the island's cells alone.
void BuildVertices(const VertexJob& job, const ecs::draw_list::LodLines& lines, LandIslandInterface& island);

/// BuildVertices for every job, the jobs at once on the pool when there are more than one, else, or with no pool, on
/// the calling thread. Each job writes only its own list, so the bytes are the same whatever the pool's threads.
void BuildAll(std::span<const VertexJob> jobs, const ecs::draw_list::LodLines& lines, LandIslandInterface& island,
              WorkerPool* pool);

} // namespace openblack::graphics::land_lod
