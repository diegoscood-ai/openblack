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
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ECS/WinConditions.h"

// What the host's lobby chose for a network game, which every computer needs before the game starts: the map, the time
// limit and the winning conditions the host ticked, each with its target. The host sends them to each player as the
// player joins, so every computer starts the same game. Wiki: docs/wiki/online/README.md#the-start-game-data.
namespace openblack::online
{

/// The map a network game plays when the lobby names none
inline constexpr std::string_view k_DefaultMap = "mpm_2p_1";

struct StartData
{
	/// The map the host chose, by its name in the Online Maps folder; none when the lobby gave none
	std::optional<std::string> map;
	/// The time limit, in minutes
	uint32_t timeLimitMinutes {ecs::win_conditions::k_DefaultTimeLimitMinutes};
	/// Each condition's target when the host ticked it, none when it did not, in the order of the conditions
	std::array<std::optional<int32_t>, ecs::win_conditions::k_TypeCount> targets {};

	bool operator==(const StartData&) const = default;
};

/// The conditions every player gets at the start, in the order of the conditions: each one the host ticked, with its
/// target
[[nodiscard]] std::vector<std::pair<ecs::win_conditions::Type, int32_t>> ConditionPicks(const StartData& start);

/// The map's file in the game's folder: the one the lobby named in the Online Maps folder, else the default map
[[nodiscard]] std::filesystem::path MapFile(const StartData& start);

} // namespace openblack::online
