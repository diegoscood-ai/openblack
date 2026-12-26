/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <optional>

#include <gtest/gtest.h>

#include "3D/MapCoords.h"
#include "ECS/Components/Transform.h"
#include "ECS/MapPlace.h"
#include "ECS/Registry.h"

using namespace openblack;
using openblack::ecs::components::Transform;

namespace
{
entt::entity Placed(ecs::Registry& registry, glm::vec3 position)
{
	const auto thing = registry.Create();
	registry.Assign<Transform>(thing, Transform {.position = position, .rotation = glm::mat3(1.0f), .scale = glm::vec3(1.0f)});
	return thing;
}
} // namespace

TEST(MapPlace, AThingPutAtAMapPositionKeepsItWhileItStaysThere)
{
	// map units whose metres read back one unit up: the kept place is the one it was put at
	const map_coords::MapCoords units {.x = 11971054, .z = 17355420, .altitude = 0.0f};
	ASSERT_NE(map_coords::ToFixed(map_coords::ToMetres(units.x)), units.x);
	ecs::Registry registry;
	const auto thing = Placed(registry, {map_coords::ToMetres(units.x), 21.0f, map_coords::ToMetres(units.z)});
	EXPECT_FALSE(ecs::map_place::KeptOf(registry, thing).has_value());
	ecs::map_place::Keep(registry, thing, units);
	EXPECT_EQ(ecs::map_place::KeptOf(registry, thing), units);
	// moved, it is where it stands again
	registry.Get<Transform>(thing).position.x += 1.0f;
	EXPECT_FALSE(ecs::map_place::KeptOf(registry, thing).has_value());
}

// The height a land script's thing keeps: a marker its position's own; a mobile static of the rock's class the height its
// command raised it by (Land 1's Throwing Stones boulder, 10.18 above the land on its pillar); every other thing 0, as
// the game's switch sets it (docs/wiki/scripts/map-script-reader.md, the switch and the position)
TEST(MapPlace, AMarkerKeepsItsPositionsHeight)
{
	EXPECT_EQ(ecs::map_place::ScriptHeight(true, false, 7.25f, std::nullopt), 7.25f);
}

TEST(MapPlace, ARockClassMobileStaticKeepsTheHeightItsCommandRaisedItBy)
{
	EXPECT_EQ(ecs::map_place::ScriptHeight(false, true, 0.0f, 10.184691f), 10.184691f);
}

TEST(MapPlace, AMobileStaticNotOfTheRocksClassKeepsNoHeight)
{
	EXPECT_EQ(ecs::map_place::ScriptHeight(false, false, 0.0f, 4.4f), 0.0f);
}

TEST(MapPlace, ATreeOrAnAbodeKeepsNoHeight)
{
	// a tree or an abode a land script made: no marker, no mobile static, nothing raised by its command
	EXPECT_EQ(ecs::map_place::ScriptHeight(false, false, 0.0f, std::nullopt), 0.0f);
	EXPECT_EQ(ecs::map_place::ScriptHeight(false, false, 3.0f, std::nullopt), 0.0f);
}

TEST(MapPlace, AThingWithNoMetresKeepsNothing)
{
	ecs::Registry registry;
	const auto thing = registry.Create();
	ecs::map_place::Keep(registry, thing, {.x = 1, .z = 2, .altitude = 0.0f});
	EXPECT_FALSE(ecs::map_place::KeptOf(registry, thing).has_value());
}
