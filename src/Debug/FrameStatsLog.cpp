/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FrameStatsLog.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "Audio/Engine/SamplePlay.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "Graphics/RendererInterface.h"
#include "Graphics/ZObject.h"
#include "Locator.h"

namespace
{
/// bgfx's GPU memory used and the most it has, megabytes, as the backend tells them ("not told" when it does not)
std::string GpuMemoryText()
{
	const auto* stats = bgfx::getStats();
	if (stats == nullptr || stats->gpuMemoryUsed < 0 || stats->gpuMemoryMax <= 0)
	{
		return "not told";
	}
	constexpr double k_Mb = 1024.0 * 1024.0;
	return fmt::format("{:.0f} of {:.0f} MB", static_cast<double>(stats->gpuMemoryUsed) / k_Mb,
	                   static_cast<double>(stats->gpuMemoryMax) / k_Mb);
}
} // namespace

namespace openblack::debug
{

FrameStatsLog::FrameStatsLog(uint32_t interval, bool views)
    : _interval(std::max<uint32_t>(interval, 1))
    , _views(views)
{
}

FrameStatsLog::~FrameStatsLog()
{
	auto logger = spdlog::get("game");
	if (!logger)
	{
		return;
	}
	// The last slow frame has no later frame, so its wait is not known
	if (auto held = _spikeHold.Exchange(std::nullopt); held.has_value())
	{
		SPDLOG_LOGGER_INFO(logger, "{}", held->Complete(std::nullopt));
	}
	if (const auto run = _run.Peek(); run.count > 0)
	{
		SPDLOG_LOGGER_INFO(
		    logger,
		    "Frame stats of the run: {} frames, avg {:.2f} ms p95 {:.2f} p99 {:.2f} max {:.2f}; {} frames of {:.0f} ms or more",
		    run.count, run.average, run.p95, run.p99, run.max, run.slow, k_SpikeMilliseconds);
	}
}

void FrameStatsLog::Frame(float milliseconds, const openblack::Profiler& profiler, uint32_t turn)
{
	_frames.Add(milliseconds);
	_run.Add(milliseconds);
	const bool turnFrame = _lastTurn.has_value() && *_lastTurn != turn;
	_lastTurn = turn;
	++_frameNumber;
	const bool spike = frame_stats::IsSpike(milliseconds);
	std::string spikeStages;

	// The stages timed in this frame: those that started since the frame did
	const auto& entry = profiler.GetEntries().at(profiler.GetEntryIndex(0));
	for (size_t i = 0; i < entry.stages.size(); ++i)
	{
		const auto& stage = entry.stages.at(i);
		if (stage.finalized && stage.start >= entry.frameStart)
		{
			const auto ms = std::chrono::duration<double, std::milli>(stage.end - stage.start).count();
			_stageTotals.at(i) += ms;
			_stageMax.at(i) = std::max(_stageMax.at(i), ms);
			if (spike && ms >= 0.25)
			{
				spikeStages += fmt::format(" {}={:.2f}", openblack::Profiler::k_StageNames.at(i), ms);
			}
		}
	}

	// the draws by the stage they were submitted under (the last whole frame's)
	const auto& draws = profiler.DrawsLastFrame();
	for (size_t i = 0; i < draws.size(); ++i)
	{
		_drawTotals.at(i) += draws.at(i);
	}
	// the mods' turns' share of this frame (the sums less the last frame's): the worst frame's whole turn, traits and
	// turn hooks
	if (Locator::modScripts::has_value())
	{
		const auto times = Locator::modScripts::value().TurnTimes();
		const TurnTimes now {.turns = times.turns,
		                     .micros = {times.allMicros, times.mapsMicros, times.sentMicros, times.traitsMicros,
		                                times.builtMicros, times.attachedMicros, times.eventsMicros, times.hooksMicros},
		                     .counts = {times.fearful, times.villagers, times.abodes, times.attached, times.events}};
		if (now.turns != _turnTimesLast.turns)
		{
			constexpr std::array<size_t, 3> k_Worst {0, 3, 7};
			for (size_t i = 0; i < k_Worst.size(); ++i)
			{
				const auto part = k_Worst.at(i);
				_turnWorstMicros.at(i) = std::max(_turnWorstMicros.at(i), now.micros.at(part) - _turnTimesLast.micros.at(part));
			}
		}
		_turnTimesLast = now;
	}
	if (Locator::rendererInterface::has_value())
	{
		const auto queue = Locator::rendererInterface::value().GetQueueDraws();
		for (size_t i = 0; i < queue.size() && i < _queueDrawTotals.size(); ++i)
		{
			_queueDrawTotals.at(i) += queue[i];
		}
		const auto spriteBatches = Locator::rendererInterface::value().GetSpriteBatches();
		_spriteBatchTotals.at(0) += spriteBatches.at(0);
		_spriteBatchTotals.at(1) += spriteBatches.at(1);
		const auto spriteBreaks = Locator::rendererInterface::value().GetSpriteBreaks();
		for (size_t i = 0; i < spriteBreaks.size(); ++i)
		{
			_spriteBreakTotals.at(i) += spriteBreaks.at(i);
		}
		const auto mistBatches = Locator::rendererInterface::value().GetMistBatches();
		_mistBatchTotals.at(0) += mistBatches.at(0);
		_mistBatchTotals.at(1) += mistBatches.at(1);
	}

	const auto* stats = bgfx::getStats();
	const double toMsCpu = 1000.0 / static_cast<double>(stats->cpuTimerFreq);
	const double toMsGpu = 1000.0 / static_cast<double>(stats->gpuTimerFreq);
	_gpu.Add(static_cast<float>(static_cast<double>(stats->gpuTimeEnd - stats->gpuTimeBegin) * toMsGpu));
	_submitTotal += static_cast<double>(stats->cpuTimeEnd - stats->cpuTimeBegin) * toMsCpu;
	_waitRenderTotal += static_cast<double>(stats->waitRender) * toMsCpu;
	_drawCallTotal += stats->numDraw;
	const auto made = static_cast<int64_t>(stats->numTextures) + stats->numVertexBuffers + stats->numIndexBuffers +
	                  stats->numDynamicVertexBuffers + stats->numDynamicIndexBuffers + stats->numPrograms;
	const auto newResources = made - std::exchange(_lastResourceCount, made);
	// The renderer reports the wait of a frame one frame late: this read is the wait of the frame before. So the line of
	// a slow frame is held until the next frame, and shows its own wait then.
	if (auto held = _spikeHold.Exchange(std::nullopt); held.has_value())
	{
		SPDLOG_LOGGER_INFO(spdlog::get("game"), "{}", held->Complete(static_cast<double>(stats->waitRender) * toMsCpu));
	}
	if (spike)
	{
		// A slow frame: which stages took its time, and what the renderer waited for. Only such a frame makes this text
		std::ignore = _spikeHold.Exchange(frame_stats::SpikeText {
		    .head = fmt::format("Frame spike: frame {} took {:.2f} ms; turn {}{}; render submit {:.2f} wait ", _frameNumber,
		                        milliseconds, turn, turnFrame ? " played" : "",
		                        static_cast<double>(stats->cpuTimeEnd - stats->cpuTimeBegin) * toMsCpu),
		    .tail = fmt::format("; {} draws; {} new resources; stages (ms):{}", stats->numDraw, newResources, spikeStages),
		});
	}
	_transientVbTotal += static_cast<double>(stats->transientVbUsed);
	_transientIbTotal += static_cast<double>(stats->transientIbUsed);
	_vertexBuffersMax = std::max(_vertexBuffersMax, static_cast<uint32_t>(stats->numVertexBuffers));
	if (_views)
	{
		for (auto& [name, ms] : _viewFrame)
		{
			ms = 0.0;
		}
		for (uint16_t i = 0; i < stats->numViews; ++i)
		{
			const auto& view = stats->viewStats[i];
			const double ms = static_cast<double>(view.gpuTimeEnd - view.gpuTimeBegin) * toMsGpu;
			_viewTotals[view.name] += ms;
			_viewCpuTotals[view.name] += static_cast<double>(view.cpuTimeEnd - view.cpuTimeBegin) * toMsCpu;
			_viewFrame[view.name] += ms;
		}
		for (const auto& [name, ms] : _viewFrame)
		{
			auto& worst = _viewWorst[name];
			worst = std::max(worst, ms);
		}
	}

	if (_frames.Count() >= _interval)
	{
		Report();
	}
}

void FrameStatsLog::Report()
{
	const auto count = static_cast<double>(_frames.Count());
	const auto frames = _frames.Take();
	const auto gpu = _gpu.Take();
	auto logger = spdlog::get("game");
	++_reports;
	SPDLOG_LOGGER_INFO(logger,
	                   "Frame stats #{}: {} frames, frame avg {:.2f} ms p95 {:.2f} max {:.2f} ({:.1f} FPS); GPU avg {:.2f} "
	                   "p95 {:.2f}; render submit {:.2f} wait {:.2f}; {:.0f} draws; the max at frame {}, the second {:.2f}",
	                   _reports, frames.count, frames.average, frames.p95, frames.max, 1000.0f / frames.average, gpu.average,
	                   gpu.p95, _submitTotal / count, _waitRenderTotal / count, static_cast<double>(_drawCallTotal) / count,
	                   _framesBefore + frames.maxIndex + 1, frames.second);
	_framesBefore += frames.count;

	// The stages that took the longest, nested ones among them
	std::vector<std::pair<double, size_t>> stages;
	for (size_t i = 0; i < _stageTotals.size(); ++i)
	{
		if (_stageTotals.at(i) > 0.0)
		{
			stages.emplace_back(_stageTotals.at(i) / count, i);
		}
	}
	std::ranges::sort(stages, std::greater {});
	std::string line;
	for (const auto& [ms, i] : stages)
	{
		if (ms >= 0.05)
		{
			line += fmt::format(" {}={:.2f}", openblack::Profiler::k_StageNames.at(i), ms);
		}
	}
	SPDLOG_LOGGER_INFO(logger, "Frame stats #{} stages (ms):{}", _reports, line);

	// the draws a frame by the stage open as each was submitted (the innermost), the most first
	std::vector<std::pair<double, size_t>> byStage;
	for (size_t i = 0; i < _drawTotals.size(); ++i)
	{
		if (_drawTotals.at(i) > 0)
		{
			byStage.emplace_back(static_cast<double>(_drawTotals.at(i)) / count, i);
		}
	}
	std::ranges::sort(byStage, std::greater {});
	std::string drawsLine;
	for (const auto& [drawn, i] : byStage)
	{
		if (drawn >= 0.5)
		{
			drawsLine += fmt::format(" {}={:.0f}",
			                         i < openblack::Profiler::k_StageNames.size() ? openblack::Profiler::k_StageNames.at(i)
			                                                                      : std::string_view("no stage"),
			                         drawn);
		}
	}
	SPDLOG_LOGGER_INFO(logger, "Frame stats #{} draws by stage:{}", _reports, drawsLine);
	_drawTotals.fill(0);
	// the blended queue's draws a frame by the kind of Z object
	std::string queueLine;
	for (size_t i = 0; i < _queueDrawTotals.size() && i < openblack::graphics::k_QueueKindNames.size(); ++i)
	{
		if (_queueDrawTotals.at(i) > 0)
		{
			queueLine += fmt::format(" {}={:.0f}", openblack::graphics::k_QueueKindNames.at(i),
			                         static_cast<double>(_queueDrawTotals.at(i)) / count);
		}
	}
	SPDLOG_LOGGER_INFO(
	    logger, "Frame stats #{} queue draws by kind:{}; sprites {:.0f} in {:.0f} draws; mists {:.0f} in {:.0f} draws",
	    _reports, queueLine, static_cast<double>(_spriteBatchTotals.at(0)) / count,
	    static_cast<double>(_spriteBatchTotals.at(1)) / count, static_cast<double>(_mistBatchTotals.at(0)) / count,
	    static_cast<double>(_mistBatchTotals.at(1)) / count);
	// why the runs of sprites ended: the textures alone (what a texture array would join), the state, the alpha mode, a
	// thing of the queue between, the queue's end
	SPDLOG_LOGGER_INFO(
	    logger,
	    "Frame stats #{} sprite runs ended by: textures {:.1f}, state {:.1f}, alpha mode {:.1f}, a thing "
	    "between {:.1f}, the queue's end {:.1f}",
	    _reports, static_cast<double>(_spriteBreakTotals.at(0)) / count, static_cast<double>(_spriteBreakTotals.at(1)) / count,
	    static_cast<double>(_spriteBreakTotals.at(2)) / count, static_cast<double>(_spriteBreakTotals.at(3)) / count,
	    static_cast<double>(_spriteBreakTotals.at(4)) / count);
	_spriteBreakTotals.fill(0);
	// the sound library's own random: its draws so far and the last, which two runs of the same input give the same
	if (Locator::audioState::has_value())
	{
		const auto [draws, last] = openblack::audio::sample_play::RandDraws();
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} sound random: {} draws, the last {}", _reports, draws, last);
	}
	_queueDrawTotals.fill(0);
	_spriteBatchTotals.fill(0);
	_mistBatchTotals.fill(0);

	// what the frames send the GPU through the transient buffers
	SPDLOG_LOGGER_INFO(logger, "Frame stats #{} buffers: transient vertices {:.0f} KB, indices {:.0f} KB a frame", _reports,
	                   _transientVbTotal / count / 1024.0, _transientIbTotal / count / 1024.0);
	// the mods' turns over the report, each part's mean a turn and the worst frame's (the host's own clock), and the
	// fearful things and villagers the traits looked at a turn: how much the mods' turn costs as a land grows; then each
	// mod's own scripts' time a turn over the library's last turns
	if (const auto turns = _turnTimesLast.turns - _turnTimesAtReport.turns; turns > 0)
	{
		const auto& last = _turnTimesLast;
		const auto& at = _turnTimesAtReport;
		const auto mean = [&](size_t part) { return (last.micros.at(part) - at.micros.at(part)) / static_cast<double>(turns); };
		const auto each = [&](size_t count) {
			return static_cast<double>(last.counts.at(count) - at.counts.at(count)) / static_cast<double>(turns);
		};
		std::string byMod;
		for (const auto& stats : Locator::modScripts::has_value() ? Locator::modScripts::value().ScriptStats()
		                                                          : std::vector<ecs::systems::ModScriptStats> {})
		{
			byMod += fmt::format(" {} {:.0f}/{:.0f}", stats.mod, stats.averageMicros, stats.mostMicros);
		}
		SPDLOG_LOGGER_INFO(logger,
		                   "Frame stats #{} mods' turn (us, mean a turn): {} turns, all {:.1f} (worst frame {:.1f}); maps "
		                   "{:.1f}, sent walks {:.1f}, traits {:.1f} (worst {:.1f}; {:.0f} fearful, {:.0f} villagers), built "
		                   "{:.1f} ({:.0f} abodes), attached {:.1f} ({:.0f}), events {:.1f} ({:.1f} a turn), turn hooks "
		                   "{:.1f} (worst {:.1f}); by mod (mean/most):{}",
		                   _reports, turns, mean(0), _turnWorstMicros.at(0), mean(1), mean(2), mean(3), _turnWorstMicros.at(1),
		                   each(0), each(1), mean(4), each(2), mean(5), each(3), mean(6), each(4), mean(7),
		                   _turnWorstMicros.at(2), byMod);
	}
	_turnTimesAtReport = _turnTimesLast;
	_turnWorstMicros = {};
	// the land's lower-detail blocks kept in dynamic buffers of their own (of bgfx's dynamic vertex buffers)
	if (Locator::rendererInterface::has_value())
	{
		const auto [kept, peak] = Locator::rendererInterface::value().GetLandLodBuffers();
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} land LOD buffers: {} kept, {} at most", _reports, kept, peak);
	}
	// the trees the shader sways (tree_sway) and those the CPU still sways, in the last walk
	if (Locator::rendereringSystem::has_value())
	{
		const auto& context = Locator::rendereringSystem::value().GetContext();
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} trees swayed: {} by the GPU, {} by the CPU", _reports,
		                   context.gpuSwayedTrees, context.cpuSwayedTrees);
	}

	// The stages behind the slowest frames
	std::vector<std::pair<double, size_t>> slowest;
	for (size_t i = 0; i < _stageMax.size(); ++i)
	{
		if (_stageMax.at(i) >= 1.0)
		{
			slowest.emplace_back(_stageMax.at(i), i);
		}
	}
	std::ranges::sort(slowest, std::greater {});
	line.clear();
	for (const auto& [ms, i] : slowest)
	{
		line += fmt::format(" {}={:.2f}", openblack::Profiler::k_StageNames.at(i), ms);
	}
	SPDLOG_LOGGER_INFO(logger, "Frame stats #{} slowest stages (ms):{}", _reports, line);
	// the prints bake's per-texel passes, whatever their size (the lines above leave out what is under their floor):
	// each one's worst frame and its mean
	{
		using Stage = openblack::Profiler::Stage;
		constexpr std::array k_PrintsPasses {Stage::PrintsPack, Stage::PrintsUnpack, Stage::PrintsApply};
		std::string passes;
		for (const auto stage : k_PrintsPasses)
		{
			const auto i = static_cast<size_t>(stage);
			passes += fmt::format(" {}={:.3f}/{:.3f}", openblack::Profiler::k_StageNames.at(i), _stageMax.at(i),
			                      _stageTotals.at(i) / count);
		}
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} prints' texel passes (ms, worst frame / mean):{}", _reports, passes);
	}

	if (_views)
	{
		std::vector<std::pair<double, std::string>> views;
		for (const auto& [name, total] : _viewTotals)
		{
			views.emplace_back(total / count, name);
		}
		std::ranges::sort(views, std::greater {});
		line.clear();
		std::string worstLine;
		for (const auto& [ms, name] : views)
		{
			if (ms >= 0.02)
			{
				line += fmt::format(" [{}]={:.2f}", name, ms);
				worstLine += fmt::format(" [{}]={:.2f}", name, _viewWorst[name]);
			}
		}
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} GPU views (ms):{}", _reports, line);
		// the worst frame of each, the spikes a mean hides
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} GPU views worst frame (ms):{}", _reports, worstLine);
		// the render thread's submit of each view (its share of the renderer's frame), the largest first
		std::vector<std::pair<double, std::string>> cpuViews;
		for (const auto& [name, total] : _viewCpuTotals)
		{
			cpuViews.emplace_back(total / count, name);
		}
		std::ranges::sort(cpuViews, std::greater {});
		line.clear();
		for (const auto& [ms, name] : cpuViews)
		{
			if (ms >= 0.02)
			{
				line += fmt::format(" [{}]={:.2f}", name, ms);
			}
		}
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} CPU views, the render thread's submit (ms):{}", _reports, line);
	}

	_stageTotals.fill(0.0);
	_stageMax.fill(0.0);
	_viewTotals.clear();
	_viewCpuTotals.clear();
	_viewWorst.clear();
	_viewFrame.clear();
	_submitTotal = 0.0;
	_waitRenderTotal = 0.0;
	_drawCallTotal = 0;
	_transientVbTotal = 0.0;
	_transientIbTotal = 0.0;
	_vertexBuffersMax = 0;
}

} // namespace openblack::debug
