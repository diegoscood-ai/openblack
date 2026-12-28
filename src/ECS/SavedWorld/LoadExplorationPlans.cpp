/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <optional>
#include <vector>

#include <glm/vec2.hpp>

#include "Creature/CreatureDrink.h"
#include "Creature/CreatureExplorationAgendas.h"
#include "ECS/SavedWorldLoad.h"

using namespace openblack;
using namespace openblack::ecs;

std::optional<std::vector<creature_mind::Step>> saved_world_load::SitDownOnBeachAgendaOf(const gamesave::KeptCreaturePlan& plan)
{
	constexpr uint32_t k_SitDownOnBeach = 218;
	constexpr size_t k_TurnAt = 1;
	if (plan.action != k_SitDownOnBeach || !ForcedPlanOf(plan).has_value())
	{
		return std::nullopt;
	}
	// the steps the save keeps are those from the one it is at; a step done is not written again
	const auto saved = [&plan](size_t step) -> const gamesave::AgendaStep* {
		return step >= plan.current ? &plan.steps[step - plan.current] : nullptr;
	};
	glm::vec2 place(0.0f);
	float within = 0.0f;
	if (const auto* walk = saved(0); walk != nullptr)
	{
		place = {walk->point[0], walk->point[2]};
		within = walk->real;
	}
	glm::vec2 sea(0.0f);
	if (const auto* turn = saved(k_TurnAt); turn != nullptr)
	{
		sea = {turn->point[0], turn->point[2]};
	}
	// the sit for its saved seconds, drawn as the plan was made
	auto agenda = creature_exploration::SitDownOnBeach(place, sea, within, [](uint32_t) { return 0U; });
	agenda.back().seconds = plan.steps.back().real;
	return agenda;
}

std::optional<std::vector<creature_mind::Step>>
saved_world_load::DrinkFromTheSeaAgendaOf(const gamesave::KeptCreaturePlan& plan)
{
	constexpr uint32_t k_DrinkFromTheSea = 55;
	constexpr uint32_t k_MoveToPosStep = 8;
	constexpr uint32_t k_TurnToFacePosStep = 7;
	constexpr uint32_t k_WalkAndTurnSteps = 4;
	if (plan.action != k_DrinkFromTheSea || plan.steps.empty() || !ForcedPlanOf(plan).has_value())
	{
		return std::nullopt;
	}
	// four steps walk and turn to the sea; three either walk or turn, as the first of them the save keeps says (once
	// past it, the steps left are the same either way)
	const bool walks = plan.count == k_WalkAndTurnSteps || plan.current > 0 || plan.steps.front().action == k_MoveToPosStep;
	const bool turns =
	    plan.count == k_WalkAndTurnSteps || (plan.current == 0 && plan.steps.front().action == k_TurnToFacePosStep);
	creature_drink::Place place;
	float within = 0.0f;
	if (walks)
	{
		place.walkTo = glm::vec2(0.0f);
		if (plan.current == 0)
		{
			const auto& walk = plan.steps.front();
			place.walkTo = glm::vec2(walk.point[0], walk.point[2]);
			place.walkHeight = walk.point[1];
			within = walk.real;
		}
	}
	if (turns)
	{
		place.sea = glm::vec2(0.0f);
		const size_t turnAt = walks ? 1 : 0;
		if (plan.current <= turnAt)
		{
			const auto& turn = plan.steps[turnAt - plan.current];
			place.sea = glm::vec2(turn.point[0], turn.point[2]);
			place.seaHeight = turn.point[1];
		}
	}
	return creature_drink::Drink(place, within);
}
