/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "LandMaps.h"

#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "ECS/LandPrints.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/TerrainMaterial.h"
#include "Engine/GpuCommands.h"
#include "Locator.h"

using namespace openblack::ecs::systems;

void LandMaps::Build()
{
	BuildWith(Locator::modScripts::has_value() ? Locator::modScripts::value().FreshWaterRules() : mod_water::Rules {});
}

bool LandMaps::Ensure(const mod_water::Rules& rules, uint64_t riversToken)
{
	if (!LandMapsStale(_builds > 0, _rules, _riversToken, rules, riversToken))
	{
		return false;
	}
	// (a sync point only: the draw, which copies the maps, must not run meanwhile; logic and draw run in sequence on one
	// thread, so a call in the draw's phase is a call where the draw may read them, told)
	if (engine::gpu::CurrentPhase() == engine::gpu::Phase::Draw)
	{
		SPDLOG_LOGGER_WARN(spdlog::get("game"), "Mods: the land's maps made again while the frame draws");
	}
	// (only a load makes the streams, and the rules have no setting: as the game runs this is never expected, and is told)
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Mods: the land's maps rebuilt in play: {}",
	                   _builds == 0         ? "none made yet"
	                   : !(_rules == rules) ? "other river rules"
	                                        : "the streams changed");
	BuildWith(rules);
	return true;
}

void LandMaps::BuildWith(const mod_water::Rules& rules)
{
	if (!Locator::terrainSystem::has_value())
	{
		_maps = std::make_shared<const mod_nature_land::LandMaps>();
		return;
	}
	auto& island = Locator::terrainSystem::value();
	// the land's own reads (a cell off the land's blocks none), from the land's data alone: each cell's own material,
	// never the snow lying on it (terrain_material::LandAtCell, not PeekAtCell's 27 under snow), so a game played on and
	// one loaded make the same maps whatever the weather. (The maps' passes read the cells, their altitudes, the noise,
	// the countries and the materials' colours, none of them the cell's material; it is the land's own all the same)
	const mod_nature_land::LandReads reads {
	    .material = [&island](glm::u16vec2 at) { return terrain_material::LandAtCell(&island, at); },
	    .cell = [&island](glm::u16vec2 at) -> const lnd::LNDCell* {
		    return terrain_material::HasLandBlock(&island, at) ? &island.GetCell(at) : nullptr;
	    },
	    .altitude = [&island](const lnd::LNDCell& landCell) { return island.GetCellAltitude(landCell); },
	    .noise = [&island](glm::u16vec2 at) { return island.GetNoise(glm::u8vec2(at)); },
	    .heightAt = [&island](glm::vec2 place) { return island.GetHeightAt(place); },
	    .countries = island.GetCountries(),
	    .materials = island.GetMaterialInfo(),
	    .side = island.GetCellsPerSide(),
	};
	_rules = rules;
	_riversToken = land_prints::RiverBedsToken();
	_maps = std::make_shared<const mod_nature_land::LandMaps>(
	    mod_nature_land::LandMapsOf(reads, rules, land_prints::RiverBedTriangles(), land_prints::RiverChannelTriangles()));
	++_builds;
}
