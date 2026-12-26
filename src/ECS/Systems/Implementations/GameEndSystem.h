/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "ECS/GameEndRules.h"
#include "ECS/Systems/GameEndSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{

class GameEndSystem final: public GameEndSystemInterface
{
public:
	/// In the game's own world
	GameEndSystem();
	/// In a world of its own, and whether the game is a skirmish, as tests give them
	GameEndSystem(std::unique_ptr<game_end::World> world, bool skirmish);
	~GameEndSystem() override;

	void ProcessTurn(uint32_t turn) override;
	[[nodiscard]] bool IsDecided() const override { return _state.decided; }
	[[nodiscard]] std::vector<game_end::Event> TakeEvents() override;
	[[nodiscard]] std::optional<PlayerNames> LastGodIn() override;
	void Reset() override;
	void AddToCondition(std::optional<PlayerNames> player, win_conditions::Type type, int32_t amount) override;
	void StartNetworkGame(std::span<const std::pair<win_conditions::Type, int32_t>> picks, uint32_t timeLimitMinutes) override;
	[[nodiscard]] std::optional<uint32_t> TimeLimitTurn() const override { return _timeLimitTurn; }

private:
	[[nodiscard]] bool Skirmish() const;

	std::unique_ptr<game_end::World> _world;
	/// None: the game's own, the registry's context
	std::optional<bool> _skirmish;
	game_end::State _state;
	std::vector<game_end::Event> _events;
	std::optional<uint32_t> _timeLimitTurn;
};

} // namespace openblack::ecs::systems
