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
#include <optional>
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
	/// Logs the summary of all the frames of the run
	~FrameStatsLog();
	FrameStatsLog(const FrameStatsLog&) = delete;
	FrameStatsLog& operator=(const FrameStatsLog&) = delete;
	FrameStatsLog(FrameStatsLog&&) = delete;
	FrameStatsLog& operator=(FrameStatsLog&&) = delete;

	/// After each frame, with how long the frame's work took (without the frame cap's wait), the profiler that timed its
	/// stages and the game turn at the end of the frame
	void Frame(float milliseconds, const openblack::Profiler& profiler, uint32_t turn);

	/// The log shows each frame whose work takes this time or more, with its stages
	static constexpr float k_SpikeMilliseconds = frame_stats::k_SlowMilliseconds;

private:
	void Report();

	uint32_t _interval;
	bool _views;
	frame_stats::Window _frames;
	frame_stats::Window _gpu;
	/// All the frames of the run
	frame_stats::Window _run;
	/// The game turn at the end of the last frame, to know the frames that play a turn
	std::optional<uint32_t> _lastTurn;
	/// The frames since the stats started, and the resources bgfx held after the last one
	uint64_t _frameNumber {0};
	int64_t _lastResourceCount {0};
	/// The line of the last slow frame, which waits for the wait of its frame
	frame_stats::SpikeHold _spikeHold;
	std::array<double, static_cast<size_t>(openblack::Profiler::Stage::_count)> _stageTotals {};
	std::array<double, static_cast<size_t>(openblack::Profiler::Stage::_count)> _stageMax {};
	/// the draws submitted under each stage (Profiler::DrawsLastFrame), summed over the report's frames
	std::array<uint64_t, openblack::Profiler::k_DrawSlots> _drawTotals {};
	/// the blended queue's draws by the kind of Z object (RendererInterface::GetQueueDraws), summed over the frames
	std::array<uint64_t, 10> _queueDrawTotals {};
	/// the queue's screen sprites and the draws they took (RendererInterface::GetSpriteBatches), summed over the frames
	std::array<uint64_t, 2> _spriteBatchTotals {};
	std::array<uint64_t, 5> _spriteBreakTotals {};
	/// the queue's mists and the draws they took (RendererInterface::GetMistBatches), summed over the frames
	std::array<uint64_t, 2> _mistBatchTotals {};
	std::map<std::string, double> _viewTotals;
	/// each view's render-thread submit time (bgfx's view CPU begin to end), summed over the frames
	std::map<std::string, double> _viewCpuTotals;
	/// each view's worst frame (its views of one name summed in that frame), and that frame's sums, kept for their room
	std::map<std::string, double> _viewWorst;
	std::map<std::string, double> _viewFrame;
	double _submitTotal {0.0};
	double _waitRenderTotal {0.0};
	uint64_t _drawCallTotal {0};
	// the transient buffers used (bytes)
	double _transientVbTotal {0.0};
	double _transientIbTotal {0.0};
	/// the mods' turns' times (ecs::systems::ModTurnTimes, summed since the game started) as the last frame and the last
	/// report left them: the turns; the whole turn, the land's maps, the sent walks, the traits, the built check, the
	/// attached things, the events and the turn hooks (microseconds); the fearful things, the villagers, the variant
	/// buildings, the attached things and the events; and over the report the worst frame's whole turn, traits and turn
	/// hooks
	struct TurnTimes
	{
		uint64_t turns {0};
		std::array<double, 8> micros {};
		std::array<uint64_t, 5> counts {};
	};
	TurnTimes _turnTimesLast;
	TurnTimes _turnTimesAtReport;
	std::array<double, 3> _turnWorstMicros {};
	// bgfx's most static vertex buffers in the report's frames
	uint32_t _vertexBuffersMax {0};
	uint32_t _reports {0};
	/// The frames the windows before this one held, so a window's slowest frame is told by its number since the start
	uint64_t _framesBefore {0};
};

} // namespace openblack::debug
