/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The testbed's scenarios of a creature that goes to the places of its map of the land: a hill and the walk round its
// ridge, and a beach by the lake where it sits

#include <cstddef>

#include <vector>

#include "3D/FlatLand.h"
#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
using Kind = Command::Kind;

/// The testbed's lake, from the middle of the map
constexpr glm::vec2 k_Lake = flat_land::k_LakeCentre - flat_land::k_MapMiddle;

CreatureSetup Explorer(glm::vec2 offset)
{
	return {.label = "explorer",
	        .species = CreatureType::Tiger,
	        .offset = offset,
	        .facingDegrees = 0.0f,
	        .phase = 3,
	        .needs = {.energy = 1.0f, .exhaustion = 0.0f, .dehydration = 0.0f, .poo = 0.0f, .life = 1.0f}};
}

/// The game's table rows of the actions, as a script's CREATURE_DO_ACTION gives them
constexpr size_t k_GoToHillAndWalkAlongRidge = 27;
constexpr size_t k_SitDownOnBeach = 218;
constexpr size_t k_DrinkFromTheSea = 55;
constexpr size_t k_ThrowInTheSea = 42;

/// A script tells the creature to do the action, done to the scenario's first object
Command Do(size_t action, float delay)
{
	return {.kind = Kind::ScriptDoAction, .creature = 0, .delaySeconds = delay, .value = action, .object = 0};
}
} // namespace

void testbed_scenarios::AddCreatureExplorationScenarios(std::vector<Scenario>& all)
{
	const glm::vec2 hillStart {-200.0f, -80.0f};
	all.push_back({
	    .id = "creature.explore_hill_ridge",
	    .name = "Goes to a hill and walks along its ridge",
	    .facet = Facet::Movement,
	    .description =
	        "A script tells a tiger to go to a hill and walk along its ridge. The testbed is flat, so every region of "
	        "80 metres is a hill. The tiger prefers a region that it did not go into: the region west of its "
	        "own.",
	    .expected = "It walks west to the highest cell of the next region and stops within three times its height. Then "
	                "it walks round a circle of 15 metres about that cell, to eight points one after the other.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {hillStart + glm::vec2 {-120.0f, -40.0f}, hillStart + glm::vec2 {40.0f, 60.0f}}},
	    .creatures = {Explorer(hillStart)},
	    .objects = {{.type = MobileStaticInfo::Rock, .offset = hillStart + glm::vec2 {6.0f, 0.0f}}},
	    .commands = {Do(k_GoToHillAndWalkAlongRidge, 1.0f)},
	});
	const glm::vec2 beachStart {k_Lake.x + 40.0f, k_Lake.y - flat_land::k_LakeHalfExtent.y - 70.0f};
	all.push_back({
	    .id = "creature.sit_on_beach",
	    .name = "Sits down on the beach",
	    .facet = Facet::Movement,
	    .description = "A script tells a tiger south of the lake to sit down on the beach. Its map of the land gives the "
	                   "first water cell of the nearest region with water.",
	    .expected = "It smiles and walks to a clear place on the bank near that water cell, turns to face the water and "
	                "sits down for 10 to 25 seconds, then stands up.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {beachStart + glm::vec2 {-80.0f, -20.0f}, beachStart + glm::vec2 {40.0f, 140.0f}}},
	    .creatures = {Explorer(beachStart)},
	    .objects = {{.type = MobileStaticInfo::Rock, .offset = beachStart + glm::vec2 {6.0f, 0.0f}}},
	    .commands = {Do(k_SitDownOnBeach, 1.0f)},
	});
	all.push_back({
	    .id = "creature.drink_from_the_sea",
	    .name = "Drinks from the sea",
	    .facet = Facet::Movement,
	    .description = "A script tells a tiger south of the lake to drink from the sea. The land has no water point, so it "
	                   "goes to the nearest coast of its map and turns to the sea nearest to that coast.",
	    .expected = "It walks to the coast, turns to face the water, plays its drinking clip and drinks. A save during the "
	                "plan writes it with the game's steps and its load takes it up again.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {beachStart + glm::vec2 {-80.0f, -20.0f}, beachStart + glm::vec2 {40.0f, 140.0f}}},
	    .creatures = {Explorer(beachStart)},
	    .commands = {Do(k_DrinkFromTheSea, 1.0f)},
	});
	const glm::vec2 throwStart {k_Lake.x, k_Lake.y - flat_land::k_LakeHalfExtent.y - 70.0f};
	all.push_back({
	    .id = "objects.throw_in_the_sea",
	    .name = "Throws a ball into the sea",
	    .facet = Facet::Objects,
	    .description = "A grown tiger south of the lake with a ball beside it. A script tells it to throw the ball into "
	                   "the sea.",
	    .expected = "It picks up the ball, walks to the nearest coast with a playful face, stops two of its heights "
	                "short of it and throws the ball out into the nearest water.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview,
	                .include = {throwStart + glm::vec2 {-80.0f, -20.0f}, throwStart + glm::vec2 {40.0f, 140.0f}}},
	    .creatures = {Explorer(throwStart)},
	    .objects = {{.type = MobileObjectInfo::Ball, .offset = throwStart + glm::vec2 {10.0f, -10.0f}}},
	    .commands = {Do(k_ThrowInTheSea, 1.0f)},
	});
}
