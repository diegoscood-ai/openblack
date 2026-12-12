/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "CreatureFightLook.h"

#include "Creature/CreatureLayers.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureFight.h"
#include "ECS/Registry.h"

namespace openblack::ecs
{
using components::CreatureFighting;

creature_fight::SetUpLook fight_look::SetUpLookOf(const Registry& registry, entt::entity creature)
{
	using creature_fight::SetUpStep;
	using Phase = creature_turn_to_face::Turn::Phase;
	const auto* fighting = registry.Valid(creature) ? registry.TryGet<const CreatureFighting>(creature) : nullptr;
	if (fighting == nullptr)
	{
		return creature_fight::SetUpLook::About;
	}
	creature_fight::SetUpLookFacts facts {.starter = fighting->madeArena};
	const auto turn = fighting->faceTurn.phase;
	const bool turnUnderWay = turn != Phase::Idle && turn != Phase::Done;
	switch (fighting->stage)
	{
	case CreatureFighting::Stage::FaceOff:
		facts.step = SetUpStep::FaceOff;
		facts.orderTurn = fighting->faceOffTurns == creature_fight::k_FaceOffOrderTurn;
		facts.ownTurnUnderWay = turnUnderWay;
		facts.orderedDone = turn == Phase::Done;
		break;
	case CreatureFighting::Stage::Taunt:
	{
		facts.step = SetUpStep::Taunt;
		const auto* animation = registry.TryGet<const components::CreatureAnimation>(creature);
		facts.orderedDone = fighting->played && (animation == nullptr || !creature_layers::IsPlaying(animation->body));
		break;
	}
	case CreatureFighting::Stage::Point:
		facts.step = SetUpStep::Point;
		break;
	case CreatureFighting::Stage::Approach:
		facts.step = SetUpStep::Approach;
		break;
	case CreatureFighting::Stage::Ready:
		facts.step = SetUpStep::Ready;
		facts.orderedDone = true;
		break;
	case CreatureFighting::Stage::Square:
		facts.step = SetUpStep::Square;
		facts.orderTurn = fighting->faceOffTurns == creature_fight::k_SquareOrderTurn;
		facts.ownTurnUnderWay = turnUnderWay;
		// told to start its duel, it is doing that step, which has no look
		facts.orderedDone = turn == Phase::Done && !fighting->played;
		break;
	default:
		break;
	}
	return creature_fight::SetUpLookOf(facts);
}
} // namespace openblack::ecs
