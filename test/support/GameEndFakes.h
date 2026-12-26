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
#include <vector>

#include "ECS/Systems/GameEndSystemInterface.h"

namespace openblack::test
{
/// The end of the game as a test sees it: it never ends, and each count given to a winning condition is kept, in order.
/// Inject it with Locator::gameEndSystem::emplace<CountingGameEnd>()
class CountingGameEnd final: public ecs::systems::GameEndSystemInterface
{
public:
	struct Count
	{
		std::optional<PlayerNames> player;
		ecs::win_conditions::Type type;
		int32_t amount;

		bool operator==(const Count&) const = default;
	};

	void ProcessTurn(uint32_t /*turn*/) override {}
	[[nodiscard]] bool IsDecided() const override { return false; }
	[[nodiscard]] std::vector<game_end::Event> TakeEvents() override { return {}; }
	[[nodiscard]] std::optional<PlayerNames> LastGodIn() override { return std::nullopt; }
	void Reset() override { counts.clear(); }
	void AddToCondition(std::optional<PlayerNames> player, ecs::win_conditions::Type type, int32_t amount) override
	{
		counts.push_back({.player = player, .type = type, .amount = amount});
	}
	void StartNetworkGame(std::span<const std::pair<ecs::win_conditions::Type, int32_t>> /*picks*/,
	                      uint32_t /*timeLimitMinutes*/) override
	{
	}
	[[nodiscard]] std::optional<uint32_t> TimeLimitTurn() const override { return std::nullopt; }

	std::vector<Count> counts;
};
} // namespace openblack::test
