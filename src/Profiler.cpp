/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Profiler.h"

#include <cassert>
#include <cstdlib>

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "Debug/MemoryStats.h"
#include "Enums.h"
#include "Graphics/RendererInterface.h"
#include "Locator.h"

namespace
{
/// A SetDirty caller for the log: the file's name and the line, or the operation and the component's own name
std::string CallerName(std::string_view where, std::string_view what, uint32_t line)
{
	if (line != 0)
	{
		const auto slash = where.find_last_of("/\\");
		return fmt::format("{}:{}", slash == std::string_view::npos ? where : where.substr(slash + 1), line);
	}
	if (what.empty())
	{
		return std::string(where);
	}
	const auto colons = what.rfind("::");
	return fmt::format("{}<{}>", where, colons == std::string_view::npos ? what : what.substr(colons + 2));
}
} // namespace

void openblack::Profiler::Begin(Stage stage)
{
	assert(_currentLevel < 255);
	auto& entry = _entries.at(_currentEntry).stages.at(static_cast<uint8_t>(stage));
	entry.level = _currentLevel;
	_currentLevel++;
	entry.start = std::chrono::system_clock::now();
	entry.finalized = false;
	if (_openCount < _open.size())
	{
		_open.at(_openCount++) = stage;
	}
}

void openblack::Profiler::End(Stage stage)
{
	assert(_currentLevel > 0);
	auto& entry = _entries.at(_currentEntry).stages.at(static_cast<uint8_t>(stage));
	assert(!entry.finalized);
	_currentLevel--;
	assert(entry.level == _currentLevel);
	entry.end = std::chrono::system_clock::now();
	entry.finalized = true;
	if (_openCount > 0 && _open.at(_openCount - 1U) == stage)
	{
		--_openCount;
	}
}

void openblack::Profiler::Frame()
{
	auto& prevEntry = _entries.at(_currentEntry);
	_drawsLast = _draws;
	_draws.fill(0);
	_currentEntry = (_currentEntry + 1) % k_BufferSize;
	prevEntry.frameEnd = _entries.at(_currentEntry).frameStart = std::chrono::system_clock::now();
	if (_summaryInterval > 0.0f && prevEntry.frameStart.time_since_epoch().count() != 0)
	{
		Accumulate(prevEntry);
	}
}

void openblack::Profiler::Accumulate(const Entry& entry)
{
	using Ms = std::chrono::duration<double, std::milli>;
	if (_summaryStart.time_since_epoch().count() == 0)
	{
		_summaryStart = entry.frameStart;
	}
	const double frame = Ms(entry.frameEnd - entry.frameStart).count();
	_framesTotal += frame;
	_framesWorst = std::max(_framesWorst, frame);
	++_frames;
	for (auto& timed : _timed)
	{
		timed.worstFrameNanos = std::max(timed.worstFrameNanos, std::exchange(timed.frameNanos, 0));
	}
	for (auto& state : _villagerStates)
	{
		state.worstFrameNanos = std::max(state.worstFrameNanos, std::exchange(state.frameNanos, 0));
	}
	for (size_t i = 0; i < _totals.size(); ++i)
	{
		// The entries are a ring buffer: a stage that did not run this frame still holds an old time.
		const auto& stage = entry.stages.at(i);
		if (!stage.finalized || stage.start < entry.frameStart || stage.end > entry.frameEnd)
		{
			continue;
		}
		const double ms = Ms(stage.end - stage.start).count();
		_totals.at(i).total += ms;
		_totals.at(i).worst = std::max(_totals.at(i).worst, ms);
		++_totals.at(i).runs;
	}

	const double elapsed = Ms(entry.frameEnd - _summaryStart).count() / 1000.0;
	if (elapsed < _summaryInterval || _frames == 0)
	{
		return;
	}
	std::string text = fmt::format("Profile over {:.1f} s: {} frames, {:.1f} fps, frame avg {:.3f} ms, worst {:.3f} ms",
	                               elapsed, _frames, _frames / elapsed, _framesTotal / _frames, _framesWorst);
	for (size_t i = 0; i < _totals.size(); ++i)
	{
		const auto& totals = _totals.at(i);
		if (totals.runs == 0)
		{
			continue;
		}
		// avg per frame (the share of the frame budget), how often it ran, and its worst single run
		text +=
		    fmt::format("\n  {:<22} {:8.3f} ms/frame {:5.1f}%  ran {:5} x  worst {:8.3f} ms", k_StageNames.at(i),
		                totals.total / _frames, 100.0 * totals.total / std::max(_framesTotal, 1e-9), totals.runs, totals.worst);
	}
	AppendCounters(text);
	// (debug) the distance bands and the far thinning of the interval's last frame (Renderer::BuildRowDetail)
	if (Locator::rendererInterface::has_value())
	{
		const auto bands = Locator::rendererInterface::value().GetRowDetailCounts();
		const auto thin = Locator::rendererInterface::value().GetRowThinCounts();
		text += fmt::format("\n  Distance bands, last frame: std {} low {} paper {}; thinned: fading {} left out {}", bands[0],
		                    bands[1], bands[2], thin[0], thin[1]);
	}
	for (size_t i = 0; i < _timed.size(); ++i)
	{
		if (const auto& timed = _timed.at(i); timed.runs > 0)
		{
			text += fmt::format("\n  {}: {} runs, {:.3f} ms in all, worst frame {:.3f} ms", k_TimedNames.at(i), timed.runs,
			                    static_cast<double>(timed.nanos) / 1e6, static_cast<double>(timed.worstFrameNanos) / 1e6);
		}
	}
	// the villagers' states that cost the most in a frame, by the state each turn started in
	std::vector<size_t> states;
	for (size_t state = 0; state < _villagerStates.size(); ++state)
	{
		if (_villagerStates.at(state).runs > 0)
		{
			states.push_back(state);
		}
	}
	std::ranges::stable_sort(states, std::ranges::greater {},
	                         [this](size_t state) { return _villagerStates.at(state).worstFrameNanos; });
	for (const auto state : std::span(states).first(std::min(states.size(), k_VillagerStatesShown)))
	{
		const auto& timed = _villagerStates.at(state);
		const auto name = state < k_VillagerStateStrings.size() ? k_VillagerStateStrings.at(state) : std::string_view("?");
		text += fmt::format("\n  Living: villager state {} ({}): {} runs, {:.3f} ms in all, worst frame {:.3f} ms, longest "
		                    "turn {:.3f} ms",
		                    name, state, timed.runs, static_cast<double>(timed.nanos) / 1e6,
		                    static_cast<double>(timed.worstFrameNanos) / 1e6,
		                    static_cast<double>(_villagerStateWorstRun.at(state)) / 1e6);
	}
	// the fires' turns (ecs::fire::ProcessList): a turn on average, and the busiest one
	if (_fireTurns > 0)
	{
		const auto perTurn = [this](uint64_t sum) { return static_cast<double>(sum) / static_cast<double>(_fireTurns); };
		text += fmt::format("\n  Fire turns ({}): a turn fires {:.1f}, made {:.1f}, cells {:.1f}, objects {:.1f}; the busiest "
		                    "fires {}, made {}, cells {}, objects {}",
		                    _fireTurns, perTurn(_fireTotals.fires), perTurn(_fireTotals.created), perTurn(_fireTotals.cells),
		                    perTurn(_fireTotals.objects), _fireBusiest.fires, _fireBusiest.created, _fireBusiest.cells,
		                    _fireBusiest.objects);
	}
	// the land stamps a frame, on average (RenderFrameSystem::ApplyLandStamps)
	if (_landStamps.frames > 0)
	{
		const auto perFrame = [this](uint64_t sum) {
			return static_cast<double>(sum) / static_cast<double>(_landStamps.frames);
		};
		text += fmt::format("\n  Land stamps a frame ({} frames): drawn blocks {:.1f}, stamps applied {:.1f}, skipped {:.1f}, "
		                    "blocks re-marked {:.1f}",
		                    _landStamps.frames, perFrame(_landStamps.drawnBlocks), perFrame(_landStamps.applied),
		                    perFrame(_landStamps.skipped), perFrame(_landStamps.remarked));
	}
	// the memory at the end of the interval (Debug/MemoryStats.h)
	text += "\n  " + memory_stats::Format(memory_stats::Take(true));
	if (auto logger = spdlog::get("game"); logger)
	{
		SPDLOG_LOGGER_INFO(logger, "{}", text);
	}
	_totals = {};
	_framesTotal = 0.0;
	_framesWorst = 0.0;
	_frames = 0;
	_summaryStart = entry.frameEnd;
	_counters = {};
	_timed = {};
	_landStamps = {};
	_fireTurns = 0;
	_fireTotals = {};
	_fireBusiest = {};
	_villagerStates = {};
	_villagerStateWorstRun = {};
	_dirtyCallers.clear();
	_layoutObjects.clear();
}

void openblack::Profiler::CountTimed(Timed timed, uint64_t nanos)
{
	if (!Counting())
	{
		return;
	}
	auto& totals = _timed.at(static_cast<uint8_t>(timed));
	++totals.runs;
	totals.nanos += nanos;
	totals.frameNanos += nanos;
}

void openblack::Profiler::CountLandStamps(uint64_t drawnBlocks, uint64_t applied, uint64_t skipped, uint64_t remarked)
{
	if (!Counting())
	{
		return;
	}
	++_landStamps.frames;
	_landStamps.drawnBlocks += drawnBlocks;
	_landStamps.applied += applied;
	_landStamps.skipped += skipped;
	_landStamps.remarked += remarked;
}

void openblack::Profiler::CountFireTurn(uint64_t fires, uint64_t created, uint64_t cells, uint64_t objects)
{
	if (!Counting())
	{
		return;
	}
	++_fireTurns;
	_fireTotals.fires += fires;
	_fireTotals.created += created;
	_fireTotals.cells += cells;
	_fireTotals.objects += objects;
	if (objects >= _fireBusiest.objects)
	{
		_fireBusiest = {.fires = fires, .created = created, .cells = cells, .objects = objects};
	}
}

void openblack::Profiler::CountVillagerState(uint8_t state, uint64_t nanos)
{
	if (!Counting())
	{
		return;
	}
	auto& totals = _villagerStates.at(state);
	++totals.runs;
	totals.nanos += nanos;
	totals.frameNanos += nanos;
	_villagerStateWorstRun.at(state) = std::max(_villagerStateWorstRun.at(state), nanos);
}

openblack::Profiler::TimedSection::TimedSection(Timed timed, uint8_t villagerState)
    : TimedSection(timed)
{
	_villagerState = villagerState;
}

openblack::Profiler::TimedSection::TimedSection(Timed timed)
    : _timed(timed)
{
	if (Locator::profiler::has_value() && Locator::profiler::value().Counting())
	{
		_profiler = &Locator::profiler::value();
		_start = std::chrono::steady_clock::now();
	}
}

openblack::Profiler::TimedSection::~TimedSection()
{
	if (_profiler != nullptr)
	{
		const auto nanos = static_cast<uint64_t>(
		    std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - _start).count());
		_profiler->CountTimed(_timed, nanos);
		if (_villagerState.has_value())
		{
			_profiler->CountVillagerState(*_villagerState, nanos);
		}
	}
}

void openblack::Profiler::CountDirty(std::string_view where, std::string_view what, uint32_t line, bool layout)
{
	if (!Counting())
	{
		return;
	}
	const DirtyCaller caller {where, what, line};
	++_counters.at(static_cast<uint8_t>(Counter::SetDirtyCalls));
	++_dirtyCallers[caller].calls;
	if (!_firstDirty.has_value())
	{
		_firstDirty = caller;
	}
	if (layout && !_firstLayoutDirty.has_value())
	{
		_firstLayoutDirty = caller;
	}
}

void openblack::Profiler::CountDrawRebuild(bool dirty, uint64_t rows, uint64_t uploadBytes)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::DrawRebuilds));
	_counters.at(static_cast<uint8_t>(Counter::DrawRows)) += rows;
	_counters.at(static_cast<uint8_t>(Counter::DrawUploadBytes)) += uploadBytes;
	if (dirty)
	{
		++_counters.at(static_cast<uint8_t>(Counter::DrawRebuildsDirty));
		// none counted before it: the first build (RenderContext::dirty starts true)
		// the first change of the layout since the last rebuild, else the first SetDirty (none: the first build)
		const auto reason = _firstLayoutDirty.has_value() ? _firstLayoutDirty : _firstDirty;
		++_dirtyCallers[reason.value_or(DirtyCaller {"(the first build)", {}, 0})].rebuilds;
		if (_firstLayoutDirty.has_value())
		{
			++_layoutObjects[_firstLayoutObject.value_or("(no object)")];
		}
	}
	ResetFirstDirty();
}

void openblack::Profiler::ResetFirstDirty()
{
	_firstDirty.reset();
	_firstLayoutDirty.reset();
	_firstLayoutObject.reset();
	_firstLayoutEntity.reset();
}

void openblack::Profiler::NameLayoutObject(std::string name)
{
	_firstLayoutObject = std::move(name);
	_firstLayoutEntity.reset();
}

void openblack::Profiler::SetLayoutEntity(uint32_t entity)
{
	_firstLayoutEntity = entity;
}

void openblack::Profiler::CountDrawRefill(uint64_t rows, uint64_t uploadBytes)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::DrawRefills));
	_counters.at(static_cast<uint8_t>(Counter::DrawRefillRows)) += rows;
	_counters.at(static_cast<uint8_t>(Counter::DrawRefillBytes)) += uploadBytes;
	// the SetDirty calls before it were refills' reasons, not a rebuild's
	ResetFirstDirty();
}

void openblack::Profiler::CountDrawRefillMiss(bool atoms)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(atoms ? Counter::DrawRefillAtomMisses : Counter::DrawRefillMisses));
}

void openblack::Profiler::AppendCounters(std::string& text) const
{
	const auto count = [this](Counter counter) { return _counters.at(static_cast<uint8_t>(counter)); };
	const uint64_t rebuilds = count(Counter::DrawRebuilds);
	const uint64_t calls = count(Counter::SetDirtyCalls);
	const uint64_t refills = count(Counter::DrawRefills);
	if (rebuilds == 0 && calls == 0 && refills == 0)
	{
		return;
	}
	const uint64_t dirty = count(Counter::DrawRebuildsDirty);
	const auto rows = static_cast<double>(count(Counter::DrawRows));
	const auto bytes = static_cast<double>(count(Counter::DrawUploadBytes));
	const double frames = std::max(_frames, 1u);
	const double perRebuild = rows / static_cast<double>(std::max<uint64_t>(rebuilds, 1));
	text += fmt::format("\n  Draw rebuilds {} ({} after a SetDirty, {} a debug view), rows {:.0f} ({:.1f} a "
	                    "rebuild), upload {:.2f} MB ({:.1f} KB a frame)",
	                    rebuilds, dirty, rebuilds - dirty, rows, perRebuild, bytes / 1048576.0, bytes / 1024.0 / frames);
	text += fmt::format("\n  Draw refills {} (the instances written again into their ranges), rows {:.0f}, upload {:.2f} MB",
	                    refills, static_cast<double>(count(Counter::DrawRefillRows)),
	                    static_cast<double>(count(Counter::DrawRefillBytes)) / 1048576.0);
	text += fmt::format("\n  Draw refills that did not fit {} (an entity with no room {}, the atoms with no room {}), each "
	                    "rebuilt instead",
	                    count(Counter::DrawRefillMisses) + count(Counter::DrawRefillAtomMisses),
	                    count(Counter::DrawRefillMisses), count(Counter::DrawRefillAtomMisses));
	text += fmt::format("\n  SetDirty {} calls ({:.1f} a frame), by caller: calls, rebuilds it was the first layout change "
	                    "of (else the first SetDirty of)",
	                    calls, static_cast<double>(calls) / frames);
	// the same caller from two translation units (a header's template) is one line
	std::map<std::string, DirtyCount> merged;
	for (const auto& [caller, counts] : _dirtyCallers)
	{
		auto& line = merged[CallerName(caller.where, caller.what, caller.line)];
		line.calls += counts.calls;
		line.rebuilds += counts.rebuilds;
	}
	std::vector<std::pair<std::string, DirtyCount>> sorted(merged.begin(), merged.end());
	std::stable_sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
		// the rebuilds' reasons first, then by calls
		if (a.second.rebuilds != b.second.rebuilds)
		{
			return a.second.rebuilds > b.second.rebuilds;
		}
		return a.second.calls > b.second.calls;
	});
	constexpr size_t k_Callers = 24;
	DirtyCount rest;
	for (size_t i = 0; i < sorted.size(); ++i)
	{
		const auto& [name, counts] = sorted[i];
		if (i < k_Callers)
		{
			text += fmt::format("\n    {:<44} {:8} {:6}", name, counts.calls, counts.rebuilds);
			continue;
		}
		rest.calls += counts.calls;
		rest.rebuilds += counts.rebuilds;
	}
	if (sorted.size() > k_Callers)
	{
		text +=
		    fmt::format("\n    ({} more callers) {:25} {:8} {:6}", sorted.size() - k_Callers, "", rest.calls, rest.rebuilds);
	}
	if (_layoutObjects.empty())
	{
		return;
	}
	// what the layout changes were made on: the object's components (those of an object made, as the rebuild found it)
	std::vector<std::pair<std::string, uint64_t>> objects(_layoutObjects.begin(), _layoutObjects.end());
	std::stable_sort(objects.begin(), objects.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
	text += "\n  Draw rebuilds by the object of their first layout change:";
	constexpr size_t k_Objects = 16;
	for (size_t i = 0; i < objects.size() && i < k_Objects; ++i)
	{
		text += fmt::format("\n    {:6} {}", objects[i].second, objects[i].first);
	}
}
