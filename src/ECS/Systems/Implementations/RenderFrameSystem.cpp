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

#include "Locator.h"
#include "Profiler.h"

using namespace openblack;
using namespace openblack::ecs::systems;

void RenderFrameSystem::SetLandCells(land_light::Cells cells)
{
	_cells = std::move(cells);
}

void RenderFrameSystem::RestoreLandCells()
{
	_cells.cells = _cells.base;
	_cells.undrawn = _cells.base;
	_cells.drawn.clear();
}

void RenderFrameSystem::SetLandLuminosity(const std::vector<uint8_t>& luminosity, const std::vector<uint8_t>& undrawn)
{
	const auto put = [](std::vector<uint32_t>& cells, const std::vector<uint8_t>& bytes) {
		for (size_t i = 0; i < cells.size() && i < bytes.size(); ++i)
		{
			cells[i] = (cells[i] & 0x00FFFFFFu) | static_cast<uint32_t>(bytes[i]) << 24u;
		}
	};
	put(_cells.cells, luminosity);
	put(_cells.undrawn, undrawn);
}

void RenderFrameSystem::AddLandStamp(const land_light::Stamp& stamp)
{
	_stamps.push_back(stamp);
}

void RenderFrameSystem::ApplyLandStamps(std::span<const uint8_t> drawnBlocks)
{
	// the blocks whose copies of the cells take the stamps; the others' copies (undrawn) stay as they were
	_cells.drawn.assign(drawnBlocks.begin(), drawnBlocks.end());
	if (_stamps.empty())
	{
		return;
	}
	// (debug, OPENBLACK_LAND_LIGHT_VERIFY=1) every stamp applied to a copy as well, compared after
	static const bool k_Verify = [] {
		const char* value = std::getenv("OPENBLACK_LAND_LIGHT_VERIFY");
		return value != nullptr && std::strcmp(value, "1") == 0;
	}();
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
	const auto remarked = land_light::StampedCellsKept(_cells, drawnBlocks, _stamped, _stampedBlocks, _stampedWhole);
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
	size_t applied = 0;
	for (const auto& stamp : _stamps)
	{
		if (k_Verify)
		{
			land_light::ApplyStamp(stamp, _cells.firstCell, _cells.size, _stamped, whole);
		}
		// a stamp over undrawn blocks only writes no cell (land_light::StampMeetsDrawnBlocks)
		if (land_light::StampMeetsDrawnBlocks(stamp, _cells, drawnBlocks))
		{
			land_light::ApplyStamp(stamp, _cells.firstCell, _cells.size, _stamped, _cells.cells);
			++applied;
		}
	}
	if (profiler != nullptr)
	{
		profiler->End(Profiler::Stage::PreLandStampsApply);
		const auto drawn =
		    drawnBlocks.empty()
		        ? _cells.blocks.size()
		        : static_cast<size_t>(std::ranges::count_if(drawnBlocks, [](uint8_t block) { return block != 0; }));
		profiler->CountLandStamps(drawn, applied, _stamps.size() - applied, remarked);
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
