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

#include <array>
#include <map>
#include <string>
#include <vector>

#include "Common/FrameStats.h"

#include "../Profiler.h"

namespace openblack::debug
{

/// Logs how long the frames take every so many frames: the average, 95th percentile and slowest frame, what the
/// renderer reports of the CPU and GPU, the average of each profiler stage and, when the renderer profiles its views,
/// the GPU time of each view
class FrameStatsLog
{
public:
	FrameStatsLog(uint32_t interval, bool views);

	/// After each frame, with how long the frame took and the profiler that timed its stages
	void Frame(float milliseconds, const openblack::Profiler& profiler);

private:
	void Report();

	uint32_t _interval;
	bool _views;
	frame_stats::Window _frames;
	frame_stats::Window _gpu;
	std::array<double, static_cast<size_t>(openblack::Profiler::Stage::_count)> _stageTotals {};
	std::array<double, static_cast<size_t>(openblack::Profiler::Stage::_count)> _stageMax {};
	/// the draws submitted under each stage (Profiler::DrawsLastFrame), summed over the report's frames
	std::array<uint64_t, openblack::Profiler::k_DrawSlots> _drawTotals {};
	/// the blended queue's draws by the kind of Z object (RendererInterface::GetQueueDraws), summed over the frames
	std::array<uint64_t, 10> _queueDrawTotals {};
	/// the queue's screen sprites and the draws they took (RendererInterface::GetSpriteBatches), summed over the frames
	std::array<uint64_t, 2> _spriteBatchTotals {};
	/// the queue's mists and the draws they took (RendererInterface::GetMistBatches), summed over the frames
	std::array<uint64_t, 2> _mistBatchTotals {};
	std::map<std::string, double> _viewTotals;
	double _submitTotal {0.0};
	double _waitRenderTotal {0.0};
	uint64_t _drawCallTotal {0};
	// the transient buffers used (bytes) and the mods' plants (Graphics/RendererInterface.h's ModPlantsStats)
	double _transientVbTotal {0.0};
	double _transientIbTotal {0.0};
	double _plantInstancesTotal {0.0};
	/// the plants drawn of each of the mods' kinds (ModPlantsStats::drawnByKind, as the mods' kinds are indexed), summed
	/// over the report's frames
	std::vector<uint64_t> _plantDrawnByKindTotals;
	double _plantUploadTotal {0.0};
	/// the same by where the rows went (ModPlantsStats::uploadBySource)
	std::array<double, 4> _plantUploadBySource {};
	double _plantDrawsTotal {0.0};
	uint32_t _plantKindsWithoutRoomMax {0};
	// what made the plants' cells again (ModPlantsStats' cache counts and token parts): the last frame's token parts and
	// camera place, the cache's counts at the last report, the frames whose parts changed and the camera's largest step
	// between two frames
	bool _plantSeen {false};
	uint64_t _plantLastLand {0};
	uint64_t _plantLastKindsAddress {0};
	uint64_t _plantLastKindsToken {0};
	std::array<float, 3> _plantLastEye {};
	std::array<uint64_t, 4> _plantCountsAtReport {};
	std::array<uint64_t, 4> _plantCountsNow {};
	uint32_t _plantLandChanges {0};
	uint32_t _plantKindsMoves {0};
	uint32_t _plantKindsTokenChanges {0};
	float _plantEyeStepMax {0.0f};
	// the pass's last four calls as the last frame left them (formatted), and its calls then and at the last report
	std::string _plantLastEyes;
	uint64_t _plantLastCalls {0};
	uint64_t _plantCallsAtReport {0};
	// the plants' cells kept (summed over the frames) and made, and the mods' plants' stage time of each frame it ran
	double _plantCellsKeptTotal {0.0};
	uint64_t _plantCellsMadeTotal {0};
	// the most cells a frame made, and those the plants' stage's slowest frame made
	uint32_t _plantCellsMadeMax {0};
	// the most cells seen sent without a static buffer, and bgfx's most static vertex buffers, in the report's frames
	uint32_t _plantCellsWithoutBufferMax {0};
	uint32_t _vertexBuffersMax {0};
	uint32_t _plantSharedBuffersMax {0};
	// the plants' budget's least share and the most wanted by the cells seen, in the report's frames
	float _plantBudgetShareMin {1.0f};
	double _plantWantedMax {0.0};
	uint32_t _plantCellsInSlowest {0};
	double _plantsSlowestMs {-1.0};
	// that frame's parts of the pass
	std::array<float, 7> _plantsSlowestParts {};
	/// every frame's parts of the plants' stage added up, and the frames, for their averages
	std::array<double, 7> _plantsPartsSum {};
	/// the cells made's own parts (ModPlantsStats::makingMs) of the slowest frame, and summed for their averages
	std::array<float, 5> _plantsSlowestMaking {};
	std::array<double, 5> _plantsMakingSum {};
	uint32_t _plantsPartsFrames {0};
	frame_stats::Window _plantsStage;
	uint32_t _reports {0};
};

} // namespace openblack::debug
