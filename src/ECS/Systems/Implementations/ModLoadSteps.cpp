/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "ModLoadSteps.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <iterator>
#include <string>
#include <utility>

#include <spdlog/spdlog.h>

namespace
{
std::string Narrow(std::u16string_view text)
{
	std::string out;
	out.reserve(text.size());
	std::ranges::transform(text, std::back_inserter(out), [](char16_t c) { return c < 0x80 ? static_cast<char>(c) : '?'; });
	return out;
}
} // namespace

using namespace openblack::ecs::systems;

ModLoadSteps::ModLoadSteps(std::function<uint64_t()> nowMicros)
    : _nowMicros(std::move(nowMicros))
{
	if (!_nowMicros)
	{
		_nowMicros = [] {
			return static_cast<uint64_t>(
			    std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
			        .count());
		};
	}
}

void ModLoadSteps::Add(ModLoadStep step)
{
	if (step.run)
	{
		_steps.push_back(std::move(step));
	}
}

bool ModLoadSteps::Has(ModLoadPhase phase) const
{
	return std::ranges::any_of(_steps, [phase](const ModLoadStep& step) { return step.phase == phase; });
}

std::u16string ModLoadSteps::LineOf(const ModLoadStep& step, const ModLoadProgress& progress)
{
	std::u16string line = step.name.empty() ? std::u16string(step.mod.begin(), step.mod.end()) : step.name;
	if (!step.label.empty())
	{
		line.append(u": ").append(step.label);
	}
	if (progress.total > 0)
	{
		const auto done = std::to_string(progress.done);
		const auto total = std::to_string(progress.total);
		line.append(u", ").append(done.begin(), done.end()).append(u" / ").append(total.begin(), total.end());
	}
	return line;
}

void ModLoadSteps::Run(ModLoadPhase phase, const std::function<void(std::u16string_view line)>& frame)
{
	// by index: a step may add another (it runs after it, in the same phase)
	for (size_t i = 0; i < _steps.size();)
	{
		if (_steps[i].phase != phase)
		{
			++i;
			continue;
		}
		ModLoadProgress progress;
		uint64_t lastFrame = _nowMicros();
		bool warned = false;
		// the step's own frames: its line, the loading screen drawn when its clock says so
		progress.frame = [&]() {
			if (frame)
			{
				frame(LineOf(_steps[i], progress));
			}
			lastFrame = _nowMicros();
		};
		bool done = false;
		bool failed = false;
		// a copy: a step that adds another may move the list
		const auto run = _steps[i].run;
		while (!done && !failed)
		{
			try
			{
				done = run(progress);
			}
			catch (const std::exception& error)
			{
				SPDLOG_LOGGER_ERROR(spdlog::get("game"), "Mods: {}'s load step \"{}\" failed: {}; dropped", _steps[i].mod,
				                    Narrow(_steps[i].label), error.what());
				failed = true;
			}
			const uint64_t now = _nowMicros();
			if (!warned && now - lastFrame > k_LongCallMicros)
			{
				SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: {}'s load step \"{}\" ran {} ms without a frame", _steps[i].mod,
				                   Narrow(_steps[i].label), (now - lastFrame) / 1000);
				warned = true;
			}
			progress.frame();
		}
		if (failed || _steps[i].once)
		{
			_steps.erase(_steps.begin() + static_cast<std::ptrdiff_t>(i));
		}
		else
		{
			++i;
		}
	}
}
