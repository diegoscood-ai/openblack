/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "BlockBake.h"

#include <algorithm>

#include "Common/WorkerPool.h"
#include "Common/WorkerPools.h"

namespace openblack::block_texture
{
namespace
{
constexpr float k_BlockSide = 160.0f;
} // namespace

BakeScratch::BakeScratch(int32_t size)
    : BakeScratch(size, nullptr)
{
}

BakeScratch::BakeScratch(int32_t size, std::unique_ptr<WorkerPool> pool)
    : size(size)
    , mask(static_cast<size_t>(size + 1) * static_cast<size_t>(size + 1), 0)
    , raster(size)
    , table(ShadowTable(false))
    , pool(std::move(pool))
{
}

BakeScratch::~BakeScratch() = default;

namespace
{
/// The texture shadows of a block's casting objects drawn on the pool's lanes, each into its lane's own mask, then
/// every lane's mask ORed into the block's. Each object's shadow is ORed into a mask, and its draw reads only its own
/// inputs and its lane's scratch, which it leaves as it found it: so the block's mask is the same in any order and
/// any split
void DrawTextureShadowsOnLanes(BakeScratch& scratch, glm::uvec2 block, std::span<const BakeObject* const> casters)
{
	const auto texels = static_cast<size_t>(scratch.size) * static_cast<size_t>(scratch.size);
	if (scratch.pool == nullptr)
	{
		scratch.pool = MakeWorkerPool();
	}
	auto& pool = *scratch.pool;
	const size_t laneCount = pool.GetLaneCount();
	if (scratch.lanes.size() != laneCount)
	{
		scratch.lanes.resize(laneCount);
	}
	for (auto& lane : scratch.lanes)
	{
		lane.used = false;
	}
	// a few runs of neighbouring objects a lane, so that the lanes end together
	const size_t runs = std::min(casters.size(), laneCount * 4);
	pool.ForEach(runs, [&](size_t run, size_t laneIndex) {
		auto& lane = scratch.lanes[laneIndex];
		if (!lane.used)
		{
			lane.mask.assign(texels, 0);
			lane.used = true;
		}
		const size_t first = run * casters.size() / runs;
		const size_t last = (run + 1) * casters.size() / runs;
		for (size_t i = first; i < last; ++i)
		{
			DrawTextureShadow(lane.mask, scratch.size, block, casters[i]->placement, casters[i]->alphaShadow, k_ShadowSun,
			                  lane.textureShadow);
		}
	});
	for (const auto& lane : scratch.lanes)
	{
		if (!lane.used)
		{
			continue;
		}
		for (size_t i = 0; i < texels; ++i)
		{
			scratch.mask[i] |= lane.mask[i];
		}
	}
}
} // namespace

void BakePrints(std::span<uint16_t> texels, glm::uvec2 block, glm::vec2 mapPosition, const BakeSources& sources,
                BakeScratch& scratch)
{
	const int32_t size = scratch.size;
	if (texels.size() < static_cast<size_t>(size) * static_cast<size_t>(size))
	{
		return;
	}
	if (scratch.lowResolution != sources.lowResolution)
	{
		scratch.table = ShadowTable(sources.lowResolution);
		scratch.lowResolution = sources.lowResolution;
	}
	scratch.raster.clipX = 4 * size;
	scratch.raster.clipY = 2 * size;
	const glm::vec2 origin {static_cast<float>(block.x) * k_BlockSide, static_cast<float>(block.y) * k_BlockSide};
	bool shadowed = false;
	// a block with many objects whose texture casts their shadow: those shadows on the worker pool's lanes, after the
	// other shadows (the mask is the OR of every object's shadow, the same in any order); else each in its turn below
	std::vector<const BakeObject*> textureCasters;
	if ((sources.layers & k_BakeShadows) != 0)
	{
		for (const auto& object : sources.objects)
		{
			if (object.castsShadow && object.shadowFromAlpha)
			{
				textureCasters.push_back(&object);
			}
		}
	}
	const bool onLanes = textureCasters.size() >= k_ParallelTextureShadows;
	for (const auto& object : sources.objects)
	{
		if (!object.castsShadow && !object.printsFootprint)
		{
			continue;
		}
		if (object.castsShadow && (sources.layers & k_BakeShadows) != 0)
		{
			if (!shadowed)
			{
				std::fill_n(scratch.mask.begin(), static_cast<size_t>(size) * static_cast<size_t>(size), uint8_t {0});
				shadowed = true;
			}
			if (object.shadowFromAlpha && !onLanes)
			{
				DrawTextureShadow(scratch.mask, size, block, object.placement, object.alphaShadow, k_ShadowSun,
				                  scratch.textureShadow);
			}
			for (const auto& part : object.shadowFromAlpha ? std::span<const ShadowPart> {} : object.shadow)
			{
				const auto ground = part.runs.empty()
				                        ? ProjectShadow(part.vertices, object.placement, object.placement[10])
				                        : ProjectSkinnedShadow(part.vertices, part.runs, part.bones, object.placement[10]);
				std::vector<glm::vec2> points;
				points.reserve(ground.size());
				for (const auto& point : ground)
				{
					points.push_back(ShadowMaskPoint(point, origin, size));
				}
				DrawShadowTriangles(scratch.raster, scratch.mask, size, points, part.triangles, part.doubleSided,
				                    object.temple);
			}
		}
		if (object.footprint.has_value() && (sources.layers & k_BakeFootprints) != 0)
		{
			PrintFootprint(texels, size, block, *object.footprint, object.placement, PrintMode::Colour);
		}
	}
	// the land's own footprints whose box meets the block's square (a box the comparisons can't order is left out by
	// the far sides' tests and kept by the near sides')
	const glm::vec2 far = mapPosition + k_BlockSide;
	for (const auto& print : (sources.layers & k_BakeLandPrints) != 0 ? sources.landPrints : std::span<const LandPrint> {})
	{
		if (mapPosition.x > print.box.z || !(far.x >= print.box.x) || mapPosition.y > print.box.w || !(far.y >= print.box.y))
		{
			continue;
		}
		PrintFootprint(texels, size, block, print.picture, print.placement, print.mode, print.strength);
	}
	if (sources.snow != nullptr && (sources.layers & k_BakeSnow) != 0)
	{
		PrintSnow(texels, size, block, *sources.snow);
	}
	if (onLanes)
	{
		DrawTextureShadowsOnLanes(scratch, block, textureCasters);
	}
	if (shadowed)
	{
		ApplyShadow(texels, std::span(scratch.mask).first(static_cast<size_t>(size) * static_cast<size_t>(size)),
		            scratch.table);
	}
}

} // namespace openblack::block_texture
