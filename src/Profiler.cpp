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
#include "Graphics/RowFrameInputs.h"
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

void openblack::Profiler::BeginSummed(Stage stage)
{
	const auto index = static_cast<uint8_t>(stage);
	if (_summedFrame.at(index) != _frameNumber)
	{
		_summedFrame.at(index) = _frameNumber;
		_summed.at(index) = {};
	}
	Begin(stage);
}

void openblack::Profiler::EndSummed(Stage stage)
{
	End(stage);
	const auto index = static_cast<uint8_t>(stage);
	auto& entry = _entries.at(_currentEntry).stages.at(index);
	const auto run = entry.end - entry.start;
	// the stage's span is made as long as its runs this frame together, ending at this run's end
	entry.start = entry.end - (_summed.at(index) + run);
	_summed.at(index) += run;
}

void openblack::Profiler::CountRowReads(uint64_t edges, uint64_t sources)
{
	if (!Counting())
	{
		return;
	}
	++_rowReads.writes;
	_rowReads.edges += edges;
	_rowReads.sources += sources;
}

void openblack::Profiler::CountRowFrameInputs(std::span<const uint64_t> readers, uint32_t moved)
{
	if (!Counting())
	{
		return;
	}
	++_rowFrameInputs.writes;
	for (size_t input = 0; input < readers.size() && input < k_RowFrameInputs; ++input)
	{
		_rowFrameInputs.readers.at(input) += readers[input];
		_rowFrameInputs.moved.at(input) += (moved >> input) & 1u;
	}
}

void openblack::Profiler::CountRowEstimate(const RowEstimate& estimate)
{
	if (!Counting())
	{
		return;
	}
	++_rowEstimates.writes;
	_rowEstimates.whole += estimate.whole ? 1 : 0;
	_rowEstimates.unnamed += estimate.unnamed ? 1 : 0;
	auto& sum = _rowEstimates.sum;
	sum.rows += estimate.rows;
	sum.changed += estimate.changed;
	sum.own += estimate.own;
	sum.read += estimate.read;
	sum.inputs += estimate.inputs;
	sum.tileCrossings += estimate.tileCrossings;
	for (size_t input = 0; input < sum.byInput.size(); ++input)
	{
		sum.byInput.at(input) += estimate.byInput.at(input);
	}
}

void openblack::Profiler::CountChangedRows(ChangedRows outcome, uint64_t rows)
{
	if (!Counting())
	{
		return;
	}
	++_changedRowsRefills.at(static_cast<size_t>(outcome));
	_changedRowsWritten += outcome == ChangedRows::Written ? rows : 0;
}

void openblack::Profiler::CountDirtySet(bool all, uint64_t entities)
{
	if (!Counting())
	{
		return;
	}
	++_dirtySets.writes;
	_dirtySets.all += all ? 1 : 0;
	_dirtySets.entities += entities;
}

void openblack::Profiler::Frame()
{
	++_frameNumber;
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
	for (auto& state : _animalStates)
	{
		state.worstFrameNanos = std::max(state.worstFrameNanos, std::exchange(state.frameNanos, 0));
	}
	for (auto& score : _mindScores)
	{
		score.worstFrameNanos = std::max(score.worstFrameNanos, std::exchange(score.frameNanos, 0));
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
	// the animals' top states that cost the most in a frame, by the state each turn started in (255: a first turn)
	std::vector<size_t> animalStates;
	for (size_t state = 0; state < _animalStates.size(); ++state)
	{
		if (_animalStates.at(state).runs > 0)
		{
			animalStates.push_back(state);
		}
	}
	std::ranges::stable_sort(animalStates, std::ranges::greater {},
	                         [this](size_t state) { return _animalStates.at(state).worstFrameNanos; });
	for (const auto state : std::span(animalStates).first(std::min(animalStates.size(), k_VillagerStatesShown)))
	{
		const auto& timed = _animalStates.at(state);
		text += fmt::format("\n  Living: animal state {}: {} runs, {:.3f} ms in all, worst frame {:.3f} ms, longest turn "
		                    "{:.3f} ms",
		                    state, timed.runs, static_cast<double>(timed.nanos) / 1e6,
		                    static_cast<double>(timed.worstFrameNanos) / 1e6,
		                    static_cast<double>(_animalStateWorstRun.at(state)) / 1e6);
	}
	// the computer minds' scores that cost the most in a frame, by their kind (computer_player::ScoreKind)
	std::vector<size_t> kinds;
	for (size_t kind = 0; kind < _mindScores.size(); ++kind)
	{
		if (_mindScores.at(kind).runs > 0)
		{
			kinds.push_back(kind);
		}
	}
	std::ranges::stable_sort(kinds, std::ranges::greater {},
	                         [this](size_t kind) { return _mindScores.at(kind).worstFrameNanos; });
	for (const auto kind : std::span(kinds).first(std::min(kinds.size(), k_VillagerStatesShown)))
	{
		const auto& timed = _mindScores.at(kind);
		text += fmt::format("\n  Player mind: score kind {}: {} runs, {:.3f} ms in all, worst frame {:.3f} ms, longest "
		                    "score {:.3f} ms",
		                    kind, timed.runs, static_cast<double>(timed.nanos) / 1e6,
		                    static_cast<double>(timed.worstFrameNanos) / 1e6,
		                    static_cast<double>(_mindScoreWorstRun.at(kind)) / 1e6);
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
		                    "blocks that left or joined {:.1f}, entries walked {:.1f}",
		                    _landStamps.frames, perFrame(_landStamps.drawnBlocks), perFrame(_landStamps.applied),
		                    perFrame(_landStamps.skipped), perFrame(_landStamps.remarked), perFrame(_landStamps.slotsWalked));
	}
	// the particle collects' work, a call on average and the most, for the pool's threshold by the work
	for (size_t kind = 0; kind < _particleWork.size(); ++kind)
	{
		const auto& work = _particleWork.at(kind);
		if (work.calls == 0)
		{
			continue;
		}
		const auto perCall = [&work](uint64_t sum) { return static_cast<double>(sum) / static_cast<double>(work.calls); };
		text += fmt::format("\n  Particles: collect work ({}, {} calls): effects {:.1f} (most {}), atoms {:.1f} (most {})",
		                    kind == 0 ? "ordered" : "showers", work.calls, perCall(work.effects), work.mostEffects,
		                    perCall(work.atoms), work.mostAtoms);
	}
	// the entity rows a write, and how many of them changed (RenderingSystemCommon::CountRowChanges)
	if (_rowChanges.writes > 0)
	{
		const auto perWrite = [this](uint64_t sum) {
			return static_cast<double>(sum) / static_cast<double>(_rowChanges.writes);
		};
		uint64_t columns = 0;
		for (const auto column : _rowChanges.columns)
		{
			columns += column;
		}
		text +=
		    fmt::format("\n  Draw rows a write ({} writes): {:.0f} rows, {:.0f} changed ({:.0f} of {:.0f} movers); "
		                "changed columns m0 {:.0f} m1 {:.0f} m2 {:.0f} m3 {:.0f} colour {:.0f}, {:.1f} KB changed",
		                _rowChanges.writes, perWrite(_rowChanges.rows), perWrite(_rowChanges.changed),
		                perWrite(_rowChanges.moversChanged), perWrite(_rowChanges.movers), perWrite(_rowChanges.columns[0]),
		                perWrite(_rowChanges.columns[1]), perWrite(_rowChanges.columns[2]), perWrite(_rowChanges.columns[3]),
		                perWrite(_rowChanges.columns[4]), perWrite(columns) * 16.0 / 1024.0);
	}
	// the rows' writes' marks: how many named no entity (every row), and the entities the others named
	if (_dirtySets.writes > 0)
	{
		text += fmt::format("\n  Draw rows' marks ({} writes): every row {}, entities named a write {:.1f}", _dirtySets.writes,
		                    _dirtySets.all, static_cast<double>(_dirtySets.entities) / static_cast<double>(_dirtySets.writes));
	}
	// the rows' reads of other entities a write (ecs::RowReads)
	if (_rowReads.writes > 0)
	{
		const auto perWrite = [this](uint64_t sum) { return static_cast<double>(sum) / static_cast<double>(_rowReads.writes); };
		text += fmt::format("\n  Draw rows' reads of others ({} writes): {:.1f} edges, {:.1f} entities read a write",
		                    _rowReads.writes, perWrite(_rowReads.edges), perWrite(_rowReads.sources));
	}
	// the rows' frame inputs (graphics::row_inputs): by input, the rows that read it a write and the writes in which its
	// version moved
	if (_rowFrameInputs.writes > 0)
	{
		text += fmt::format("\n  Draw rows' frame inputs ({} writes), rows reading a write / writes moved:",
		                    _rowFrameInputs.writes);
		for (size_t input = 0; input < graphics::row_inputs::k_Count; ++input)
		{
			text += fmt::format(" {} {:.0f}/{}{}", graphics::row_inputs::k_Names.at(input),
			                    static_cast<double>(_rowFrameInputs.readers.at(input)) /
			                        static_cast<double>(_rowFrameInputs.writes),
			                    _rowFrameInputs.moved.at(input), input + 1 < graphics::row_inputs::k_Count ? "," : "");
		}
	}
	// the estimate of a write of the changed rows alone: a write, on average, the rows, those it would write and why
	if (_rowEstimates.writes > 0)
	{
		const auto& sum = _rowEstimates.sum;
		const auto perWrite = [this](uint64_t value) {
			return static_cast<double>(value) / static_cast<double>(_rowEstimates.writes);
		};
		text += fmt::format("\n  Draw rows incremental estimate ({} writes, {} of every row, {} of them for a mark naming no "
		                    "entity): {:.0f} rows, {:.0f} written ({:.1f}%): own mark {:.0f}, a read entity marked {:.0f}, "
		                    "an input moved {:.0f}",
		                    _rowEstimates.writes, _rowEstimates.whole, _rowEstimates.unnamed, perWrite(sum.rows),
		                    perWrite(sum.changed),
		                    sum.rows > 0 ? 100.0 * static_cast<double>(sum.changed) / static_cast<double>(sum.rows) : 0.0,
		                    perWrite(sum.own), perWrite(sum.read), perWrite(sum.inputs));
		text += fmt::format("; draw tiles crossed {:.1f}", perWrite(sum.tileCrossings));
		for (size_t input = 0; input < graphics::row_inputs::k_Count; ++input)
		{
			if (sum.byInput.at(input) > 0)
			{
				text += fmt::format(" {} {:.0f}", graphics::row_inputs::k_Names.at(input), perWrite(sum.byInput.at(input)));
			}
		}
	}
	// the refills of the changed rows alone, and the whole ones by why
	if (const auto& refills = _changedRowsRefills; std::ranges::any_of(refills, [](uint64_t count) { return count != 0; }))
	{
		const auto written = refills.at(static_cast<size_t>(ChangedRows::Written));
		text += fmt::format(
		    "\n  Draw rows incremental: {} refills of the changed rows alone ({:.0f} rows each); whole: "
		    "nothing kept {}, an every-row input {}, over the share {}, a plan moved {}, an entity gone {}",
		    written, written > 0 ? static_cast<double>(_changedRowsWritten) / static_cast<double>(written) : 0.0,
		    refills.at(static_cast<size_t>(ChangedRows::NotKept)), refills.at(static_cast<size_t>(ChangedRows::EveryRow)),
		    refills.at(static_cast<size_t>(ChangedRows::OverShare)), refills.at(static_cast<size_t>(ChangedRows::PlanMoved)),
		    refills.at(static_cast<size_t>(ChangedRows::EntityGone)));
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
	_rowChanges = {};
	_dirtySets = {};
	_rowReads = {};
	_rowFrameInputs = {};
	_rowEstimates = {};
	_changedRowsRefills = {};
	_changedRowsWritten = 0;
	_landStamps = {};
	_particleWork = {};
	_fireTurns = 0;
	_fireTotals = {};
	_fireBusiest = {};
	_villagerStates = {};
	_villagerStateWorstRun = {};
	_animalStates = {};
	_animalStateWorstRun = {};
	_mindScores = {};
	_mindScoreWorstRun = {};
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

void openblack::Profiler::CountLandStamps(uint64_t drawnBlocks, uint64_t applied, uint64_t skipped, uint64_t remarked,
                                          uint64_t slotsWalked)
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
	_landStamps.slotsWalked += slotsWalked;
}

void openblack::Profiler::CountParticleWork(bool ordered, uint64_t effects, uint64_t atoms)
{
	if (!Counting())
	{
		return;
	}
	auto& work = _particleWork.at(ordered ? 0 : 1);
	++work.calls;
	work.effects += effects;
	work.atoms += atoms;
	work.mostEffects = std::max(work.mostEffects, effects);
	work.mostAtoms = std::max(work.mostAtoms, atoms);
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

void openblack::Profiler::CountAnimalState(uint8_t state, uint64_t nanos)
{
	if (!Counting())
	{
		return;
	}
	auto& totals = _animalStates.at(state);
	++totals.runs;
	totals.nanos += nanos;
	totals.frameNanos += nanos;
	_animalStateWorstRun.at(state) = std::max(_animalStateWorstRun.at(state), nanos);
}

void openblack::Profiler::CountRowChanges(uint64_t rows, uint64_t changed, uint64_t movers, uint64_t moversChanged,
                                          const std::array<uint64_t, 5>& columns)
{
	if (!Counting())
	{
		return;
	}
	++_rowChanges.writes;
	_rowChanges.rows += rows;
	_rowChanges.changed += changed;
	_rowChanges.movers += movers;
	_rowChanges.moversChanged += moversChanged;
	for (size_t i = 0; i < columns.size(); ++i)
	{
		_rowChanges.columns.at(i) += columns.at(i);
	}
}

void openblack::Profiler::CountMindScore(uint8_t kind, uint64_t nanos)
{
	if (!Counting())
	{
		return;
	}
	auto& totals = _mindScores.at(kind);
	++totals.runs;
	totals.nanos += nanos;
	totals.frameNanos += nanos;
	_mindScoreWorstRun.at(kind) = std::max(_mindScoreWorstRun.at(kind), nanos);
}

openblack::Profiler::TimedSection::TimedSection(Timed timed, uint8_t key)
    : TimedSection(timed)
{
	_key = key;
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
		if (_key.has_value() && _timed == Timed::LivingVillagerStates)
		{
			_profiler->CountVillagerState(*_key, nanos);
		}
		else if (_key.has_value() && _timed == Timed::PlayerMindScoring)
		{
			_profiler->CountMindScore(*_key, nanos);
		}
		else if (_key.has_value() && _timed == Timed::LivingAnimals)
		{
			_profiler->CountAnimalState(*_key, nanos);
		}
	}
}

void openblack::Profiler::CountDirty(std::string_view where, std::string_view what, uint32_t line, bool layout, bool unnamed)
{
	if (!Counting())
	{
		return;
	}
	const DirtyCaller caller {where, what, line};
	++_counters.at(static_cast<uint8_t>(Counter::SetDirtyCalls));
	auto& counts = _dirtyCallers[caller];
	++counts.calls;
	counts.unnamed += unnamed ? 1 : 0;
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
	_firstLayoutChange.clear();
}

void openblack::Profiler::NameLayoutObject(std::string name)
{
	_firstLayoutObject = std::move(name);
	_firstLayoutEntity.reset();
}

void openblack::Profiler::SetLayoutEntity(uint32_t entity, std::string change)
{
	_firstLayoutEntity = entity;
	_firstLayoutChange = std::move(change);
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

void openblack::Profiler::CountPropsFrame(bool written)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::DrawPropsFrames));
	_counters.at(static_cast<uint8_t>(Counter::DrawPropsRelaid)) += written ? 0 : 1;
}

void openblack::Profiler::CountPropsPath(bool written, bool relaid, uint64_t tailRows)
{
	if (!Counting())
	{
		return;
	}
	const auto counter = written ? Counter::DrawPropsPath : relaid ? Counter::DrawPropsPathRelaid : Counter::DrawPropsPathWhole;
	++_counters.at(static_cast<uint8_t>(counter));
	_counters.at(static_cast<uint8_t>(Counter::DrawPropsTailRows)) += tailRows;
}

void openblack::Profiler::CountPropsPathMoved()
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::DrawPropsPathMoved));
}

void openblack::Profiler::CountDrawRefillMiss(bool atoms)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(atoms ? Counter::DrawRefillAtomMisses : Counter::DrawRefillMisses));
}

void openblack::Profiler::CountBlockFacts(uint64_t drawList, uint64_t shadows)
{
	if (!Counting())
	{
		return;
	}
	_counters.at(static_cast<uint8_t>(Counter::BlockFactsDrawList)) += drawList;
	_counters.at(static_cast<uint8_t>(Counter::BlockFactsShadows)) += shadows;
}

void openblack::Profiler::CountDropDraws(uint64_t draws)
{
	if (!Counting())
	{
		return;
	}
	_counters.at(static_cast<uint8_t>(Counter::DropDraws)) += draws;
}

void openblack::Profiler::CountBlockCull(uint64_t blocks, uint64_t outside, uint64_t inside, uint64_t mixed, uint64_t tested)
{
	if (!Counting())
	{
		return;
	}
	_counters.at(static_cast<uint8_t>(Counter::BlockCullBlocks)) += blocks;
	_counters.at(static_cast<uint8_t>(Counter::BlockCullOutside)) += outside;
	_counters.at(static_cast<uint8_t>(Counter::BlockCullInside)) += inside;
	_counters.at(static_cast<uint8_t>(Counter::BlockCullMixed)) += mixed;
	_counters.at(static_cast<uint8_t>(Counter::BlockCullTested)) += tested;
}

void openblack::Profiler::CountListRebuild(bool asked, bool turns, bool land)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::ListRebuilds));
	_counters.at(static_cast<uint8_t>(Counter::ListRebuildsAsked)) += asked ? 1 : 0;
	_counters.at(static_cast<uint8_t>(Counter::ListRebuildsTurns)) += turns ? 1 : 0;
	_counters.at(static_cast<uint8_t>(Counter::ListRebuildsLand)) += land ? 1 : 0;
}

void openblack::Profiler::CountListOrdered(uint64_t rows, uint64_t batches, uint64_t nanos, bool shortOfRoom)
{
	if (!Counting())
	{
		return;
	}
	if (shortOfRoom)
	{
		++_counters.at(static_cast<uint8_t>(Counter::ListOrderedShort));
		return;
	}
	_counters.at(static_cast<uint8_t>(Counter::ListOrderedDraws)) += batches;
	_counters.at(static_cast<uint8_t>(Counter::ListOrderedRows)) += rows;
	_counters.at(static_cast<uint8_t>(Counter::ListOrderedNanos)) += nanos;
	_listOrderedFrameRows += rows;
	_listOrderedFrameNanos += nanos;
}

void openblack::Profiler::CountPickGrid(uint64_t candidates, uint64_t list, uint64_t kept)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::PickGridPicks));
	_counters.at(static_cast<uint8_t>(Counter::PickGridCandidates)) += candidates;
	_counters.at(static_cast<uint8_t>(Counter::PickGridList)) += list;
	_counters.at(static_cast<uint8_t>(Counter::PickGridKept)) += kept;
}

void openblack::Profiler::CountMapCellsSync(uint64_t walked, uint64_t actions, uint64_t moves)
{
	if (!Counting())
	{
		return;
	}
	++_counters.at(static_cast<uint8_t>(Counter::MapCellsSyncs));
	_counters.at(static_cast<uint8_t>(Counter::MapCellsWalked)) += walked;
	_counters.at(static_cast<uint8_t>(Counter::MapCellsActions)) += actions;
	_counters.at(static_cast<uint8_t>(Counter::MapCellsMoves)) += moves;
}

void openblack::Profiler::CountListOrderedFrame()
{
	if (!Counting())
	{
		return;
	}
	auto& mostRows = _counters.at(static_cast<uint8_t>(Counter::ListOrderedMostRows));
	auto& mostNanos = _counters.at(static_cast<uint8_t>(Counter::ListOrderedMostNanos));
	mostRows = std::max(mostRows, _listOrderedFrameRows);
	mostNanos = std::max(mostNanos, _listOrderedFrameNanos);
	_listOrderedFrameRows = 0;
	_listOrderedFrameNanos = 0;
}

void openblack::Profiler::AppendCounters(std::string& text) const
{
	const auto count = [this](Counter counter) { return _counters.at(static_cast<uint8_t>(counter)); };
	// the object draw list's rebuilds, which alone change the order the ordered draws put rows in, and those draws
	if (const auto listRebuilds = count(Counter::ListRebuilds);
	    listRebuilds > 0 || count(Counter::ListOrderedDraws) > 0 || count(Counter::ListOrderedShort) > 0)
	{
		text +=
		    fmt::format("\n  List rebuilds {} (asked {}, by the turns {}, by the land {}); ordered draws {}, rows {} "
		                "(the most in a frame {}), {:.3f} ms putting them in order (the most in a frame {:.1f} us), "
		                "short of room {}",
		                listRebuilds, count(Counter::ListRebuildsAsked), count(Counter::ListRebuildsTurns),
		                count(Counter::ListRebuildsLand), count(Counter::ListOrderedDraws), count(Counter::ListOrderedRows),
		                count(Counter::ListOrderedMostRows), static_cast<double>(count(Counter::ListOrderedNanos)) / 1.0e6,
		                static_cast<double>(count(Counter::ListOrderedMostNanos)) / 1.0e3, count(Counter::ListOrderedShort));
	}
	// the hand pick's grid: its things a pick, those of its list, and those the first test kept
	if (const auto picks = count(Counter::PickGridPicks); picks > 0)
	{
		const auto perPick = [&](Counter counter) { return static_cast<double>(count(counter)) / static_cast<double>(picks); };
		text += fmt::format("\n  Pick grid: {} picks, {:.1f} things a pick ({:.1f} of its list, circles worked out), "
		                    "{:.1f} kept by the first test",
		                    picks, perPick(Counter::PickGridCandidates), perPick(Counter::PickGridList),
		                    perPick(Counter::PickGridKept));
	}
	// the map cells' syncs: the things their second pass walked a sync, and those it filed
	if (const auto syncs = count(Counter::MapCellsSyncs); syncs > 0)
	{
		const auto perSync = [&](Counter counter) { return static_cast<double>(count(counter)) / static_cast<double>(syncs); };
		text +=
		    fmt::format("\n  Map cells sync: {} syncs, {:.1f} things walked a sync, {:.1f} filed ({:.1f} moves)", syncs,
		                perSync(Counter::MapCellsWalked), perSync(Counter::MapCellsActions), perSync(Counter::MapCellsMoves));
	}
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
	if (const auto uploads = count(Counter::DrawUploads); uploads > 0)
	{
		text += fmt::format("\n  Draw uploads {}, buffer updates {:.1f} an upload", uploads,
		                    static_cast<double>(count(Counter::DrawUploadUpdates)) / static_cast<double>(uploads));
	}
	if (const auto props = count(Counter::DrawPropsFrames); props > 0)
	{
		text += fmt::format("\n  Draw props frames {} (the carried props came or went): written again into their ranges "
		                    "{}, laid out again {}",
		                    props, props - count(Counter::DrawPropsRelaid), count(Counter::DrawPropsRelaid));
		const auto path = count(Counter::DrawPropsPath);
		text += fmt::format(
		    "\n  Draw props path {} (the rows from the props' first block alone, {:.1f} rows each), its props "
		    "with no room {}, a whole refill instead {}, a prop's destroy moving another thing's place {}",
		    path, static_cast<double>(count(Counter::DrawPropsTailRows)) / static_cast<double>(std::max<uint64_t>(path, 1)),
		    count(Counter::DrawPropsPathRelaid), count(Counter::DrawPropsPathWhole), count(Counter::DrawPropsPathMoved));
	}
	text += fmt::format("\n  Draw refills that did not fit {} (an entity with no room {}, the atoms with no room {}), each "
	                    "rebuilt instead",
	                    count(Counter::DrawRefillMisses) + count(Counter::DrawRefillAtomMisses),
	                    count(Counter::DrawRefillMisses), count(Counter::DrawRefillAtomMisses));
	text += fmt::format("\n  Drop draws: the C runtime's draws for the drops' frames {} ({:.2f} a frame)",
	                    count(Counter::DropDraws), static_cast<double>(count(Counter::DropDraws)) / frames);
	text +=
	    fmt::format("\n  Block cull: blocks {:.1f} a frame, groups culled whole {:.1f}, wholly in view {:.1f}, neither {:.1f}, "
	                "blocks culled by their own corners {:.1f}",
	                static_cast<double>(count(Counter::BlockCullBlocks)) / frames,
	                static_cast<double>(count(Counter::BlockCullOutside)) / frames,
	                static_cast<double>(count(Counter::BlockCullInside)) / frames,
	                static_cast<double>(count(Counter::BlockCullMixed)) / frames,
	                static_cast<double>(count(Counter::BlockCullTested)) / frames);
	text += fmt::format("\n  Block facts: blocks walked {:.1f} a frame (the draw list {}, the shadows {}): a land's blocks are "
	                    "walked on its first frame only",
	                    static_cast<double>(count(Counter::BlockFactsDrawList) + count(Counter::BlockFactsShadows)) / frames,
	                    count(Counter::BlockFactsDrawList), count(Counter::BlockFactsShadows));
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
		line.unnamed += counts.unnamed;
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
	// the marks that named no entity's row, each of which has every row written again: by caller, the most first
	std::vector<std::pair<std::string, uint64_t>> unnamed;
	for (const auto& [name, counts] : merged)
	{
		if (counts.unnamed > 0)
		{
			unnamed.emplace_back(name, counts.unnamed);
		}
	}
	if (!unnamed.empty())
	{
		std::stable_sort(unnamed.begin(), unnamed.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
		uint64_t all = 0;
		for (const auto& entry : unnamed)
		{
			all += entry.second;
		}
		text += fmt::format("\n  SetDirty naming no entity {} calls ({:.1f} a frame), by caller:", all,
		                    static_cast<double>(all) / frames);
		for (size_t i = 0; i < unnamed.size() && i < k_Callers; ++i)
		{
			text += fmt::format("\n    {:<44} {:8}", unnamed[i].first, unnamed[i].second);
		}
		if (unnamed.size() > k_Callers)
		{
			text += fmt::format("\n    ({} more callers)", unnamed.size() - k_Callers);
		}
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
