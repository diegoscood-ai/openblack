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
#include <chrono>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "Graphics/RendererInterface.h"
#include "Graphics/ZObject.h"
#include "Locator.h"

namespace openblack::debug
{

FrameStatsLog::FrameStatsLog(uint32_t interval, bool views)
    : _interval(std::max<uint32_t>(interval, 1))
    , _views(views)
{
}

void FrameStatsLog::Frame(float milliseconds, const openblack::Profiler& profiler)
{
	_frames.Add(milliseconds);

	// The stages timed in this frame: those that started since the frame did
	double plantsMs = -1.0;
	const auto& entry = profiler.GetEntries().at(profiler.GetEntryIndex(0));
	for (size_t i = 0; i < entry.stages.size(); ++i)
	{
		const auto& stage = entry.stages.at(i);
		if (stage.finalized && stage.start >= entry.frameStart)
		{
			const auto ms = std::chrono::duration<double, std::milli>(stage.end - stage.start).count();
			_stageTotals.at(i) += ms;
			_stageMax.at(i) = std::max(_stageMax.at(i), ms);
			if (i == static_cast<size_t>(openblack::Profiler::Stage::ModPlantsDraw))
			{
				_plantsStage.Add(static_cast<float>(ms));
				plantsMs = ms;
			}
		}
	}

	// the draws by the stage they were submitted under (the last whole frame's)
	const auto& draws = profiler.DrawsLastFrame();
	for (size_t i = 0; i < draws.size(); ++i)
	{
		_drawTotals.at(i) += draws.at(i);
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
	_transientVbTotal += static_cast<double>(stats->transientVbUsed);
	_transientIbTotal += static_cast<double>(stats->transientIbUsed);
	if (Locator::rendererInterface::has_value())
	{
		const auto plants = Locator::rendererInterface::value().GetModPlantsStats();
		_plantInstancesTotal += plants.instances;
		if (_plantDrawnByKindTotals.size() < plants.drawnByKind.size())
		{
			_plantDrawnByKindTotals.resize(plants.drawnByKind.size(), 0);
		}
		for (size_t k = 0; k < plants.drawnByKind.size(); ++k)
		{
			_plantDrawnByKindTotals[k] += plants.drawnByKind[k];
		}
		_plantUploadTotal += static_cast<double>(plants.uploadBytes);
		for (size_t i = 0; i < _plantUploadBySource.size(); ++i)
		{
			_plantUploadBySource.at(i) += static_cast<double>(plants.uploadBySource.at(i));
		}
		_plantDrawsTotal += plants.draws;
		if (plants.cellsKept > 0 || plants.cellsMade > 0)
		{
			const std::array<float, 3> eye = {plants.eye.x, plants.eye.y, plants.eye.z};
			if (_plantSeen)
			{
				_plantLandChanges += plants.landToken != _plantLastLand ? 1U : 0U;
				_plantKindsMoves += plants.kindsAddress != _plantLastKindsAddress ? 1U : 0U;
				_plantKindsTokenChanges += plants.kindsToken != _plantLastKindsToken ? 1U : 0U;
				const float dx = eye[0] - _plantLastEye[0];
				const float dy = eye[1] - _plantLastEye[1];
				const float dz = eye[2] - _plantLastEye[2];
				_plantEyeStepMax = std::max(_plantEyeStepMax, std::sqrt((dx * dx) + (dy * dy) + (dz * dz)));
			}
			_plantSeen = true;
			_plantLastLand = plants.landToken;
			_plantLastKindsAddress = plants.kindsAddress;
			_plantLastKindsToken = plants.kindsToken;
			_plantLastEye = eye;
			_plantCountsNow = {plants.tokenChanges, plants.densityChanges, plants.dropped, plants.remade};
			_plantLastCalls = plants.calls;
			_plantLastEyes.clear();
			for (const auto& sample : plants.eyes)
			{
				_plantLastEyes +=
				    fmt::format(" [call {} view {}: eye ({:.1f}, {:.1f}, {:.1f}), own ({:.1f}, {:.1f}, {:.1f}), view's eye "
				                "({:.1f}, {:.1f}, {:.1f}), drawn ({:.1f}, {:.1f}, {:.1f}), own view {}]",
				                sample.call, sample.view, sample.eye.x, sample.eye.y, sample.eye.z, sample.ownEye.x,
				                sample.ownEye.y, sample.ownEye.z, sample.viewEye.x, sample.viewEye.y, sample.viewEye.z,
				                sample.drawnOrigin.x, sample.drawnOrigin.y, sample.drawnOrigin.z, sample.drawnView ? 1 : 0);
			}
		}
		_plantKindsWithoutRoomMax = std::max(_plantKindsWithoutRoomMax, plants.kindsWithoutRoom);
		_plantCellsKeptTotal += plants.cellsKept;
		_plantCellsMadeTotal += plants.cellsMade;
		_plantCellsMadeMax = std::max(_plantCellsMadeMax, plants.cellsMade);
		_plantCellsWithoutBufferMax = std::max(_plantCellsWithoutBufferMax, plants.cellsWithoutBuffer);
		if (plants.cellsKept > 0)
		{
			_plantBudgetShareMin = std::min(_plantBudgetShareMin, plants.budgetShare);
			_plantWantedMax = std::max(_plantWantedMax, plants.wanted);
		}
		_vertexBuffersMax = std::max(_vertexBuffersMax, static_cast<uint32_t>(stats->numVertexBuffers));
		_plantSharedBuffersMax = std::max(_plantSharedBuffersMax, plants.sharedBuffers);
		// every frame's parts, for their averages
		if (plants.cellsKept > 0)
		{
			for (size_t part = 0; part < _plantsPartsSum.size(); ++part)
			{
				_plantsPartsSum.at(part) += plants.partsMs.at(part);
			}
			for (size_t part = 0; part < _plantsMakingSum.size(); ++part)
			{
				_plantsMakingSum.at(part) += plants.makingMs.at(part);
			}
			++_plantsPartsFrames;
		}
		// the cells the slowest frame of the plants' stage made
		if (plantsMs > _plantsSlowestMs)
		{
			_plantsSlowestMs = plantsMs;
			_plantCellsInSlowest = plants.cellsMade;
			_plantsSlowestParts = plants.partsMs;
			_plantsSlowestMaking = plants.makingMs;
		}
	}
	if (_views)
	{
		for (uint16_t i = 0; i < stats->numViews; ++i)
		{
			const auto& view = stats->viewStats[i];
			_viewTotals[view.name] += static_cast<double>(view.gpuTimeEnd - view.gpuTimeBegin) * toMsGpu;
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
	                   "p95 {:.2f}; render submit {:.2f} wait {:.2f}; {:.0f} draws",
	                   _reports, frames.count, frames.average, frames.p95, frames.max, 1000.0f / frames.average, gpu.average,
	                   gpu.p95, _submitTotal / count, _waitRenderTotal / count, static_cast<double>(_drawCallTotal) / count);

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
	_queueDrawTotals.fill(0);
	_spriteBatchTotals.fill(0);
	_mistBatchTotals.fill(0);

	// what the frames send the GPU through the transient buffers, and the mods' plants' share of it
	SPDLOG_LOGGER_INFO(logger,
	                   "Frame stats #{} buffers: transient vertices {:.0f} KB, indices {:.0f} KB a frame; plants {:.0f} "
	                   "drawn in {:.1f} draws, {:.0f} KB of rows a frame, at most {} kinds without room; the rows' KB: "
	                   "new cells {:.0f}, cells again {:.0f}, sprite draws {:.0f}, mesh kinds {:.0f}",
	                   _reports, _transientVbTotal / count / 1024.0, _transientIbTotal / count / 1024.0,
	                   _plantInstancesTotal / count, _plantDrawsTotal / count, _plantUploadTotal / count / 1024.0,
	                   _plantKindsWithoutRoomMax, _plantUploadBySource.at(0) / count / 1024.0,
	                   _plantUploadBySource.at(1) / count / 1024.0, _plantUploadBySource.at(2) / count / 1024.0,
	                   _plantUploadBySource.at(3) / count / 1024.0);
	// the plants drawn a frame of each mod's kind that drew any, the most first, by the kind's id (`<mod>:<name>`)
	if (!_plantDrawnByKindTotals.empty() && Locator::modScripts::has_value())
	{
		const auto kinds = Locator::modScripts::value().Plants();
		std::vector<std::pair<uint64_t, size_t>> drawn;
		for (size_t k = 0; k < _plantDrawnByKindTotals.size() && k < kinds.size(); ++k)
		{
			if (_plantDrawnByKindTotals[k] > 0)
			{
				drawn.emplace_back(_plantDrawnByKindTotals[k], k);
			}
		}
		std::ranges::sort(drawn, std::greater {});
		std::string kindsLine;
		for (const auto& [total, k] : drawn)
		{
			kindsLine += fmt::format(" {}={:.0f}", kinds[k].id, static_cast<double>(total) / count);
		}
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} plants drawn by kind:{}", _reports, kindsLine);
	}
	_plantDrawnByKindTotals.clear();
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

	// what made the mods' plants' cells again, when they were drawn: the cache's every cell dropped for its token (the
	// frames the land's count, the kinds' place or what they give a cell changed) or its density, the cells dropped out
	// of reach, and the camera's largest step between two frames
	if (_plantSeen)
	{
		SPDLOG_LOGGER_INFO(logger,
		                   "Frame stats #{} plants' cells made again: all for the token {} times (the land changed in {} "
		                   "frames, the kinds' place in {}, what they give a cell in {}), for the density {} times; {} dropped "
		                   "out of reach, {} made again after being let go; the camera moved at most {:.3f} m a frame",
		                   _reports, _plantCountsNow[0] - _plantCountsAtReport[0], _plantLandChanges, _plantKindsMoves,
		                   _plantKindsTokenChanges, _plantCountsNow[1] - _plantCountsAtReport[1],
		                   _plantCountsNow[2] - _plantCountsAtReport[2], _plantCountsNow[3] - _plantCountsAtReport[3],
		                   _plantEyeStepMax);
		_plantCountsAtReport = _plantCountsNow;
		// the pass's last four calls (which view, where its camera was read, where the drawn view is drawn from) and its
		// calls against the frames
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} plants' eyes: {} calls in {:.0f} frames;{}", _reports,
		                   _plantLastCalls - _plantCallsAtReport, count, _plantLastEyes);
		_plantCallsAtReport = _plantLastCalls;
	}

	// the mods' plants' cells (a moving camera makes new ones) and their stage's frames, when they were drawn
	const auto plantsStage = _plantsStage.Take();
	if (plantsStage.count > 0)
	{
		SPDLOG_LOGGER_INFO(logger,
		                   "Frame stats #{} plants: {:.0f} cells kept, {} made (at most {} a frame, {} in the slowest); Mods' "
		                   "Plants avg {:.2f} ms p95 {:.2f} max {:.2f} over {} frames",
		                   _reports, _plantCellsKeptTotal / count, _plantCellsMadeTotal, _plantCellsMadeMax,
		                   _plantCellsInSlowest, plantsStage.average, plantsStage.p95, plantsStage.max, plantsStage.count);
		// the budget: its least share in the report's frames (1 within it) and the most the cells seen would draw
		SPDLOG_LOGGER_INFO(
		    logger,
		    "Frame stats #{} plants' budget: least share {:.3f}, at most {:.0f} wanted by the cells seen (each "
		    "cell thinned at its plants' mean place; the plants drawn above are the sprites sent, each cell's by its "
		    "nearest point, before their shader thins them, so more)",
		    _reports, _plantBudgetShareMin, _plantWantedMax);
		// bgfx's static vertex buffers, of its few thousand for the whole game, and the cells seen whose plants had
		// none to their name and were sent each frame
		SPDLOG_LOGGER_INFO(
		    logger,
		    "Frame stats #{} plants' buffers: at most {} of bgfx's {} static vertex buffers, all the game's (the "
		    "plants hold none); the plants' {} shared dynamic buffers; at most {} cells seen sent without one",
		    _reports, _vertexBuffersMax, bgfx::getCaps()->limits.maxVertexBuffers, _plantSharedBuffersMax,
		    _plantCellsWithoutBufferMax);
		// the slowest frame's parts of the pass (ModPlantsStats::partsMs)
		const auto& parts = _plantsSlowestParts;
		SPDLOG_LOGGER_INFO(
		    logger,
		    "Frame stats #{} plants' slowest frame (ms): setup {:.2f}, cells made {:.2f} (footprints in cells {:.2f}), "
		    "hand's trail {:.2f}, footprints changed {:.2f}, cells' rows {:.2f}, draws {:.2f}",
		    _reports, parts[0], parts[1], parts[2], parts[3], parts[4], parts[5], parts[6]);
		// and each part's average over the report's frames, so a moving camera's steady cost shows beside its peak
		const auto average = [this](size_t part) {
			return _plantsPartsFrames > 0 ? _plantsPartsSum.at(part) / static_cast<double>(_plantsPartsFrames) : 0.0;
		};
		SPDLOG_LOGGER_INFO(
		    logger,
		    "Frame stats #{} plants' average (ms, {} frames): setup {:.2f}, cells made {:.2f} (footprints in cells "
		    "{:.2f}), hand's trail {:.2f}, footprints changed {:.2f}, cells' rows {:.2f}, draws {:.2f}",
		    _reports, _plantsPartsFrames, average(0), average(1), average(2), average(3), average(4), average(5), average(6));
		// the cells made's own parts, the slowest frame's and their averages: what the cache's walk, the cells begun,
		// their plants from the hash and their placing took
		const auto& making = _plantsSlowestMaking;
		const auto averageMaking = [this](size_t part) {
			return _plantsPartsFrames > 0 ? _plantsMakingSum.at(part) / static_cast<double>(_plantsPartsFrames) : 0.0;
		};
		SPDLOG_LOGGER_INFO(logger,
		                   "Frame stats #{} plants' cells made (ms, slowest frame / average): before the cache {:.2f} / "
		                   "{:.2f}, the cache's walk {:.2f} / {:.2f}, cells begun {:.2f} / {:.2f}, plants from the hash "
		                   "{:.2f} / {:.2f}, placed {:.2f} / {:.2f}",
		                   _reports, making[0], averageMaking(0), making[1], averageMaking(1), making[2], averageMaking(2),
		                   making[3], averageMaking(3), making[4], averageMaking(4));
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

	if (_views)
	{
		std::vector<std::pair<double, std::string>> views;
		for (const auto& [name, total] : _viewTotals)
		{
			views.emplace_back(total / count, name);
		}
		std::ranges::sort(views, std::greater {});
		line.clear();
		for (const auto& [ms, name] : views)
		{
			if (ms >= 0.02)
			{
				line += fmt::format(" [{}]={:.2f}", name, ms);
			}
		}
		SPDLOG_LOGGER_INFO(logger, "Frame stats #{} GPU views (ms):{}", _reports, line);
	}

	_stageTotals.fill(0.0);
	_stageMax.fill(0.0);
	_viewTotals.clear();
	_submitTotal = 0.0;
	_waitRenderTotal = 0.0;
	_drawCallTotal = 0;
	_transientVbTotal = 0.0;
	_transientIbTotal = 0.0;
	_plantInstancesTotal = 0.0;
	_plantUploadTotal = 0.0;
	_plantUploadBySource.fill(0.0);
	_plantDrawsTotal = 0.0;
	_plantLandChanges = 0;
	_plantKindsMoves = 0;
	_plantKindsTokenChanges = 0;
	_plantEyeStepMax = 0.0f;
	_plantKindsWithoutRoomMax = 0;
	_plantCellsKeptTotal = 0.0;
	_plantCellsMadeTotal = 0;
	_plantCellsMadeMax = 0;
	_plantCellsWithoutBufferMax = 0;
	_plantBudgetShareMin = 1.0f;
	_plantWantedMax = 0.0;
	_vertexBuffersMax = 0;
	_plantSharedBuffersMax = 0;
	_plantCellsInSlowest = 0;
	_plantsSlowestMs = -1.0;
	_plantsSlowestParts = {};
	_plantsPartsSum = {};
	_plantsSlowestMaking = {};
	_plantsMakingSum = {};
	_plantsPartsFrames = 0;
}

} // namespace openblack::debug
