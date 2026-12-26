/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "RenderingSystemCommon.h"

#include <cassert>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>

#include <bgfx/bgfx.h>
#include <fmt/format.h>
#include <glm/gtx/transform.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DMesh.h"
#include "ECS/Components/DrawPosition.h"
#include "ECS/Components/Footpath.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/Stream.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Transform.h"
#include "ECS/LayoutMarks.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DrawUpdate.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "Graphics/DebugLines.h"
#include "Graphics/GraphicsHandleBgfx.h"
#include "Graphics/ScaffoldGhosts.h"
#include "Graphics/ShaderManager.h"
#include "Locator.h"
#include "Profiler.h"
#include "RenderingSystemVerify.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;

namespace
{
/// One instance as the buffer holds it: the model matrix, then its colours
constexpr uint32_t k_InstanceStride = sizeof(glm::mat4) + sizeof(glm::vec4);

/// The end of the last instance range a build wrote: the profile's rows, and the end of the upload without the debug
/// bounding boxes (in the lists' second half, left out here)
uint64_t UsedRows(const RenderContext& context)
{
	uint64_t end = 0;
	for (const auto* descs : {&context.instancedDrawDescs, &context.translucentDrawDescs, &context.sortedOpaqueDrawDescs,
	                          &context.cutAtomDrawDescs, &context.particleAtomDrawDescs})
	{
		for (const auto& [meshId, desc] : *descs)
		{
			end = std::max<uint64_t>(end, static_cast<uint64_t>(desc.offset) + desc.count);
		}
	}
	return end;
}
} // namespace

RenderContext::RenderContext()
    : instanceUniformBuffer(BGFX_INVALID_HANDLE)
{
}
RenderContext::~RenderContext()
{
	if (bgfx::isValid(toBgfx(instanceUniformBuffer)))
	{
		bgfx::destroy(toBgfx(instanceUniformBuffer));
		bgfx::frame();
		bgfx::frame();
	}
}

RenderingSystemCommon::~RenderingSystemCommon() = default;

void RenderingSystemCommon::ResizeInstances(uint32_t capacity)
{
	if (bgfx::isValid(toBgfx(_renderContext.instanceUniformBuffer)))
	{
		bgfx::destroy(toBgfx(_renderContext.instanceUniformBuffer));
	}
	// i_data0..i_data3 the model matrix's columns, i_data4 the colours (bgfx maps i_data k to TEXCOORD 7 - k)
	bgfx::VertexLayout layout;
	layout.begin()
	    .add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord6, 4, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord5, 4, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord4, 4, bgfx::AttribType::Float)
	    .add(bgfx::Attrib::TexCoord3, 4, bgfx::AttribType::Float)
	    .end();
	_renderContext.instanceUniformBuffer = graphics::fromBgfx(bgfx::createDynamicVertexBuffer(capacity, layout));
	// a new buffer: what it holds is not known
	_uploadMirror.Forget();
	_uploadRows.clear();
	_renderContext.instanceUniforms.resize(capacity);
	_renderContext.instanceColours.assign(capacity, glm::vec4(0.0f));
}

void RenderingSystemCommon::UploadInstances()
{
	// Only the rows a draw reads: every draw takes its instances from the draw lists' ranges, and the debug boxes
	// (when shown) draw the whole second half of the lists, so with them the whole capacity is uploaded. The rows
	// after that end keep what the buffer held before, which no draw reads
	const auto capacity = static_cast<uint32_t>(_renderContext.instanceUniforms.size());
	const auto count =
	    _boundingBoxRows ? capacity : static_cast<uint32_t>(std::min<uint64_t>(UsedRows(_renderContext), capacity));
	_uploadedRows = count;
	if (count == 0)
	{
		_tested.Drop();
		return;
	}
	auto upload = Locator::profiler::value().BeginScoped(Profiler::Stage::DrawUpload);
	// The hand is drawn from its bones as finished in the world (the hand's matrix already in them), so its rows go to
	// the GPU with the identity in place of the hand's matrix, the columns' w (the row's other data) kept. The rows
	// themselves keep the hand's matrix for the culling, the sorting and the shadows
	uint32_t handFirst = 0;
	uint32_t handEnd = 0;
	if (Locator::handSystem::has_value() && Locator::handSystem::value().GetWorldBoneMatrices() != nullptr)
	{
		if (const auto hand = _renderContext.instancedDrawDescs.find(ecs::components::Hand::k_MeshId);
		    hand != _renderContext.instancedDrawDescs.end())
		{
			handFirst = hand->second.offset;
			handEnd = hand->second.offset + hand->second.count;
		}
	}
	if (ClearsRowColoursItself())
	{
		UploadChangedRows(count, handFirst, handEnd);
		return;
	}
	// the rows into a buffer bgfx is done with, or one of bgfx's own when all three are still in use
	const auto bytes = static_cast<size_t>(count) * k_InstanceStride;
	const auto spare = std::ranges::find_if(
	    _uploadBuffers, [](const UploadBuffer& buffer) { return !buffer.busy.load(std::memory_order_acquire); });
	const bgfx::Memory* allocated = nullptr;
	uint8_t* out = nullptr;
	if (spare != _uploadBuffers.end())
	{
		spare->bytes.resize(bytes);
		out = spare->bytes.data();
	}
	else
	{
		allocated = bgfx::alloc(static_cast<uint32_t>(bytes));
		out = allocated->data;
	}
	for (uint32_t i = 0; i < count; ++i)
	{
		glm::mat4 row = _renderContext.instanceUniforms[i];
		if (i >= handFirst && i < handEnd)
		{
			const glm::vec3 w {row[0].w, row[1].w, row[2].w};
			row = glm::mat4(1.0f);
			row[0].w = w.x;
			row[1].w = w.y;
			row[2].w = w.z;
		}
		std::memcpy(out + i * k_InstanceStride, &row, sizeof(glm::mat4));
		std::memcpy(out + i * k_InstanceStride + sizeof(glm::mat4), &_renderContext.instanceColours[i], sizeof(glm::vec4));
	}
	const bgfx::Memory* memory = allocated;
	if (spare != _uploadBuffers.end())
	{
		// busy until bgfx has read it, which it says from its render thread
		spare->busy.store(true, std::memory_order_release);
		memory = bgfx::makeRef(
		    out, static_cast<uint32_t>(bytes),
		    [](void* /*data*/, void* buffer) {
			    static_cast<UploadBuffer*>(buffer)->busy.store(false, std::memory_order_release);
		    },
		    &*spare);
	}
	bgfx::update(toBgfx(_renderContext.instanceUniformBuffer), 0, memory);
	Locator::profiler::value().CountUploadUpdates(1);
}

void RenderingSystemCommon::UploadChangedRows(uint32_t count, uint32_t handFirst, uint32_t handEnd)
{
	static_assert(sizeof(UploadRow) == k_InstanceStride, "a row as the GPU buffer takes it");
	// the rows the last write may have changed, the hand's always (its upload takes the identity in place of its
	// matrix); every row when the write gave none or the rows' count moved
	// (the rows kept to the lists' capacity, so a count that moves with the atoms does not test every row)
	// (given for this layout only: upload_tested)
	auto tested = _tested.Take(_layoutVersion, count);
	if (const auto capacity = _renderContext.instanceUniforms.size(); _uploadRows.size() != capacity)
	{
		_uploadRows.resize(capacity);
		tested = {{.first = 0, .count = count}};
	}
	if (handEnd > handFirst)
	{
		tested.push_back({.first = handFirst, .count = handEnd - handFirst});
	}
	// the tested runs in order and apart (ChangedRuns' contract)
	std::ranges::sort(tested, {}, &graphics::instance_upload::Run::first);
	const bool fresh = tested.size() == 1 && tested.front().first == 0 && tested.front().count >= count;
	std::vector<graphics::instance_upload::Run> runs;
	for (const auto& run : tested)
	{
		const auto first = std::min(run.first, count);
		const auto end = std::min(run.first + run.count, count);
		if (end <= first)
		{
			continue;
		}
		if (!runs.empty() && first <= runs.back().first + runs.back().count)
		{
			runs.back().count = std::max(runs.back().first + runs.back().count, end) - runs.back().first;
		}
		else
		{
			runs.push_back({.first = first, .count = end - first});
		}
	}
	for (const auto& run : runs)
	{
		for (uint32_t i = run.first; i < run.first + run.count; ++i)
		{
			glm::mat4 row = _renderContext.instanceUniforms[i];
			if (i >= handFirst && i < handEnd)
			{
				const glm::vec3 w {row[0].w, row[1].w, row[2].w};
				row = glm::mat4(1.0f);
				row[0].w = w.x;
				row[1].w = w.y;
				row[2].w = w.z;
			}
			_uploadRows[i] = {.matrix = row, .colours = _renderContext.instanceColours[i]};
		}
	}
	// (debug, OPENBLACK_UPLOAD_VERIFY=1, or with the rows' incremental verify) every row outside the tested runs made as
	// the upload would make it and compared with what the buffer holds of it (the staging rows, which keep the last
	// upload's): a row changed there was written by a path that did not say so (the layout's version, NewLayout), and
	// would stay stale on the GPU
	static const bool k_UploadVerify = [] {
		const auto on = [](const char* name) {
			const char* value = std::getenv(name);
			return value != nullptr && value[0] == '1';
		};
		return on("OPENBLACK_UPLOAD_VERIFY") || on("OPENBLACK_ROWS_INCREMENTAL_VERIFY");
	}();
	if (k_UploadVerify && !fresh && _uploadMissesLogged < 20)
	{
		size_t next = 0;
		for (uint32_t i = 0; i < count && _uploadMissesLogged < 20; ++i)
		{
			while (next < runs.size() && runs[next].first + runs[next].count <= i)
			{
				++next;
			}
			if (next < runs.size() && i >= runs[next].first)
			{
				continue;
			}
			const UploadRow now {.matrix = _renderContext.instanceUniforms[i], .colours = _renderContext.instanceColours[i]};
			if (std::memcmp(&now, &_uploadRows[i], sizeof(UploadRow)) != 0)
			{
				++_uploadMissesLogged;
				SPDLOG_LOGGER_WARN(spdlog::get("graphics"),
				                   "Upload verify: row {} changed outside the tested runs ({} runs, {} rows), not sent", i,
				                   runs.size(), count);
			}
		}
	}
	const auto changed = _uploadMirror.Take(std::span<const UploadRow>(_uploadRows), runs);
	uint32_t uploaded = 0;
	for (const auto& run : changed)
	{
		// copied, never referenced: bgfx's render thread reads the update while the next frame writes these rows
		bgfx::update(toBgfx(_renderContext.instanceUniformBuffer), run.first,
		             bgfx::copy(_uploadRows.data() + run.first, static_cast<uint32_t>(run.count * sizeof(UploadRow))));
		uploaded += run.count;
	}
	_uploadedRows = uploaded;
	// (the runs joined under a gap of 64 rows and at most 16, else one from the first change to the last:
	// graphics::instance_upload's own caps)
	Locator::profiler::value().CountUploadUpdates(changed.size());
}

void RenderingSystemCommon::SetDirty()
{
	_renderContext.dirty = true;
	_renderContext.dirtyAll = true;
}

void RenderingSystemCommon::SetDrawDirty()
{
	_renderContext.dirty = true;
}

void RenderingSystemCommon::SetDirty(entt::entity entity)
{
	assert(std::this_thread::get_id() == _markThread && "a row marked off the game's thread");
	_renderContext.dirty = true;
	if (_renderContext.dirtyAll)
	{
		return;
	}
	// each entity listed once, by its index's mark
	const auto index = static_cast<size_t>(entt::to_entity(entity));
	if (index >= _named.size())
	{
		_named.resize(index + 1, 0);
	}
	if (_named[index] == 0)
	{
		_named[index] = 1;
		_renderContext.dirtyEntities.push_back(entity);
	}
}

void RenderingSystemCommon::SetLayoutDirty()
{
	_renderContext.layoutDirty = true;
	_layoutUnnamed = true;
}

void RenderingSystemCommon::SetLayoutDirtyFor(entt::entity subject)
{
	_renderContext.layoutDirty = true;
	_layoutSubjects.push_back(subject);
}

void RenderingSystemCommon::EntityMade(entt::entity entity)
{
	_madeSinceWrite.push_back(entity);
	_madeSinceWriteSet.insert(entity);
}

void RenderingSystemCommon::CountRowChanges()
{
	// each entity row against the same entity's row last written, a 16-byte column at a time (the matrix's four
	// columns, then the colours'), and whether its entity moves as it is drawn (a DrawPosition)
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* moving = registry.StorageIfAny<components::DrawPosition>();
	uint64_t changed = 0;
	uint64_t movers = 0;
	uint64_t moversChanged = 0;
	std::array<uint64_t, 5> columns {};
	std::unordered_map<uint64_t, std::array<glm::vec4, 5>> now;
	now.reserve(_renderContext.entityRows.size());
	std::unordered_map<entt::entity, uint32_t> seen;
	for (const auto& row : _renderContext.entityRows)
	{
		// the entity and which of its rows this is, in the walk's order
		const auto key = static_cast<uint64_t>(entt::to_integral(row.entity)) | static_cast<uint64_t>(seen[row.entity]++)
		                                                                            << 32u;
		if (row.index >= _renderContext.instanceUniforms.size() || row.index >= _renderContext.instanceColours.size())
		{
			continue;
		}
		const auto& matrix = _renderContext.instanceUniforms[row.index];
		const std::array<glm::vec4, 5> bytes {matrix[0], matrix[1], matrix[2], matrix[3],
		                                      _renderContext.instanceColours[row.index]};
		const bool mover = moving != nullptr && moving->contains(row.entity);
		movers += mover ? 1 : 0;
		bool any = false;
		if (const auto last = _lastRows.find(key); last != _lastRows.end())
		{
			for (size_t column = 0; column < bytes.size(); ++column)
			{
				if (std::memcmp(&bytes.at(column), &last->second.at(column), sizeof(glm::vec4)) != 0)
				{
					++columns.at(column);
					any = true;
				}
			}
		}
		else
		{
			any = true;
			for (auto& column : columns)
			{
				++column;
			}
		}
		changed += any ? 1 : 0;
		moversChanged += any && mover ? 1 : 0;
		now.insert_or_assign(key, bytes);
	}
	_lastRows = std::move(now);
	Locator::profiler::value().CountRowChanges(_renderContext.entityRows.size(), changed, movers, moversChanged, columns);
}

void RenderingSystemCommon::PrepareDraw(bool drawBoundingBox, bool drawFootpaths, bool drawStreams)
{
	const auto& registry = Locator::entitiesRegistry::value();
	// the clocks the frame's draws read, moved once a frame whether or not the draw lists are made again
	graphics::scaffold_ghosts::AdvancePreviewPulse();
	// a layout changed only by entities made and destroyed again since the last PrepareDraw (a stand-in walked for a
	// footpath's trial and gone): every storage and the walk are as they were, so the rows are kept as they are
	if (_renderContext.layoutDirty &&
	    ecs::layout_marks::OnlyGoneNewcomers(_layoutSubjects, _madeSinceWrite, _layoutUnnamed,
	                                         [&registry](entt::entity entity) { return registry.Valid(entity); }))
	{
		_renderContext.layoutDirty = false;
	}

	const bool optionsChanged = _renderContext.hasBoundingBoxes != drawBoundingBox ||
	                            (_renderContext.footpaths != nullptr) != drawFootpaths ||
	                            (_renderContext.streams != nullptr) != drawStreams;
	const auto update = ChooseDrawUpdate(_renderContext.dirty || _renderContext.layoutDirty, _renderContext.layoutDirty,
	                                     optionsChanged, drawBoundingBox);
	if (update != DrawUpdate::None)
	{
		// (openblack engine) the profile's "Draw Descs" / "Draw Uniforms": how long, and how often (ran N x), the
		// draw lists are made and the instances written
		auto& profiler = Locator::profiler::value();
		_boundingBoxRows = drawBoundingBox;
		BeginPrepareDraw();
		// While only what the drawn entities look like changed, the instances are written again into the ranges they
		// have; a refill that finds the draw lists no longer fit (an entity in another range, a count changed) makes
		// them again
		bool refilled = false;
		if (update == DrawUpdate::Refill)
		{
			if (!ClearsRowColoursItself())
			{
				std::fill(_renderContext.instanceColours.begin(), _renderContext.instanceColours.end(), glm::vec4(0.0f));
			}
			auto uniforms = profiler.BeginScoped(Profiler::Stage::DrawUniforms);
			refilled = RefillKeepingDescs();
		}
		if (!refilled)
		{
			{
				auto descs = profiler.BeginScoped(Profiler::Stage::DrawDescs);
				PrepareDrawDescs(drawBoundingBox);
			}
			std::fill(_renderContext.instanceColours.begin(), _renderContext.instanceColours.end(), glm::vec4(0.0f));
			{
				auto uniforms = profiler.BeginScoped(Profiler::Stage::DrawUniforms);
				PrepareDrawUploadUniforms(drawBoundingBox);
			}
		}
		// OPENBLACK_INSTANCE_VERIFY=1: the same build once more into the context, compared byte by byte with the
		// first, which is put back and uploaded again (RenderingSystemVerify.h); the stage times are not the plain ones
		if (instance_verify::Enabled())
		{
			// the check's build writes every entry through the map, and the map it puts back is a copy; it finds every
			// row's classes anew. The walk's own state it changes is put back after it (the context's lists are put
			// back by the check itself)
			auto walkState = KeepWalkState();
			ForgetInstanceEntries();
			SetRowClassesStale();
			instance_verify::Check(_renderContext, [this, drawBoundingBox]() {
				_verifyWrite = true;
				PrepareDrawDescs(drawBoundingBox);
				std::fill(_renderContext.instanceColours.begin(), _renderContext.instanceColours.end(), glm::vec4(0.0f));
				PrepareDrawUploadUniforms(drawBoundingBox);
				_verifyWrite = false;
			});
			if (walkState != nullptr)
			{
				PutBackWalkState(*walkState);
			}
			ForgetInstanceEntries();
			UploadInstances();
		}
		// the profile's counters (Profiler::Counter): why, the rows, the bytes UploadInstances gave bgfx
		if (profiler.CountingRows())
		{
			const auto counting = profiler.BeginSummedScoped(Profiler::Stage::DrawRowsCounting);
			CountRowChanges();
		}
		if (profiler.Counting())
		{
			profiler.CountDirtySet(_renderContext.dirtyAll, _renderContext.dirtyEntities.size());
			const uint64_t bytes = static_cast<uint64_t>(_uploadedRows) * k_InstanceStride;
			if (refilled)
			{
				profiler.CountDrawRefill(UsedRows(_renderContext), bytes);
			}
			else
			{
				// the object made whose component was the first layout change, named as the rebuild found it
				if (const auto entity = profiler.LayoutEntityToName(); entity.has_value())
				{
					// one made and destroyed before the rebuild is named by its first change's caller
					auto name = registry.DescribeForProfile(static_cast<entt::entity>(*entity));
					if (name == "(gone)")
					{
						name = fmt::format("(gone; first change {})", profiler.LayoutChangeToName());
					}
					profiler.NameLayoutObject(std::move(name));
				}
				profiler.CountDrawRebuild(_renderContext.dirty || _renderContext.layoutDirty, UsedRows(_renderContext), bytes);
			}
		}

		_renderContext.boundingBox.reset();
		if (drawBoundingBox)
		{
			_renderContext.boundingBox = graphics::DebugLines::CreateBox(glm::vec4(1.0f, 0.0f, 0.0f, 0.5f));
		}

		_renderContext.footpaths.reset();
		if (drawFootpaths)
		{
			uint32_t nodeCount = 0;
			registry.Each<const Footpath>(
			    [&nodeCount](const Footpath& ent) { nodeCount += 2 * std::max(static_cast<int>(ent.nodes.size()) - 1, 0); });

			std::vector<graphics::DebugLines::Vertex> edges;
			edges.reserve(nodeCount);
			registry.Each<const Footpath>([&edges](const Footpath& ent) {
				const auto color = glm::vec4(0, 1, 0, 1);
				const auto offset = glm::vec3(0, 1, 0);
				for (int i = 0; i < static_cast<int>(ent.nodes.size()) - 1; ++i)
				{
					edges.push_back({glm::vec4(ent.nodes[i].position + offset, 1.0f), color});
					edges.push_back({glm::vec4(ent.nodes[i + 1].position + offset, 1.0f), color});
				}
			});
			if (!edges.empty())
			{
				_renderContext.footpaths =
				    graphics::DebugLines::CreateDebugLines(edges.data(), static_cast<uint32_t>(edges.size()));
			}
		}

		_renderContext.streams.reset();
		if (drawStreams)
		{
			uint32_t edgeCount = 0;
			registry.Each<const Stream>([&edgeCount](const Stream& ent) {
				edgeCount += static_cast<uint32_t>(ent.points.size() > 1 ? ent.points.size() - 1 : 0);
			});
			std::vector<graphics::DebugLines::Vertex> edges;
			edges.reserve(edgeCount * 2);
			registry.Each<const Stream>([&edges](const Stream& ent) {
				const auto color = glm::vec4(1, 0, 0, 1);
				for (size_t i = 0; i + 1 < ent.points.size(); ++i)
				{
					edges.push_back({glm::vec4(ent.points[i], 1.0f), color});
					edges.push_back({glm::vec4(ent.points[i + 1], 1.0f), color});
				}
			});

			if (!edges.empty())
			{
				_renderContext.streams =
				    graphics::DebugLines::CreateDebugLines(edges.data(), static_cast<uint32_t>(edges.size()));
			}
		}

		_renderContext.dirty = false;
		_renderContext.layoutDirty = false;
		for (const auto entity : _renderContext.dirtyEntities)
		{
			_named[static_cast<size_t>(entt::to_entity(entity))] = 0;
		}
		_renderContext.dirtyEntities.clear();
		_renderContext.dirtyAll = false;
		_renderContext.hasBoundingBoxes = drawBoundingBox;
	}
	// (after the walk: an entity made from here on has no row in it)
	_layoutSubjects.clear();
	_layoutUnnamed = false;
	_madeSinceWrite.clear();
	_madeSinceWriteSet.clear();
}
