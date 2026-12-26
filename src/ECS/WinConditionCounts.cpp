/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The counts the world gives the winning conditions of a network game, each where the game gives it. They are kept here,
// out of the files whose random draws the trace reads by line, so that those files keep every draw on its line.

#include "ECS/Components/Transform.h"
#include "ECS/Effects/Alignment.h"
#include "ECS/Registry.h"
#include "ECS/Systems/GameEndSystemInterface.h"
#include "ECS/Trees.h"
#include "ECS/Villager/VillagerBirth.h"
#include "ECS/Villager/VillagerDeath.h"
#include "ECS/Villager/VillagerDisciple.h"
#include "ECS/WinConditions.h"
#include "Locator.h"

namespace openblack::ecs
{

void villager::CountConverted(std::optional<PlayerNames> before, std::optional<PlayerNames> after)
{
	if (const auto by = win_conditions::ConvertingPlayer(before, after); by.has_value() && Locator::gameEndSystem::has_value())
	{
		Locator::gameEndSystem::value().AddToCondition(by, win_conditions::Type::VillagersConverted, 1);
	}
}

void villager::VillagerDeadEatenByCreature(entt::entity villager, DeathReason reason, std::optional<PlayerNames> killer,
                                           float amount, int drop)
{
	VillagerDead(villager, reason, killer, amount, drop);
	if (killer.has_value() && Locator::gameEndSystem::has_value())
	{
		Locator::gameEndSystem::value().AddToCondition(killer, win_conditions::Type::CreatureKillVillagers, 1);
	}
}

void villager::CountBorn(std::optional<PlayerNames> player)
{
	if (player.has_value() && Locator::gameEndSystem::has_value())
	{
		Locator::gameEndSystem::value().AddToCondition(player, win_conditions::Type::VillagersBornInTown, 1);
	}
}

void CountTreeGrown(entt::entity tree)
{
	// The player of most influence at the new tree counts a tree grown for its winning condition, but the neutral player
	// (only in a network game, for a player given that condition)
	if (tree == entt::null || !Locator::gameEndSystem::has_value())
	{
		return;
	}
	const auto& at = Locator::entitiesRegistry::value().Get<const components::Transform>(tree);
	if (const auto most = effects::alignment::MostInfluentialPlayer(at.position); most != PlayerNames::NEUTRAL)
	{
		Locator::gameEndSystem::value().AddToCondition(most, win_conditions::Type::GrowTrees, 1);
	}
}

void CountTreeGrownBy(PlayerNames player)
{
	if (Locator::gameEndSystem::has_value())
	{
		Locator::gameEndSystem::value().AddToCondition(player, win_conditions::Type::GrowTrees, 1);
	}
}

} // namespace openblack::ecs
