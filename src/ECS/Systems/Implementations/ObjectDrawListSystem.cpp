/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ObjectDrawListSystem.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <map>

#include <glm/common.hpp>
#include <spdlog/spdlog.h>

#include "Common/EventManager.h"
#include "ECS/DrawList/LandClip.h"
#include "ECS/Events/DrawListEvents.h"
#include "Graphics/Haze.h"
#include "Locator.h"
#include "Profiler.h"

using namespace openblack::ecs;
using namespace openblack::ecs::systems;

ObjectDrawListSystem::ObjectDrawListSystem(openblack::EventManager* eventManager)
    : _alive(std::make_shared<char>())
{
	if (eventManager != nullptr)
	{
		eventManager->AddHandler<events::DrawListRebuildRequested>(
		    [this, alive = std::weak_ptr<char>(_alive)](const events::DrawListRebuildRequested& event) {
			    if (!alive.expired())
			    {
				    OnRebuildRequested(event.count);
			    }
		    });
	}
}

void ObjectDrawListSystem::OnRebuildRequested(uint8_t count)
{
	_rebuild.count = count;
}

void ObjectDrawListSystem::OnClearMap()
{
	_list.entries.clear();
	_list.active.clear();
	_blocks.clear();
	std::ranges::fill(_drawnBlocks, uint8_t {0});
}

void ObjectDrawListSystem::MakeGroups(std::span<const systems::DrawListBlock> blocks, bool landRef)
{
	// each group of 4 x 4 blocks on the block grid, in the order its first block comes in the land's order
	std::map<std::pair<int32_t, int32_t>, size_t> groupOf;
	_groupBoxes.clear();
	_groupMembers.clear();
	for (size_t i = 0; i < blocks.size(); ++i)
	{
		const auto& block = blocks[i];
		const std::pair key {block.coords.x / draw_list::k_GroupSide, block.coords.y / draw_list::k_GroupSide};
		const auto corners = graphics::haze::BlockCorners(block.mapPos, static_cast<float>(block.highestAltitude), landRef);
		auto [it, made] = groupOf.try_emplace(key, _groupBoxes.size());
		if (made)
		{
			_groupBoxes.push_back({.min = corners[0], .max = corners[0]});
			_groupMembers.emplace_back();
		}
		auto& box = _groupBoxes[it->second];
		for (const auto& corner : corners)
		{
			box.min = glm::min(box.min, corner);
			box.max = glm::max(box.max, corner);
		}
		_groupMembers[it->second].push_back(static_cast<uint32_t>(i));
	}
}

void ObjectDrawListSystem::Update(const DrawListFrame& frame, const DrawListInputs& inputs, const draw_list::Consumer& consumer)
{
	// the land pass's triangles answer for this Update alone (LandPassMesh)
	_blockMeshes.NewPass();
	if (inputs.objects == nullptr)
	{
		std::fputs("ObjectDrawListSystem::Update: no object probe in the inputs\n", stderr);
		std::abort();
	}
	auto& objects = *inputs.objects;
	// A land's blocks start from their states at its load, and the land's creation places the level-of-detail lines
	if (_blocks.size() != inputs.blocks.size() || _blocksASide != inputs.blocksASide)
	{
		_blocks.clear();
		_blockCoords.clear();
		_blocksASide = std::max(inputs.blocksASide, 0);
		_blockLookup.assign(static_cast<size_t>(_blocksASide) * static_cast<size_t>(_blocksASide), 0);
		for (size_t i = 0; i < inputs.blocks.size(); ++i)
		{
			const auto& block = inputs.blocks[i];
			_blocks.push_back(block.initial);
			_blockCoords.push_back(block.coords);
			if (block.coords.x >= 0 && block.coords.x < _blocksASide && block.coords.y >= 0 && block.coords.y < _blocksASide)
			{
				_blockLookup[(static_cast<size_t>(block.coords.x) * static_cast<size_t>(_blocksASide)) +
				             static_cast<size_t>(block.coords.y)] = static_cast<uint16_t>(i + 1);
			}
		}
		_lodLines = draw_list::LodLinesAtLandCreation(_lodLines, inputs.detailIndex);
		_blockMeshes.Clear();
		_textureLine = draw_list::TextureLineAtLandCreation(_textureLine, inputs.detailIndex, draw_list::k_TexturePoolCount);
	}

	// The lines follow the camera, once a frame before any block is culled
	_lodLines = draw_list::RebuildLodLines(_lodLines, frame.camera.eye, frame.camera.viewDirection);
	_textureLine = draw_list::RebuildTextureLine(_textureLine, frame.camera.eye, frame.camera.viewDirection);
	// (frame stats) each of the whole walks over the land's blocks timed, nothing timed with no profiler
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	const auto timed = [profiler](Profiler::Stage stage, const auto& work) {
		if (profiler == nullptr)
		{
			work();
			return;
		}
		const auto section = profiler->BeginScoped(stage);
		work();
	};
	_slotOfBlock.resize(inputs.blocks.size());
	timed(Profiler::Stage::DrawListBlockStates, [&] {
		for (size_t i = 0; i < inputs.blocks.size(); ++i)
		{
			_slotOfBlock[i] = inputs.blocks[i].slot;
		}
		// the blocks culled a group of 4 x 4 at a time where the group's box decides for all its blocks (out of view, or
		// wholly in it), each other block by its own corners: every block's state the one NextBlockState gives it
		if (!_groupsMade || _groupsLand != inputs.blocks.data() || _groupsSize != inputs.blocks.size() ||
		    _groupsVersion != inputs.blocksVersion || _groupsLandRef != frame.camera.landReflection)
		{
			MakeGroups(inputs.blocks, frame.camera.landReflection);
			_groupsLand = inputs.blocks.data();
			_groupsSize = inputs.blocks.size();
			_groupsVersion = inputs.blocksVersion;
			_groupsLandRef = frame.camera.landReflection;
			_groupsMade = true;
		}
		static const bool k_Verify = [] {
			const char* value = std::getenv("OPENBLACK_BLOCK_CULL_VERIFY");
			return value != nullptr && value[0] == '1';
		}();
		if (k_Verify)
		{
			_cullVerifyPrevious = _blocks;
		}
		uint64_t outside = 0;
		uint64_t inside = 0;
		uint64_t mixed = 0;
		uint64_t tested = 0;
		for (size_t group = 0; group < _groupBoxes.size(); ++group)
		{
			const auto verdict = draw_list::CullGroup(_groupBoxes[group], frame.camera.worldToClipping, frame.camera.nearW);
			outside += verdict == draw_list::GroupCull::Outside ? 1 : 0;
			inside += verdict == draw_list::GroupCull::Inside ? 1 : 0;
			mixed += verdict == draw_list::GroupCull::Mixed ? 1 : 0;
			for (const auto i : _groupMembers[group])
			{
				const auto& block = inputs.blocks[i];
				if (verdict == draw_list::GroupCull::Mixed)
				{
					_blocks[i] =
					    draw_list::NextBlockState(_blocks[i], block.mapPos, block.highestAltitude, frame.camera, _lodLines);
					++tested;
					continue;
				}
				const draw_list::BlockCull cull {.visible = verdict == draw_list::GroupCull::Inside, .partlyOutside = false};
				_blocks[i] =
				    draw_list::StateAfterCull(_blocks[i], cull, block.mapPos, block.highestAltitude, frame.camera, _lodLines);
			}
		}
		if (profiler != nullptr)
		{
			profiler->CountBlockCull(inputs.blocks.size(), outside, inside, mixed, tested);
		}
		// (debug) every block culled again by its own corners, each state compared byte for byte
		if (k_Verify)
		{
			for (size_t i = 0; i < inputs.blocks.size(); ++i)
			{
				const auto& block = inputs.blocks[i];
				const auto own = draw_list::NextBlockState(_cullVerifyPrevious[i], block.mapPos, block.highestAltitude,
				                                           frame.camera, _lodLines);
				const auto& kept = _blocks[i];
				const bool same = std::memcmp(&own.distance, &kept.distance, sizeof(float)) == 0 &&
				                  own.visibility == kept.visibility && own.partlyOutside == kept.partlyOutside &&
				                  own.lod.meshLod == kept.lod.meshLod && own.lod.meshBlending == kept.lod.meshBlending &&
				                  own.lod.meshLodType == kept.lod.meshLodType;
				if (!same && _cullVerifyLogged < 20)
				{
					++_cullVerifyLogged;
					SPDLOG_LOGGER_WARN(spdlog::get("graphics"),
					                   "Block cull verify: block {} ({}, {}) differs from its own cull", i, block.coords.x,
					                   block.coords.y);
				}
			}
		}
	});
	timed(Profiler::Stage::DrawListSeams, [&] {
		draw_list::DrawnBlocksInto(_blocks, _blockCoords, _blocksASide, _drawnBlocks, _drawnSlots);
		draw_list::MarkSeams(_blocks, _blockCoords, _blockLookup, _blocksASide);
	});
	timed(Profiler::Stage::DrawListSort, [&] { draw_list::SortVisible(_blocks, _visible); });

	// The land pass: each visible block's land clip. A block whose result is not the one it had the last frame it was
	// visible raises the land flag. A block without its cells, or with no answer, is left as it is
	_landFlag = false;
	for (const uint16_t index : _visible)
	{
		const auto& block = inputs.blocks[index];
		if (block.cells.size() != draw_list::k_BlockCells)
		{
			continue;
		}
		auto& state = _blocks[index];
		// (BlockTriangles' made again only when the block's cells, place, level of detail or blend line changed)
		if (!frame.camera.maxScreen.has_value())
		{
			continue;
		}
		const auto& mesh =
		    _blockMeshes.Of(index, block.cells.first<draw_list::k_BlockCells>(), block.mapPos, state.lod, _lodLines);
		const auto keeps =
		    mesh.has_value() ? _blockMeshes.KeepsFront(index, block.mapPos, frame.camera, state.partlyOutside) : std::nullopt;
		if (keeps.has_value() && draw_list::TakeLandClipResult(state, *keeps))
		{
			_landFlag = true;
		}
	}
	// The blocks whose texture the land's draw asks for, nearest first: the visible ones with a land triangle left
	// whose texture shows, at its own level or under its tile (a block beyond the line shows its tile only and is never
	// asked for)
	_textureRequests.clear();
	for (const uint16_t index : _visible)
	{
		const auto& state = _blocks[index];
		if ((state.visibility & draw_list::k_InViewBit) != 0 &&
		    draw_list::BlockTextureLevel(inputs.blocks[index].mapPos, _textureLine, false) != draw_list::TextureLevel::TileOnly)
		{
			_textureRequests.push_back(index);
		}
	}

	if (draw_list::RebuildDue(_rebuild, inputs.turn, _landFlag))
	{
		// (openblack engine, the profile only) which triggers rebuilt it: the ordered draws' order changes only here
		if (profiler != nullptr)
		{
			profiler->CountListRebuild(_rebuild.count != 0, inputs.turn > _rebuild.lastTurn + draw_list::k_RebuildTurns,
			                           _landFlag);
		}
		draw_list::StartRebuild(_rebuild, inputs.turn);
		std::span<const entt::entity> global;
		if (inputs.blockArrays != nullptr)
		{
			// as many slots as the map's block table has (32 x 32 for the original's)
			_slots.resize(inputs.blockArrays->blocks.size());
			for (size_t slot = 0; slot < _slots.size(); ++slot)
			{
				_slots[slot] = inputs.blockArrays->blocks[slot].Objects();
			}
			global = inputs.blockArrays->global.Objects();
		}
		else
		{
			std::ranges::fill(_slots, std::span<const entt::entity> {});
		}
		draw_list::Collect(_visible, _blocks, {.slotOfBlock = _slotOfBlock, .slots = _slots}, global, objects,
		                   draw_list::k_VanishObjectDistance, _list);
	}

	// Each Draw the pass calls is recorded before it runs
	_drawn.clear();
	_onScreen.clear();
	_ranThisFrame = true;
	const draw_list::Consumer recorded = [this, &consumer](entt::entity object) {
		_drawn.push_back(object);
		const auto onScreen = consumer(object);
		// the on-screen flag is set before every Draw, so one with no ported Draw keeps it
		if (onScreen.value_or(true))
		{
			_onScreen.push_back(object);
		}
		return onScreen;
	};
	_lastPassFull = draw_list::TakeFullPass(_rebuild, frame.camera.eye, frame.camera.focus);
	if (_lastPassFull)
	{
		draw_list::FullPass(_list, objects, recorded);
	}
	else
	{
		draw_list::StillPass(_list, objects, recorded);
	}
}

size_t ObjectDrawListSystem::Count() const
{
	return _list.entries.size();
}

uint8_t ObjectDrawListSystem::RebuildCount() const
{
	return _rebuild.count;
}

uint32_t ObjectDrawListSystem::RebuildTurn() const
{
	return _rebuild.lastTurn;
}

bool ObjectDrawListSystem::LastPassFull() const
{
	return _lastPassFull;
}

bool ObjectDrawListSystem::LandFlag() const
{
	return _landFlag;
}

std::span<const uint16_t> ObjectDrawListSystem::VisibleBlocks() const
{
	return _visible;
}

std::span<const uint8_t> ObjectDrawListSystem::DrawnBlocks() const
{
	return _drawnBlocks;
}

std::span<const entt::entity> ObjectDrawListSystem::Entries() const
{
	return _list.entries;
}

draw_list::Active ObjectDrawListSystem::ActiveAt(size_t index) const
{
	return index < _list.active.size() ? _list.active[index] : draw_list::Active::No;
}

std::span<const entt::entity> ObjectDrawListSystem::DrawnThisFrame() const
{
	return _drawn;
}

std::span<const entt::entity> ObjectDrawListSystem::OnScreenThisFrame() const
{
	return _onScreen;
}

std::optional<draw_list::Active> ObjectDrawListSystem::ActiveOf(entt::entity object) const
{
	if (object == entt::null)
	{
		return std::nullopt;
	}
	const auto found = std::find(_list.entries.begin(), _list.entries.end(), object);
	if (found == _list.entries.end())
	{
		return std::nullopt;
	}
	return ActiveAt(static_cast<size_t>(found - _list.entries.begin()));
}
