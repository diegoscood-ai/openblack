/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ComputerPlayerStart.h"

#include <algorithm>

#include "Creature/CreatureMindFileBody.h"

namespace openblack::computer_player
{

void SwitchOn(ecs::components::ComputerPlayer& player, bool on)
{
	player.switchedOn = on;
}

void Pause(ecs::components::ComputerPlayer& player, bool paused)
{
	player.paused = paused;
}

bool DueToStart(const ecs::components::ComputerPlayer& player)
{
	return player.switchedOn && !player.paused && !player.started;
}

bool HeldByWideScreen(bool wideScreenOn, bool handMovedByScript)
{
	return wideScreenOn && !handMovedByScript;
}

bool GetsCreature(const StartFacts& facts)
{
	return facts.temple && facts.pen && !facts.creature && facts.skirmish && !facts.network;
}

bool TakesSize(const ecs::components::ComputerPlayer& player, const StartFacts& facts)
{
	return !facts.local && facts.creature && player.creatureLike.has_value() && facts.localCreature;
}

bool LearnsMiracles(const StartFacts& facts)
{
	return !facts.local && facts.creature && !facts.creatureScripted && facts.computerPlayer;
}

CreatureType SpeciesFor(uint32_t roll)
{
	return creature_mind_body::SpeciesFromRow(roll).value_or(CreatureType::GiantApe);
}

float SizeLike(float localDrawnSize, float addedShare)
{
	// The game's floating point unit runs at a float's precision: the sum and then the product each round to a float
	return (addedShare + k_SmallestShareOfSize) * localDrawnSize;
}

std::vector<MagicType> MiraclesToLearn(const CanCast& canCast, bool temple)
{
	std::vector<MagicType> learnt;
	if (!temple)
	{
		return learnt;
	}
	for (size_t index = 1; index < canCast.size(); ++index)
	{
		const auto type = static_cast<MagicType>(index);
		if (canCast.at(index) || std::ranges::find(k_AlwaysKnown, type) != k_AlwaysKnown.end())
		{
			learnt.push_back(type);
		}
	}
	return learnt;
}

namespace
{
StartFacts FactsOf(const World& world, PlayerNames player)
{
	const auto local = world.LocalPlayer();
	const auto creature = world.Creature(player);
	return {
	    .local = player == local,
	    .computerPlayer = world.IsComputerPlayer(player),
	    .temple = world.HasTemple(player),
	    .pen = world.Pen(player).has_value(),
	    .creature = creature.has_value(),
	    .creatureScripted = creature.has_value() && world.ScriptControls(*creature),
	    .skirmish = world.Skirmish(),
	    .network = world.NetworkGame(),
	    .localCreature = world.Creature(local).has_value(),
	};
}
} // namespace

void Start(World& world, PlayerNames player, ecs::components::ComputerPlayer& state)
{
	state.started = true;
	// Its hand is put at its temple, or at the fixed place without one
	world.PlaceHand(player, world.TemplePlace(player).value_or(k_HandStartWithoutTemple));
	// A player with a temple but no creature gets a creature of a random species at the pen of the temple
	if (GetsCreature(FactsOf(world, player)))
	{
		const auto species = SpeciesFor(world.GameRand(k_SpeciesChoices));
		world.MakeCreature(player, species, *world.Pen(player));
	}
	// The creature that the player has now, also a creature made above, gets its size and its miracles
	const auto facts = FactsOf(world, player);
	const auto creature = world.Creature(player);
	if (!creature.has_value())
	{
		return;
	}
	if (TakesSize(state, facts))
	{
		const auto localSize = world.DrawnSize(*world.Creature(world.LocalPlayer()));
		world.SetSize(*creature, SizeLike(localSize, world.GameFloatRand(k_MostAddedShare)));
	}
	if (LearnsMiracles(facts))
	{
		for (const auto miracle : MiraclesToLearn(world.Miracles(player), facts.temple))
		{
			world.Teach(*creature, miracle);
		}
	}
}

} // namespace openblack::computer_player
