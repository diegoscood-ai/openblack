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

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "ECS/GameEndRules.h"

namespace openblack::ecs::systems
{

/// The end of a skirmish (game_end): after every player's turn, a god with no temple is out and its creature goes, and
/// once one god at most is left the game is decided. The boxes that the player sees follow the events of the turns.
class GameEndSystemInterface
{
public:
	virtual ~GameEndSystemInterface() = default;

	/// After every player has taken its turn in this game turn: every ten turns the gods' scores, then the gods with no
	/// temple are out, and those now out are counted out
	virtual void ProcessTurn(uint32_t turn) = 0;
	/// The game is decided: one god at most is left
	[[nodiscard]] virtual bool IsDecided() const = 0;
	/// The gods counted out since last asked, in the order they were counted
	[[nodiscard]] virtual std::vector<game_end::Event> TakeEvents() = 0;
	/// The first god of the game that is not out, the winner once the game is decided; none when every god is out
	[[nodiscard]] virtual std::optional<PlayerNames> LastGodIn() = 0;
	/// A land loads: nothing is decided, and no event waits
	virtual void Reset() = 0;
	/// A winning condition of a player goes up by an amount, when the player has it: only a network game gives conditions,
	/// so in any other game nothing counts (raffclar's GameEndSystem::AddToCondition)
	virtual void AddToCondition(std::optional<PlayerNames> player, win_conditions::Type type, int32_t amount) = 0;
	/// A network game starts, once its map is loaded: every active player gets each condition the host picked, with the
	/// host's target and counting from 0, and the time limit in minutes becomes the turn at which it ends the game
	virtual void StartNetworkGame(std::span<const std::pair<win_conditions::Type, int32_t>> picks,
	                              uint32_t timeLimitMinutes) = 0;
	/// The turn at which the time limit ends the game: none until a network game starts, and again with each land
	[[nodiscard]] virtual std::optional<uint32_t> TimeLimitTurn() const = 0;
};

} // namespace openblack::ecs::systems
