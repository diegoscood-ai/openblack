/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "RenderFrameSystem.h"

#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <utility>

#include <spdlog/spdlog.h>

#include "Common/WorkerPools.h"
#include "Locator.h"
#include "Profiler.h"

using namespace openblack;
using namespace openblack::ecs::systems;

namespace
{
/// (debug, OPENBLACK_LAND_LIGHT_VERIFY=1) the cells' passes checked against the whole land's
bool Verify()
{
	static const bool k_Verify = [] {
		const char* value = std::getenv("OPENBLACK_LAND_LIGHT_VERIFY");
		return value != nullptr && std::strcmp(value, "1") == 0;
	}();
	return k_Verify;
}
} // namespace

void RenderFrameSystem::SetLandCells(land_light::Cells cells)
{
	_cells = std::move(cells);
	++_cellsChanges;
	_restoreWhole = true;
	// the stamped marks kept from the last cells are another land's: made again whole
	_stampedWhole = true;
}

void RenderFrameSystem::RestoreLandCells()
{
	const int side = _cells.blocksASide;
	if (_restoreWhole || _cells.cells.size() != _cells.base.size() || _cells.undrawn.size() != _cells.base.size() ||
	    _written.Side() != side)
	{
		// a new layout: every cell, and every block put back
		_cells.cells = _cells.base;
		_cells.undrawn = _cells.base;
		_written.Reset(side);
		_restored.Reset(side);
		_restored.MarkAll();
		_restoreWhole = false;
	}
	else
	{
		// only the blocks written since the last time differ from the loaded cells
		land_light::RestoreBlocks(_cells, _written.Marked());
		std::swap(_restored, _written);
		_written.Clear();
	}
	_cells.drawn.clear();
	if (Verify() && (_cells.cells != _cells.base || _cells.undrawn != _cells.base))
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Land light verify: the cells put back differ from the loaded ones");
	}
}

void RenderFrameSystem::AddLandStamp(const land_light::Stamp& stamp)
{
	_stamps.push_back(stamp);
}

void RenderFrameSystem::ApplyLandStamps(std::span<const uint8_t> drawnBlocks, std::span<const uint16_t> drawnSlots)
{
	// the blocks whose copies of the cells take the stamps; the others' copies (undrawn) stay as they were
	_cells.drawn.assign(drawnBlocks.begin(), drawnBlocks.end());
	if (_stamps.empty())
	{
		return;
	}
	// (debug, OPENBLACK_LAND_LIGHT_VERIFY=1) every stamp applied to a copy as well, compared after
	const bool k_Verify = Verify();
	std::vector<uint32_t> whole;
	if (k_Verify)
	{
		whole = _cells.cells;
	}
	// (debug, OPENBLACK_PROFILE) the marks' and the stamps' times, and their counts a frame
	auto* profiler = Locator::profiler::has_value() ? &Locator::profiler::value() : nullptr;
	if (profiler != nullptr)
	{
		profiler->Begin(Profiler::Stage::PreLandStampsKept);
	}
	size_t walked = 0;
	const auto remarked =
	    land_light::StampedCellsKept(_cells, drawnBlocks, _stamped, _stampedBlocks, _stampedWhole, drawnSlots, &walked);
	if (profiler != nullptr)
	{
		profiler->End(Profiler::Stage::PreLandStampsKept);
		profiler->Begin(Profiler::Stage::PreLandStampsApply);
	}
	if (k_Verify)
	{
		std::vector<uint8_t> fresh;
		land_light::StampedCellsInto(_cells, drawnBlocks, fresh);
		if (fresh != _stamped)
		{
			SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Land light verify: the kept stamped marks differ from made afresh");
		}
	}
	// the stamps that may write a cell, in their order (a stamp over undrawn blocks only writes none,
	// land_light::StampMeetsDrawnBlocks), applied in bands of the cells' rows on the pool: each cell takes them in this
	// order, as one pass would
	_applied.clear();
	for (const auto& stamp : _stamps)
	{
		if (k_Verify)
		{
			land_light::ApplyStamp(stamp, _cells.firstCell, _cells.size, _stamped, whole, _cells.blocksASide * 16);
		}
		if (land_light::StampMeetsDrawnBlocks(stamp, _cells, drawnBlocks))
		{
			_applied.push_back(&stamp);
			// the blocks whose copies of its cells it may write, put back next frame
			if (const auto box = land_light::StampBox(stamp, _cells.firstCell, _cells.size, _cells.blocksASide * 16))
			{
				_written.MarkCells(box->first, box->second);
			}
		}
	}
	if (!_applied.empty() && _pool == nullptr)
	{
		_pool = MakeWorkerPool();
	}
	land_light::ApplyStampsInBands(_applied, _cells.firstCell, _cells.size, _stamped, _cells.cells, _pool.get(),
	                               _cells.blocksASide * 16);
	const size_t applied = _applied.size();
	if (profiler != nullptr)
	{
		profiler->End(Profiler::Stage::PreLandStampsApply);
		const auto drawn =
		    drawnBlocks.empty()
		        ? _cells.blocks.size()
		        : static_cast<size_t>(std::ranges::count_if(drawnBlocks, [](uint8_t block) { return block != 0; }));
		profiler->CountLandStamps(drawn, applied, _stamps.size() - applied, remarked, walked);
	}
	if (k_Verify && whole != _cells.cells)
	{
		SPDLOG_LOGGER_ERROR(spdlog::get("graphics"), "Land light verify: the stamped cells differ from every stamp applied");
	}
}

void RenderFrameSystem::ClearLandStamps() noexcept
{
	_stamps.clear();
	++_stampFrame;
}

void RenderFrameSystem::SubmitMist(const mists::MistDesc& mist)
{
	_submittedMists.push_back(mist);
}

std::vector<mists::MistDesc> RenderFrameSystem::TakeSubmittedMists()
{
	auto submitted = std::move(_submittedMists);
	_submittedMists.clear();
	return submitted;
}
