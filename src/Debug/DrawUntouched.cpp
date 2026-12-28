/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "DrawUntouched.h"

#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <string>
#include <utility>

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "Common/GameRandom.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DebugHooksInterface.h"
#include "Locator.h"

using namespace openblack::debug::draw_untouched;

namespace
{
/// The totals, in the debug hooks' store
struct DrawUntouchedState
{
	Totals totals;
};

DrawUntouchedState* State()
{
	return openblack::Locator::debugHooks::has_value() ? &openblack::Locator::debugHooks::value().Get<DrawUntouchedState>()
	                                                   : nullptr;
}

constexpr uint32_t k_LogEvery = 600;
} // namespace

bool openblack::debug::draw_untouched::Enabled()
{
	static const bool k_On = [] {
		const char* value = std::getenv("OPENBLACK_INSTANCE_VERIFY");
		return value != nullptr && std::strcmp(value, "1") == 0;
	}();
	return k_On;
}

Snapshot openblack::debug::draw_untouched::Take()
{
	Snapshot now;
	if (Locator::entitiesRegistry::has_value())
	{
		std::as_const(Locator::entitiesRegistry::value()).EachStorage([&now](auto id, const auto& storage) {
			++now.storages;
			now.storageTypes.emplace_back(static_cast<uint32_t>(id), storage.type().name());
		});
		std::ranges::sort(now.storageTypes);
	}
	if (Locator::gameRandom::has_value())
	{
		const auto& random = Locator::gameRandom::value();
		now.synced = random.Current().synced;
		now.local = random.Current().local;
		now.crt = random.CrtSeed();
		now.outsideStepDraws = random.OutsideStepDraws();
	}
	return now;
}

void openblack::debug::draw_untouched::Count(Totals& totals, Phase phase, const Snapshot& before, const Snapshot& after)
{
	auto& moved = totals.moved.at(static_cast<size_t>(phase));
	moved[0] += before.storages != after.storages ? 1 : 0;
	moved[1] += before.synced != after.synced ? 1 : 0;
	moved[2] += before.local != after.local ? 1 : 0;
	moved[3] += before.crt != after.crt ? 1 : 0;
	totals.outsideStepDraws.at(static_cast<size_t>(phase)) += after.outsideStepDraws - before.outsideStepDraws;
	// the storages made: in after and not in before
	auto& made = totals.made.at(static_cast<size_t>(phase));
	for (const auto& type : after.storageTypes)
	{
		if (!std::ranges::binary_search(before.storageTypes, type))
		{
			++made[std::string(type.second)];
		}
	}
}

std::string openblack::debug::draw_untouched::Line(const Totals& totals)
{
	constexpr std::array<std::string_view, static_cast<size_t>(Phase::_count)> k_Names {"pre-draw", "scene draw"};
	std::string line = fmt::format("Draw untouched verify ({} frames):", totals.frames);
	for (size_t phase = 0; phase < k_Names.size(); ++phase)
	{
		const auto& moved = totals.moved.at(phase);
		line += fmt::format(" {}: storages made in {}, synced seed moved in {}, local seed in {}, CRT seed in {}, {} "
		                    "particle draws outside a step;",
		                    k_Names.at(phase), moved[0], moved[1], moved[2], moved[3], totals.outsideStepDraws.at(phase));
		for (const auto& [name, frames] : totals.made.at(phase))
		{
			line += fmt::format(" made {} ({} frames);", name, frames);
		}
	}
	return line;
}

Scope::Scope(Phase phase)
    : _phase(phase)
    , _on(Enabled() && State() != nullptr)
{
	if (_on)
	{
		_before = Take();
	}
}

Scope::~Scope()
{
	if (_on)
	{
		if (auto* state = State(); state != nullptr)
		{
			Count(state->totals, _phase, _before, Take());
		}
	}
}

void openblack::debug::draw_untouched::EndFrame()
{
	auto* state = State();
	if (!Enabled() || state == nullptr)
	{
		return;
	}
	if (++state->totals.frames < k_LogEvery)
	{
		return;
	}
	const auto& totals = state->totals;
	bool wrong = false;
	for (const auto& moved : totals.moved)
	{
		// a storage made or a synced draw in the drawing would follow what is on screen: an error; the local and CRT
		// draws are listed for their check against the original's draw
		wrong = wrong || moved[0] != 0 || moved[1] != 0;
	}
	if (auto logger = spdlog::get("game"); logger)
	{
		logger->log(wrong ? spdlog::level::err : spdlog::level::info, "{}", Line(totals));
	}
	state->totals = {};
}
