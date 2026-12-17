/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "RoomBoxRules.h"

#include <fmt/format.h>

namespace openblack::gui
{
namespace
{
std::u16string Ascii(std::string_view text)
{
	return {text.begin(), text.end()};
}
} // namespace

std::u16string room_box::TimeLimitText(uint32_t minutes)
{
	return Ascii(fmt::format("{}:{:02}", minutes / 60, minutes % 60));
}

std::vector<std::u16string>
room_box::PlayerConditionLines(const online::StartData& start,
                               const std::array<std::u16string, ecs::win_conditions::k_TypeCount>& names)
{
	std::vector<std::u16string> lines;
	for (size_t type = 0; type < start.targets.size(); ++type)
	{
		if (const auto& target = start.targets.at(type); target.has_value())
		{
			lines.insert(lines.begin(), names.at(type) + u" (" + Ascii(fmt::format("{}", *target)) + u")");
		}
	}
	return lines;
}

void room_box::PickMap(HostChoices& choices, std::span<const ecs::win_conditions::MapTemplate> templates,
                       std::string_view mapName)
{
	choices.limits = ecs::win_conditions::LimitsForMap(templates, mapName, choices.limits);
	choices.start.map = std::string(mapName);
	choices.targets = choices.limits.targets;
	for (size_t type = 0; type < choices.targets.size(); ++type)
	{
		if (choices.start.targets.at(type).has_value())
		{
			choices.start.targets.at(type) = choices.targets.at(type);
		}
	}
}

void room_box::Tick(HostChoices& choices, ecs::win_conditions::Type type, bool ticked)
{
	const auto index = static_cast<size_t>(type);
	choices.start.targets.at(index) = ticked ? std::optional(choices.targets.at(index)) : std::nullopt;
}

void room_box::StepTarget(HostChoices& choices, ecs::win_conditions::Type type, bool largeStep, bool up)
{
	const auto index = static_cast<size_t>(type);
	const auto step = largeStep ? choices.limits.rightSteps.at(index) : choices.limits.leftSteps.at(index);
	auto& target = choices.targets.at(index);
	target = ecs::win_conditions::AdjustTarget(target, up ? step : -step, choices.limits.least.at(index),
	                                           choices.limits.most.at(index));
	if (choices.start.targets.at(index).has_value())
	{
		choices.start.targets.at(index) = target;
	}
}

std::u16string room_box::Caption(std::u16string_view format, std::u16string_view player, std::u16string_view room,
                                 std::u16string_view map, std::u16string_view players)
{
	const std::array<std::u16string_view, 4> values {player, room, map, players};
	std::u16string caption;
	size_t next = 0;
	for (size_t i = 0; i < format.size(); ++i)
	{
		if (format.at(i) == u'%' && i + 1 < format.size() && next < values.size())
		{
			caption += values.at(next++);
			++i;
			continue;
		}
		caption += format.at(i);
	}
	return caption;
}

void room_box::StepTimeLimit(HostChoices& choices, bool largeStep, bool up)
{
	const auto step = largeStep ? ecs::win_conditions::k_TimeLimitLargeStep : ecs::win_conditions::k_TimeLimitSmallStep;
	choices.start.timeLimitMinutes = ecs::win_conditions::AdjustTimeLimit(choices.start.timeLimitMinutes, up ? step : -step);
}

} // namespace openblack::gui
