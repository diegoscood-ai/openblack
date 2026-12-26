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
#include <optional>

#include "ECS/WinConditions.h"

namespace openblack::ecs::components
{

/// On a player: where the god stands in a skirmish (game_end). A god that is out has lost: it had no temple. The game
/// counts a god out once, after which the god is finished. Both last until the game ends.
struct GameStanding
{
	/// The god is out of the game
	bool out {false};
	/// The game has counted the god out: its statistics, the boxes it opens and its computer mind stopped
	bool finished {false};
	/// The scores the game keeps every ten turns, for the graph of the conditions page: in a skirmish the god's share
	/// of the influence. The first is never written: the place goes up before each score, and once the last place is
	/// written every score moves down one place for the next
	static constexpr size_t k_ScoreHistoryCount = 500;
	std::array<float, k_ScoreHistoryCount> scoreHistory {};
	/// The place of the last score written, 0 before the first
	int32_t scoreHistoryIndex {0};
	/// The winning conditions of a network game the player has, by type: each counts from 0 towards its target as the
	/// player does the deed. None for a condition the game does not set, and every one in a game that is not a network
	/// game (raffclar's GameStanding::conditions)
	std::array<std::optional<win_conditions::Condition>, win_conditions::k_TypeCount> conditions {};
};

} // namespace openblack::ecs::components
