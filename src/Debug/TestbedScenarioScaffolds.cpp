/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The testbed's scenario of a scaffold founding a town: a scaffold of five set building away from every town, as a
// script's SET_ACTIVE sets it

#include <cstddef>
#include <cstdint>

#include <vector>

#include "TestbedScenarioRegistry.h"

using namespace openblack;
using namespace openblack::testbed_scenarios;

namespace
{
/// The village the scaffold comes from, and where the scaffold stands, 120 units east of it: further from every town
/// than a scaffold looks for one to build for
constexpr glm::vec2 k_Village {-70.0f, 30.0f};
constexpr glm::vec2 k_Scaffold {50.0f, 30.0f};
/// A small wood 40 units north east of the scaffold, well within a town's reach for its forests
constexpr glm::vec2 k_Wood {80.0f, 55.0f};
/// A town of the player's for a small civic building finished by its own builders: its centre, its storage pit with
/// the wood the building takes, and the creche being built between them
constexpr glm::vec2 k_SmallTownCentre {0.0f, 0.0f};
constexpr glm::vec2 k_SmallTownPit {-30.0f, 30.0f};
constexpr glm::vec2 k_PlannedCreche {20.0f, 25.0f};
constexpr uint32_t k_SmallTownWood = 3000;
constexpr size_t k_SmallTownCouples = 5;
constexpr float k_SmallTownSpacing = 3.0f;
} // namespace

void testbed_scenarios::AddScaffoldScenarios(std::vector<Scenario>& all)
{
	all.push_back({
	    .id = "building.scaffold_founds_town",
	    .name = "A scaffold of five founds a town",
	    .facet = Facet::Objects,
	    .description = "A village of the player's stands west of the middle, and a small wood of five beeches north east "
	                   "of the middle. A second after the start a scaffold standing for five scaffolds, of the village, is "
	                   "made 120 units east of it, far from every town, and a script's SET_ACTIVE sets it building at "
	                   "once where it stands.",
	    .expected = "A new town is founded where the scaffold stands: a village centre is laid out there, being built, "
	                "with the scaffold on its site, and a pile of wood appears beside it, the new town's temporary wood "
	                "store. The log's line for the scaffold says it built a TOWN_CENTRE for the new town, the new town's "
	                "number and its owner (the neutral player: a script's SET_ACTIVE names no player), that it took 1 "
	                "forest, the wood's, measured from its wood store, and where the wood store stands.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {{-100.0f, 0.0f}, {100.0f, 80.0f}}},
	    .commands = {{.kind = Command::Kind::ScaffoldSetActive, .delaySeconds = 1.0f, .point = k_Scaffold, .value = 5}},
	    .fixtures = {.villages = {{.at = k_Village, .huts = 2, .villagers = 2}},
	                 .trees = {{.type = TreeInfo::Beech, .at = k_Wood, .count = 5, .spread = 12.0f}}},
	});

	// A small civic building finished by the town's own builders: the first villager to take up the new building's
	// reaction sets out the small building's dance about it
	std::vector<ObjectSetup> town {
	    {.type = AbodeInfo::CelticTownCentre, .offset = k_SmallTownCentre},
	    // [setup] the wood the creche takes, in the town's store
	    {.type = AbodeInfo::CelticStoragePit, .offset = k_SmallTownPit, .storedWood = k_SmallTownWood},
	    // [setup] the creche as a plan of the town being built, with its site and nothing of it built
	    {.type = AbodeInfo::CelticCreche, .offset = k_PlannedCreche, .underConstruction = true},
	};
	for (size_t i = 0; i < k_SmallTownCouples; ++i)
	{
		const float x = (static_cast<float>(i) - (static_cast<float>(k_SmallTownCouples) * 0.5f)) * k_SmallTownSpacing;
		town.push_back({.type = VillagerInfo::CelticForesterMale, .offset = {x, 12.0f}, .joinTown = true});
		town.push_back({.type = VillagerInfo::CelticHousewifeFemale, .offset = {x, 9.0f}, .joinTown = true});
	}
	all.push_back({
	    .id = "building.small_building_dance",
	    .name = "A small building finished by its town's builders, and its dance",
	    .facet = Facet::Objects,
	    .description = "A Celtic town of the player's: its village centre, its storage pit holding the wood a creche "
	                   "takes, a creche planned and not yet built between them, and ten of its adults. Nothing more is "
	                   "done: the town's builders take the wood to the site and build the creche. Every building's life "
	                   "and site are logged every ten seconds. Run with -L game=debug.",
	    .expected = "Once the creche is finished, the first villager to take up its new building reaction sets out "
	                "the small building's dance about it (a game log line \"Dance N: made, type 4, about <the creche>\", "
	                "the creche being narrower than a large building), and the others join it or watch.",
	    .environment = {.dispenserGrid = false},
	    .framing = {.shot = Shot::Overview, .include = {k_SmallTownCentre, k_SmallTownPit, k_PlannedCreche}, .distance = 0.6f},
	    .objects = std::move(town),
	    .logBuildingsEvery = 10.0f,
	});
}
