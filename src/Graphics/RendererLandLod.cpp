/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The land blocks the land and the mirrored land draw at their level of detail: the triangles the original emits for a block at
// a coarser grid, blended towards one or with seams towards a coarser neighbour (draw_list::BlockTriangles), built for the
// frame. The colour is the block's texture by position, so the coarser triangles show the same texels.
// docs/wiki/rendering/visible-blocks-and-lod.md#the-blocks-level-of-detail

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <string>
#include <vector>

#include <bgfx/bgfx.h>
#include <spdlog/spdlog.h>

#include "3D/Clouds.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "Common/WorkerPools.h"
#include "ECS/DrawList/LandClip.h"
#include "ECS/Systems/ObjectDrawListSystemInterface.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/LandLodVertices.h"
#include "Graphics/Mesh.h"
#include "Graphics/VertexBuffer.h"
#include "Locator.h"
#include "Profiler.h"
#include "Renderer.h"

using namespace openblack;
using namespace openblack::graphics;

namespace
{
/// Whether a block's level of detail draws other triangles than its full mesh: a coarser grid, a blend towards one or
/// seams towards a coarser neighbour
[[nodiscard]] bool DrawnAtItsLevelOfDetail(const ecs::draw_list::BlockLod& lod)
{
	return lod.meshLod != 0 || lod.meshBlending != 0 || lod.meshLodType != 0;
}
} // namespace

void Renderer::PrepareLandLod(LandIslandInterface& island) const
{
	_frameLandLod.clear();
	if (!Locator::objectDrawListSystem::has_value())
	{
		return;
	}
	const auto& drawList = Locator::objectDrawListSystem::value();
	const auto& blocks = island.GetBlocks();
	const auto states = drawList.BlockStates();
	// the list's blocks are the land's, in its order, one for each block with its record
	if (states.size() != blocks.size())
	{
		return;
	}
	const auto& lines = drawList.LodLinesNow();
	// (frame stats) the triangles, the vertices and the uploads, each summed over the frame's blocks
	// (Profiler::BeginSummedScoped); nothing timed with no profiler
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	const auto timed = [profiler](Profiler::Stage stage, const auto& work) {
		if (profiler == nullptr)
		{
			work();
			return;
		}
		const auto section = profiler->BeginSummedScoped(stage);
		work();
	};
	// a block's vertices are kept with what they were made from: the count of altitudes set in the cells its mesh reads
	// (LandIslandInterface::BlockCellsRevision: only SetCellAltitude writes a land's cells), its level of detail, and the
	// line its copy blends against (blending 1 the inner, 3 the outer; none otherwise); a new land, its countries'
	// table or a new landscape drops them all
	if (_landLodKeptIsland != &island || _landLodKeptCountries != island.GetCountries().data() ||
	    _landLodKeptGeneration != Clouds::GetLandscapeGeneration())
	{
		_landLodKept.clear();
		_landLodBuffers = 0;
		_landLodKeptIsland = &island;
		_landLodKeptCountries = island.GetCountries().data();
		_landLodKeptGeneration = Clouds::GetLandscapeGeneration();
	}
	// OPENBLACK_LAND_LOD_VERIFY=1: every 60th frame each kept block's vertices are made again, from the block's triangles
	// made here too, and compared
	static const bool k_Verify = [] {
		const char* verify = std::getenv("OPENBLACK_LAND_LOD_VERIFY");
		return verify != nullptr && verify[0] == '1';
	}();
	const bool verifyNow = k_Verify && (_landLodFrames++ % 60) == 0;
	std::vector<LandVertex> vertices;
	bgfx::VertexLayout layout;
	layout.begin().skip(static_cast<uint8_t>(sizeof(LandVertex))).end();
	// the blocks whose vertices are out of date made again first, a block a job on the pool, all of them waited for here
	// (a camera's move moves the lines the blending blocks blend against, so a pan makes the whole ring again each frame);
	// the kept records taken on this thread first, so the map does not change while the jobs run
	std::vector<graphics::land_lod::VertexJob> rebuilds;
	std::vector<uint8_t> rebuiltAt(blocks.size(), 0);
	for (const uint16_t index : drawList.VisibleBlocks())
	{
		if (index >= blocks.size() || !DrawnAtItsLevelOfDetail(states[index].lod) || !blocks[index].GetLndBlock())
		{
			continue;
		}
		const auto& block = blocks[index];
		const auto& lod = states[index].lod;
		std::array<uint32_t, 5> line {};
		if (lod.meshBlending == 1 || lod.meshBlending == 3)
		{
			const auto& used = lod.meshBlending == 1 ? lines.inner : lines.outer;
			line = {std::bit_cast<uint32_t>(used.along.x), std::bit_cast<uint32_t>(used.along.z),
			        std::bit_cast<uint32_t>(used.point.x), std::bit_cast<uint32_t>(used.point.z),
			        std::bit_cast<uint32_t>(used.width)};
		}
		const auto revision = island.BlockCellsRevision(index);
		const std::array<uint32_t, 3> lodKey {lod.meshLod, lod.meshBlending, lod.meshLodType};
		auto& kept = _landLodKept[&block];
		if (!kept.made || kept.revision != revision || kept.lod != lodKey || kept.line != line)
		{
			rebuilds.push_back({.block = &block, .lod = lod, .shared = drawList.LandPassMesh(index), .into = &kept.vertices});
			rebuiltAt[index] = 1;
			kept.made = true;
			kept.revision = revision;
			kept.lod = lodKey;
			kept.line = line;
			kept.bufferCurrent = false;
		}
	}
	if (rebuilds.size() > 1 && _landLodPool == nullptr)
	{
		_landLodPool = MakeWorkerPool();
	}
	// (timed whole on this thread: the profile is the frame's thread's alone, so nothing is timed on the pool's)
	timed(Profiler::Stage::LandLodVertices, [&] { graphics::land_lod::BuildAll(rebuilds, lines, island, _landLodPool.get()); });
	for (const uint16_t index : drawList.VisibleBlocks())
	{
		if (index >= blocks.size() || !DrawnAtItsLevelOfDetail(states[index].lod))
		{
			continue;
		}
		const auto& block = blocks[index];
		const auto& record = block.GetLndBlock();
		if (!record)
		{
			continue;
		}
		const auto& lod = states[index].lod;
		auto& kept = _landLodKept[&block];
		// (made again above when out of date; else, with the verify on, made again here and compared)
		if (rebuiltAt[index] == 0 && verifyNow)
		{
			graphics::land_lod::BuildVertices({.block = &block, .lod = lod, .shared = nullptr, .into = &vertices}, lines,
			                                  island);
			if (vertices.size() != kept.vertices.size() ||
			    std::memcmp(vertices.data(), kept.vertices.data(), vertices.size() * sizeof(LandVertex)) != 0)
			{
				SPDLOG_LOGGER_WARN(spdlog::get("graphics"), "Land LOD verify: block {} kept {} vertices, made again {}, differ",
				                   index, kept.vertices.size(), vertices.size());
			}
		}
		const auto& made = kept.vertices;
		const auto count = static_cast<uint32_t>(made.size());
		if (count == 0)
		{
			continue;
		}
		// its own dynamic buffer, written again only when its vertices change (bgfx keeps a buffer it still draws until
		// its frame is done, so one destroyed or rewritten here is safe for the render thread)
		if (!kept.bufferCurrent && (kept.buffer.IsValid() || _landLodBuffers < _landLodBufferCap))
		{
			timed(Profiler::Stage::LandLodUpload, [&] {
				const auto bytes = static_cast<uint32_t>(sizeof(LandVertex) * count);
				if (kept.buffer.IsValid() && kept.bufferVertices == count)
				{
					bgfx::update(kept.buffer.Get(), 0, bgfx::copy(made.data(), bytes));
				}
				else
				{
					if (!kept.buffer.IsValid())
					{
						++_landLodBuffers;
						_landLodBuffersPeak = std::max(_landLodBuffersPeak, _landLodBuffers);
					}
					kept.buffer.Reset(bgfx::createDynamicVertexBuffer(bgfx::copy(made.data(), bytes), layout));
					kept.bufferVertices = count;
				}
				kept.bufferCurrent = kept.buffer.IsValid();
			});
		}
		if (kept.bufferCurrent)
		{
			_frameLandLod.insert_or_assign(&block, FrameLandLod {.kept = kept.buffer.Get(), .count = count});
			continue;
		}
		// past the buffers' cap: copied for this frame, as before
		if (bgfx::getAvailTransientVertexBuffer(count, layout) < count)
		{
			// (openblack guard) a full transient buffer leaves the block on its full mesh
			continue;
		}
		FrameLandLod frame {.count = count};
		timed(Profiler::Stage::LandLodUpload, [&] {
			bgfx::allocTransientVertexBuffer(&frame.copy, count, layout);
			std::memcpy(frame.copy.data, made.data(), sizeof(LandVertex) * count);
		});
		_frameLandLod.insert_or_assign(&block, frame);
	}
}

void Renderer::BindLandBlock(RenderPass viewId, const LandBlock& block) const
{
	// the mirrored land draws every block as the land does (the same block preparation and draw), with the same
	// triangles
	if (viewId == RenderPass::Main || viewId == RenderPass::Reflection)
	{
		if (const auto found = _frameLandLod.find(&block); found != _frameLandLod.end())
		{
			const auto& vertexBuffer = block.GetMesh().GetVertexBuffer();
			if (bgfx::isValid(found->second.kept))
			{
				bgfx::setVertexBuffer(0, found->second.kept, 0, found->second.count, toBgfx(vertexBuffer.GetLayoutHandle()));
			}
			else
			{
				bgfx::setVertexBuffer(0, &found->second.copy, 0, found->second.count, toBgfx(vertexBuffer.GetLayoutHandle()));
			}
			return;
		}
	}
	block.GetMesh().GetVertexBuffer().Bind();
}
