/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// What a land's load does to the map script's globals: the game only puts the interact desire back; the land number
// and the influence multipliers stay as the last land left them until the new land's script sets them. And what it does
// to the things the scripts' variables hold: the variables keep them, and a thing of the land before is never found
// again on the new land, even where a new thing takes its place. And which loads restart the scripts

#include <cstdint>

#include <algorithm>
#include <array>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/Components/MapScriptGlobals.h"
#include "ECS/Registry.h"
#include "LandLoad.h"

using openblack::ecs::components::MapScriptGlobals;
using openblack::ecs::components::ResetForLandLoad;

TEST(LandLoadGlobals, TheGameStartsWithNoLandNumberAndBothMultipliersAtOne)
{
	const MapScriptGlobals globals;
	EXPECT_EQ(globals.landNumber, 0);
	EXPECT_EQ(globals.townInfluenceMultiplier, 1.0f);
	EXPECT_EQ(globals.playerInfluenceMultiplier, 1.0f);
	EXPECT_EQ(globals.interactDesire, 0.0f);
}

TEST(LandLoadGlobals, ALandsLoadKeepsTheLastLandsNumberAndMultipliers)
{
	// Land 3 as its script leaves it: SET_LAND_NUMBER(3), SET_TOWN_INFLUENCE_MULTIPLIER(0.5)
	MapScriptGlobals globals;
	globals.landNumber = 3;
	globals.townInfluenceMultiplier = 0.5f;
	globals.playerInfluenceMultiplier = 0.75f;

	ResetForLandLoad(globals);

	// until the next land's script sets its own, they are still Land 3's
	EXPECT_EQ(globals.landNumber, 3);
	EXPECT_EQ(globals.townInfluenceMultiplier, 0.5f);
	EXPECT_EQ(globals.playerInfluenceMultiplier, 0.75f);
}

TEST(LandLoadGlobals, ALandsLoadPutsTheInteractDesireBack)
{
	MapScriptGlobals globals;
	globals.interactDesire = 0.25f;
	globals.fireFlySpellRewardProbability.at(4) = 0.5f;

	ResetForLandLoad(globals);

	EXPECT_EQ(globals.interactDesire, 0.0f);
	// the firefly rewards are not reset between lands either
	EXPECT_EQ(globals.fireFlySpellRewardProbability.at(4), 0.5f);
}

TEST(LandLoadThings, AThingOfTheLastLandIsNotFoundOnTheNewLand)
{
	// A script variable holds a thing as the number the natives give it; the land's load empties the registry
	openblack::ecs::Registry registry;
	std::array<uint32_t, 3> held {};
	for (auto& variable : held)
	{
		variable = entt::to_integral(registry.Create());
	}

	registry.Reset();
	// the new land's things take the same places in the registry
	std::array<entt::entity, 3> made {};
	for (auto& thing : made)
	{
		thing = registry.Create();
	}

	for (const uint32_t variable : held)
	{
		const auto old = static_cast<entt::entity>(variable);
		EXPECT_FALSE(registry.Valid(old)) << variable;
		// one of the new things has the old thing's place, but not its number
		EXPECT_TRUE(std::ranges::any_of(made, [old](entt::entity thing) {
			return entt::to_entity(thing) == entt::to_entity(old);
		})) << variable;
		EXPECT_TRUE(std::ranges::none_of(made, [variable](entt::entity thing) { return entt::to_integral(thing) == variable; }))
		    << variable;
	}
	EXPECT_TRUE(std::ranges::all_of(made, [&registry](entt::entity thing) { return registry.Valid(thing); }));
}

TEST(LandLoadScripts, OnlyANewGameOrAPlaygroundsStartRestartsTheScripts)
{
	using openblack::land_load::ResetsFor;
	// the game's first land: a new game
	EXPECT_TRUE(ResetsFor(true, false).scripts);
	// a playground's start, first or not
	EXPECT_TRUE(ResetsFor(false, true).scripts);
	EXPECT_TRUE(ResetsFor(true, true).scripts);
	// a land change (LOAD_MAP) keeps the scripts and what they set
	EXPECT_FALSE(ResetsFor(false, false).scripts);
}

TEST(LandLoadScripts, OnlyANewGameOrAPlaygroundsStartStartsTheScriptProgramAgain)
{
	using openblack::land_load::ResetsFor;
	// the game's first land and a playground's start, first or not: the program is read again and auto-started
	EXPECT_TRUE(ResetsFor(true, false).program);
	EXPECT_TRUE(ResetsFor(false, true).program);
	EXPECT_TRUE(ResetsFor(true, true).program);
	// a land change keeps the running program, its tasks and globals
	EXPECT_FALSE(ResetsFor(false, false).program);
}

TEST(LandLoadScripts, OnlyANewGameMakesTheCameraAgain)
{
	using openblack::land_load::ResetsFor;
	EXPECT_TRUE(ResetsFor(true, false).newGame);
	EXPECT_TRUE(ResetsFor(true, true).newGame);
	// a playground's start is a new game of its own: the camera is made again, so its lens goes back
	EXPECT_TRUE(ResetsFor(false, true).newGame);
	// a land change keeps the camera
	EXPECT_FALSE(ResetsFor(false, false).newGame);
}

TEST(LandLoadTurns, TheMapsClearPutsTheTurnsBackToZeroBeforeTheLandsScript)
{
	using openblack::land_load::ResetsFor;
	using openblack::land_load::TurnBeforeLandScript;
	// a land change, a playground's start: the script runs at turn 0, whatever turn the last land had reached
	EXPECT_EQ(TurnBeforeLandScript(ResetsFor(false, false), 12345u), 0u);
	EXPECT_EQ(TurnBeforeLandScript(ResetsFor(false, true), 12345u), 0u);
	EXPECT_EQ(TurnBeforeLandScript(ResetsFor(true, true), 7u), 0u);
	// the campaign's first land has no clear: the turn is the game's start's
	EXPECT_EQ(TurnBeforeLandScript(ResetsFor(true, false), 0u), 0u);
	EXPECT_EQ(TurnBeforeLandScript(ResetsFor(true, false), 7u), 7u);
}

TEST(LandLoadTurns, TheMapsClearPutsTheLastAutosavesTurnBackToZero)
{
	using openblack::land_load::AutoSaveTurnBeforeLandScript;
	using openblack::land_load::ResetsFor;
	// a land change after an autosave: the new land waits the whole interval for its first
	EXPECT_EQ(AutoSaveTurnBeforeLandScript(ResetsFor(false, false), 12000u), 0u);
	EXPECT_EQ(AutoSaveTurnBeforeLandScript(ResetsFor(false, true), 12000u), 0u);
	// the campaign's first land has no clear
	EXPECT_EQ(AutoSaveTurnBeforeLandScript(ResetsFor(true, false), 7u), 7u);
}

TEST(LandLoadTemple, TheMapsClearPutsTheCreatureBackInTheTemple)
{
	using openblack::land_load::CreatureInTempleBeforeLandScript;
	using openblack::land_load::ResetsFor;
	// a script of the last land took it out: the new land has it in again
	EXPECT_TRUE(CreatureInTempleBeforeLandScript(ResetsFor(false, false), false));
	EXPECT_TRUE(CreatureInTempleBeforeLandScript(ResetsFor(false, true), false));
	EXPECT_TRUE(CreatureInTempleBeforeLandScript(ResetsFor(false, false), true));
	// the campaign's first land has no clear
	EXPECT_FALSE(CreatureInTempleBeforeLandScript(ResetsFor(true, false), false));
}

TEST(LandLoadScripts, EveryLoadButTheCampaignsFirstLandClearsTheMap)
{
	using openblack::land_load::ResetsFor;
	// the game's start loads the campaign's first map script with no clear
	EXPECT_FALSE(ResetsFor(true, false).mapClear);
	// a playground's start, first or not, loads its land through the map's clear, as does a land change
	EXPECT_TRUE(ResetsFor(true, true).mapClear);
	EXPECT_TRUE(ResetsFor(false, true).mapClear);
	EXPECT_TRUE(ResetsFor(false, false).mapClear);
}

TEST(LandLoadScripts, OnlyASavedGamesLoadDeletesTheComputerPlayers)
{
	using openblack::land_load::ResetsFor;
	using openblack::land_load::ResetsForSavedGame;
	// a saved game's load restarts the scripts with their program and clears the map, but is no new game
	constexpr auto load = ResetsForSavedGame();
	EXPECT_TRUE(load.scripts);
	EXPECT_TRUE(load.program);
	EXPECT_FALSE(load.newGame);
	EXPECT_TRUE(load.mapClear);
	EXPECT_FALSE(load.keepsTemple);
	// and it alone deletes every player's computer player: the others keep the minds for the next land
	EXPECT_TRUE(load.deletesComputerPlayers);
	EXPECT_FALSE(ResetsFor(true, false).deletesComputerPlayers);
	EXPECT_FALSE(ResetsFor(true, true).deletesComputerPlayers);
	EXPECT_FALSE(ResetsFor(false, true).deletesComputerPlayers);
	EXPECT_FALSE(ResetsFor(false, false).deletesComputerPlayers);
}
