/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "StartData.h"

namespace openblack::online
{

std::vector<std::pair<ecs::win_conditions::Type, int32_t>> ConditionPicks(const StartData& start)
{
	std::vector<std::pair<ecs::win_conditions::Type, int32_t>> picks;
	for (size_t i = 0; i < start.targets.size(); ++i)
	{
		if (start.targets.at(i).has_value())
		{
			picks.emplace_back(static_cast<ecs::win_conditions::Type>(i), *start.targets.at(i));
		}
	}
	return picks;
}

std::filesystem::path MapFile(const StartData& start)
{
	return std::filesystem::path("Online Maps") / (std::string(start.map.value_or(std::string(k_DefaultMap))) + ".map");
}

} // namespace openblack::online
