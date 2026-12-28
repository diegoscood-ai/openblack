/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandLodVertices.h"

#include <cstdint>

#include <array>

#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "Common/WorkerPool.h"

using namespace openblack;

void graphics::land_lod::BuildVertices(const VertexJob& job, const ecs::draw_list::LodLines& lines, LandIslandInterface& island)
{
	auto& into = *job.into;
	into.clear();
	const auto* kept = job.shared;
	std::optional<ecs::draw_list::BlockMesh> made;
	if (kept == nullptr)
	{
		made = ecs::draw_list::BlockTriangles(job.block->GetLndBlock()->cells, job.block->GetMapPosition(), job.lod, lines);
		kept = &made;
	}
	if (!kept->has_value())
	{
		return;
	}
	std::vector<std::array<uint16_t, 3>> triangles;
	triangles.reserve((*kept)->triangles.size());
	for (const auto& triangle : (*kept)->triangles)
	{
		triangles.push_back({triangle.points[2], triangle.points[1], triangle.points[0]});
	}
	job.block->BuildLodVertexList(into, island, triangles, (*kept)->altitudes);
}

void graphics::land_lod::BuildAll(std::span<const VertexJob> jobs, const ecs::draw_list::LodLines& lines,
                                  LandIslandInterface& island, WorkerPool* pool)
{
	if (pool != nullptr && jobs.size() > 1)
	{
		pool->ForEach(jobs.size(), [&](size_t index, size_t /*lane*/) { BuildVertices(jobs[index], lines, island); });
		return;
	}
	for (const auto& job : jobs)
	{
		BuildVertices(job, lines, island);
	}
}
