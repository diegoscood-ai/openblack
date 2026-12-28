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

#include <array>
#include <list>
#include <unordered_map>
#include <vector>

#include <entt/entity/entity.hpp>

#include "ECS/Weather/Atmos.h"
#include "ECS/Weather/Climate.h"
#include "ECS/Weather/StormClouds.h"
#include "ECS/Weather/Storms.h"
#include "ECS/Weather/WeatherInfo.h"

namespace openblack::weather
{
/// What the weather keeps between turns (ecs::systems::WeatherSystemInterface owns it); the same initial values the
/// game starts with
struct State
{
	// the atmosphere grid (atmosSide cells a side, row by row along z: the original's 128, or a bigger land's own,
	// atmos::GridSideFor) and the ambient weather
	std::vector<WeatherInfo> atmosGrid =
	    std::vector<WeatherInfo>(static_cast<size_t>(atmos::k_GridSize) * static_cast<size_t>(atmos::k_GridSize));
	int32_t atmosSide {atmos::k_GridSize};
	WeatherInfo ambient {};
	uint8_t atmosFrame {1};

	// the climates, newest first, and the world's one
	std::list<climate::Climate> climates;
	climate::Climate* worldClimate {nullptr};
	bool climateSystem {true};
	bool stormCreation {true};
	int32_t lastDay {0};
	uint32_t lastSeason {0};
	uint32_t season {0};
	int32_t nextClimateId {1};

	// the storms, newest first (a new storm goes at the head), their clouds and the lightning callbacks
	std::list<storms::Storm> storms;
	storms::StormId nextStormId {1};
	storms::LightningCallback forkCallback;
	storms::LightningCallback sheetCallback;
	std::unordered_map<storms::StormId, std::vector<storm_clouds::Puff>> puffs;

	// the weather things (entities with components::WeatherThing), newest first
	std::list<entt::entity> things;
};
} // namespace openblack::weather
