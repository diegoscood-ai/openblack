/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <algorithm>
#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <gtest/gtest.h>

#include "3D/LandIslandInterface.h"
#include "ModPlants.h"
#include "ModPlantsLand.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack::mod_plants;

namespace
{
Kind Made(std::string_view name, std::string_view grounds, std::string_view near, int64_t density)
{
	std::string error;
	auto kind = MakeKind("plants", name, "assets/" + std::string(name), "", grounds, near, density, 500, 1500, error);
	EXPECT_TRUE(kind.has_value()) << error;
	return kind.value_or(Kind {});
}

constexpr uint32_t k_Grass = 18;
constexpr uint32_t k_WetSand = 8;
constexpr uint32_t k_CoastalCoast = k_ModSdkGroundCoast | (3U << k_ModSdkAmbientShift);
} // namespace

TEST(ModPlants, AKindsGroundsAndConditionsAreTheGamesOwn)
{
	const auto grass = Made("grass_1", "grass\nwet_grass", "", 40);
	EXPECT_EQ(grass.id, "plants:grass_1");
	EXPECT_TRUE(grass.grounds.test(18));
	EXPECT_TRUE(grass.grounds.test(19));
	EXPECT_FALSE(grass.grounds.test(7));
	EXPECT_FLOAT_EQ(grass.least, 0.5f);
	EXPECT_FLOAT_EQ(grass.most, 1.5f);
	const auto shell = Made("shell", "sand\nwet_sand", "coast\njungle", 2);
	EXPECT_TRUE(shell.nearCoast);
	EXPECT_TRUE(shell.nearAmbients.test(4));
	std::string error;
	EXPECT_FALSE(MakeKind("plants", "x", "assets/x", "", "meadow", "", 1, 1, 1, error).has_value());
	EXPECT_EQ(error, "plants:x: the game has no ground meadow");
	EXPECT_FALSE(MakeKind("plants", "x", "assets/x", "", "grass", "beach", 1, 1, 1, error).has_value());
	EXPECT_NE(error.find("the game has no condition beach"), std::string::npos);
}

TEST(ModPlants, AKindGrowsOnItsGroundsAndWhereAnyOfItsConditionsHolds)
{
	const auto grass = Made("grass_1", "grass", "", 1);
	EXPECT_TRUE(Grows(grass, k_Grass, 0));
	EXPECT_FALSE(Grows(grass, k_WetSand, 0));
	const auto alga = Made("alga", "wet_sand", "coast", 1);
	EXPECT_FALSE(Grows(alga, k_WetSand, 0));
	EXPECT_TRUE(Grows(alga, k_WetSand, k_ModSdkGroundCoast));
	const auto rushes = Made("rushes", "grass", "water\ncoastal", 1);
	EXPECT_TRUE(Grows(rushes, k_Grass, k_ModSdkGroundWater));
	EXPECT_TRUE(Grows(rushes, k_Grass, 3U << k_ModSdkAmbientShift));
	EXPECT_FALSE(Grows(rushes, k_Grass, 4U << k_ModSdkAmbientShift));
	EXPECT_FALSE(Grows(rushes, 99, k_CoastalCoast));
}

TEST(ModPlants, ACellGrowsTheSamePlantsEveryTimeInsideItWithinTheirHeights)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 10), Made("alga", "wet_sand", "coast", 3)};
	std::vector<Plant> first;
	PlantsOf({190, 260}, kinds, k_Grass, 0, 1.0f, first);
	ASSERT_EQ(first.size(), 10u);
	for (const auto& plant : first)
	{
		EXPECT_EQ(plant.kind, 0u);
		EXPECT_GE(plant.position.x, 1900.0f);
		EXPECT_LT(plant.position.x, 1910.0f);
		EXPECT_GE(plant.position.y, 2600.0f);
		EXPECT_LT(plant.position.y, 2610.0f);
		EXPECT_GE(plant.height, 0.5f);
		EXPECT_LE(plant.height, 1.5f);
		EXPECT_GE(plant.turn, 0.0f);
		EXPECT_LT(plant.turn, 1.0f);
	}
	std::vector<Plant> again;
	PlantsOf({190, 260}, kinds, k_Grass, 0, 1.0f, again);
	ASSERT_EQ(again.size(), first.size());
	EXPECT_EQ(again[3].position, first[3].position);
	EXPECT_EQ(again[3].shade, first[3].shade);
	// another cell, other places
	std::vector<Plant> other;
	PlantsOf({191, 260}, kinds, k_Grass, 0, 1.0f, other);
	ASSERT_EQ(other.size(), 10u);
	EXPECT_NE(other[0].position.x - 10.0f, first[0].position.x);
	// a kind grows the same plants whatever its place among the kinds
	const std::vector<Kind> turned {kinds[1], kinds[0]};
	std::vector<Plant> swapped;
	PlantsOf({190, 260}, turned, k_Grass, 0, 1.0f, swapped);
	ASSERT_EQ(swapped.size(), 10u);
	EXPECT_EQ(swapped[0].kind, 1u);
	EXPECT_EQ(swapped[0].position, first[0].position);
}

TEST(ModPlants, EachPlantsPickIsAHashOfItsOwnSpreadOverZeroToOne)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 200)};
	std::vector<Plant> plants;
	PlantsOf({30, 40}, kinds, k_Grass, 0, 1.0f, plants);
	ASSERT_EQ(plants.size(), 200u);
	size_t below = 0;
	for (const auto& plant : plants)
	{
		EXPECT_GE(plant.pick, 0.0f);
		EXPECT_LT(plant.pick, 1.0f);
		below += plant.pick < 0.5f ? 1 : 0;
	}
	// about half below a half, so thinning to a share keeps about that share
	EXPECT_GT(below, 70u);
	EXPECT_LT(below, 130u);
	// the same every time
	std::vector<Plant> again;
	PlantsOf({30, 40}, kinds, k_Grass, 0, 1.0f, again);
	EXPECT_FLOAT_EQ(again[17].pick, plants[17].pick);
}

TEST(ModPlants, EachPlantLeansByItsOwnHashWithinTheMostLean)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 50)};
	std::vector<Plant> plants;
	PlantsOf({30, 40}, kinds, k_Grass, 0, 1.0f, plants);
	ASSERT_EQ(plants.size(), 50u);
	bool leant = false;
	for (const auto& plant : plants)
	{
		EXPECT_LE(std::abs(plant.lean.x), k_MostLean);
		EXPECT_LE(std::abs(plant.lean.y), k_MostLean);
		leant = leant || plant.lean != plants[0].lean;
	}
	// not all the same, and the same every time
	EXPECT_TRUE(leant);
	std::vector<Plant> again;
	PlantsOf({30, 40}, kinds, k_Grass, 0, 1.0f, again);
	ASSERT_EQ(again.size(), plants.size());
	EXPECT_EQ(again[7].lean, plants[7].lean);
}

TEST(ModPlants, AKindGrowsOnlyOnGroundNoSteeperThanItsMaxSlope)
{
	// flat; a rise of 1 over the metre along x (45 degrees); 0.6 along x and 0.8 along z, 1 the steepest way
	EXPECT_FLOAT_EQ(SlopeDegrees({2.0f, 2.0f}, {2.0f, 2.0f}), 0.0f);
	EXPECT_NEAR(SlopeDegrees({2.0f, 3.0f}, {2.0f, 2.0f}), 45.0f, 1e-4f);
	EXPECT_NEAR(SlopeDegrees({2.0f, 1.4f}, {2.0f, 2.8f}), 45.0f, 1e-4f);
	std::string error;
	const auto gentle = MakeKind("plants", "g", "assets/g", "", "grass", "", 1, 1, 1, error, false, false, false, 30);
	ASSERT_TRUE(gentle.has_value()) << error;
	EXPECT_TRUE(GrowsOnSlope(*gentle, 29.9f));
	EXPECT_TRUE(GrowsOnSlope(*gentle, 30.0f));
	EXPECT_FALSE(GrowsOnSlope(*gentle, 45.0f));
	// by default, any slope
	const auto any = Made("grass_1", "grass", "", 1);
	EXPECT_TRUE(GrowsOnSlope(any, 89.0f));
}

TEST(ModPlants, DarkGroundIsGreyToBlackOrBrown)
{
	// black, dark grey and dark earth, a brown and a dark reddish brown are dark ground
	EXPECT_TRUE(DarkGround(10, 10, 12));
	EXPECT_TRUE(DarkGround(70, 66, 60));
	EXPECT_TRUE(DarkGround(120, 80, 40));
	EXPECT_TRUE(DarkGround(110, 60, 30));
	// grass, sand, a light grey stone and snow are not
	EXPECT_FALSE(DarkGround(80, 140, 50));
	EXPECT_FALSE(DarkGround(220, 200, 150));
	EXPECT_FALSE(DarkGround(150, 150, 150));
	EXPECT_FALSE(DarkGround(240, 240, 250));
	// a dark green is not brown, and a saturated dark one is not grey
	EXPECT_FALSE(DarkGround(30, 80, 20));
	// a kind's rule and saturation from its definition
	std::string error;
	const auto bush = MakeKind("plants", "b", "assets/b", "", "earth", "", 1, 1, 1, error, false, false, false, 90, true, 60);
	ASSERT_TRUE(bush.has_value()) << error;
	EXPECT_TRUE(bush->darkGround);
	EXPECT_FLOAT_EQ(bush->saturation, 0.6f);
	EXPECT_FALSE(Made("grass_1", "grass", "", 1).darkGround);
	EXPECT_FLOAT_EQ(Made("grass_1", "grass", "", 1).saturation, 1.0f);
}

TEST(ModPlants, GreenGroundIsAYellowGreenToGreenTextureOfSomeSaturation)
{
	// Land 1's two grass textures and its two green earth ones, by their mean colours
	EXPECT_TRUE(GreenGround({0.345f, 0.384f, 0.118f}));
	EXPECT_TRUE(GreenGround({0.392f, 0.431f, 0.196f}));
	EXPECT_TRUE(GreenGround({0.302f, 0.322f, 0.090f}));
	EXPECT_TRUE(GreenGround({0.443f, 0.451f, 0.153f}));
	// and its green heath, its heather (the Japanese skirmish land's too)
	EXPECT_TRUE(GreenGround({0.294f, 0.286f, 0.071f}));
	// its brown earth, hard earth, sand, a rock and its grey-green mossy rock are not, nor a brown heather
	EXPECT_FALSE(GreenGround({0.659f, 0.525f, 0.302f}));
	EXPECT_FALSE(GreenGround({0.455f, 0.353f, 0.192f}));
	EXPECT_FALSE(GreenGround({0.749f, 0.596f, 0.420f}));
	EXPECT_FALSE(GreenGround({0.424f, 0.416f, 0.298f}));
	EXPECT_FALSE(GreenGround({0.353f, 0.357f, 0.243f}));
	EXPECT_FALSE(GreenGround({0.459f, 0.357f, 0.216f}));
	// nor snow, black or a blue
	EXPECT_FALSE(GreenGround({0.87f, 0.87f, 0.86f}));
	EXPECT_FALSE(GreenGround({0.0f, 0.0f, 0.0f}));
	EXPECT_FALSE(GreenGround({0.1f, 0.2f, 0.8f}));
}

TEST(ModPlants, AKindGrowsOnTheShareOfACellDrawnWithItsGrounds)
{
	constexpr uint32_t k_Earth = 5;
	constexpr uint32_t k_SolidRock = 15;
	const auto grass = Made("grass_1", "grass", "", 10);
	// drawn with its terrain material alone, as Grows
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = k_Grass}), 1.0f);
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = k_Earth}), 0.0f);
	// a rock cell drawn 60% with grass grows 60% of the grass; a grass cell drawn 25% with rock, 75%
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = k_SolidRock, .drawn = k_Grass, .drawnShare = 0.6f}), 0.6f);
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = k_Grass, .drawn = k_SolidRock, .drawnShare = 0.25f}), 0.75f);
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = k_Grass, .drawn = k_Grass, .drawnShare = 0.25f}), 1.0f);
	// so its plants
	const std::vector<Kind> kinds {grass};
	std::vector<Plant> plants;
	Around around;
	around.fill({.material = k_SolidRock, .drawn = k_Grass, .drawnShare = 0.5f});
	PlantsOf({10, 10}, kinds, around, 1.0f, plants);
	EXPECT_EQ(plants.size(), 5u);
	// a kind of green ground grows only on its grounds' green materials
	std::string error;
	const auto green =
	    MakeKind("plants", "g", "assets/g", "", "earth", "", 10, 1, 1, error, false, false, false, 90, k_GreenGroundColour);
	ASSERT_TRUE(green.has_value()) << error;
	EXPECT_TRUE(green->greenGround);
	EXPECT_FALSE(green->darkGround);
	EXPECT_FLOAT_EQ(ShareOf(*green, {.material = k_Earth, .green = true}), 1.0f);
	EXPECT_FLOAT_EQ(ShareOf(*green, {.material = k_Earth}), 0.0f);
	EXPECT_FLOAT_EQ(ShareOf(*green, {.material = k_Earth, .drawn = k_Earth, .drawnShare = 0.3f, .drawnGreen = true}), 0.3f);
	// a material of a ground the game has not (the Japanese skirmish land's are all 7967) counts as its ground where green
	EXPECT_FLOAT_EQ(ShareOf(*green, {.material = 7967, .green = true}), 1.0f);
	EXPECT_FLOAT_EQ(ShareOf(*green, {.material = 7967}), 0.0f);
	EXPECT_FLOAT_EQ(ShareOf(grass, {.material = 7967, .green = true}), 0.0f);
	// a mesh may be of green ground too, not of dark
	const auto mesh =
	    MakeKind("plants", "m", "", "assets/m", "earth", "", 1, 1, 1, error, false, false, false, 90, k_GreenGroundColour);
	ASSERT_TRUE(mesh.has_value()) << error;
	EXPECT_TRUE(mesh->greenGround);
	EXPECT_FALSE(
	    MakeKind("plants", "d", "", "assets/d", "earth", "", 1, 1, 1, error, false, false, false, 90, k_DarkGroundColour)
	        ->darkGround);
}

TEST(ModPlants, AnUprightSpritesShapeIsAPlaneABillboardOrTwoOrThreePlanesCrossed)
{
	EXPECT_EQ(ShapeOf("plane"), k_PlaneShape);
	EXPECT_EQ(ShapeOf("billboard"), k_BillboardShape);
	EXPECT_EQ(ShapeOf("cross"), k_CrossShape);
	EXPECT_EQ(ShapeOf("cross3"), k_Cross3Shape);
	EXPECT_FALSE(ShapeOf("round").has_value());
	std::string error;
	const auto make = [&error](std::string_view texture, std::string_view mesh, bool flat, int64_t shape) {
		return MakeKind("plants", "k", texture, mesh, "earth", "", 1, 1, 1, error, flat, false, shape).value_or(Kind {});
	};
	EXPECT_EQ(make("assets/k", "", false, k_PlaneShape).planes, 1);
	EXPECT_EQ(make("assets/k", "", false, k_CrossShape).planes, 2);
	EXPECT_EQ(make("assets/k", "", false, k_Cross3Shape).planes, 3);
	EXPECT_FALSE(make("assets/k", "", false, k_Cross3Shape).billboard);
	EXPECT_TRUE(make("assets/k", "", false, k_BillboardShape).billboard);
	EXPECT_EQ(make("assets/k", "", false, k_BillboardShape).planes, 1);
	// a flat sprite and a mesh have no planes
	EXPECT_EQ(make("assets/k", "", true, k_CrossShape).planes, 1);
	EXPECT_EQ(make("", "assets/k", false, k_CrossShape).planes, 1);
	// a group's shape setting
	const auto plane = make("assets/k", "", false, k_PlaneShape);
	const auto crossed = Adjusted(plane, {.billboard = false, .planes = 3}, false);
	EXPECT_EQ(crossed.planes, 3);
	EXPECT_FALSE(crossed.billboard);
	EXPECT_EQ(Adjusted(make("assets/k", "", true, k_PlaneShape), {.planes = 2}, false).planes, 1);
}

TEST(ModPlants, AKindNearFreshWaterKeepsAllItsPlantsWithinHalfItsReachOfTheWaterlineThenFewerToNone)
{
	EXPECT_FLOAT_EQ(WaterlineShare(0.0f, 8.0f), 1.0f);
	EXPECT_FLOAT_EQ(WaterlineShare(4.0f, 8.0f), 1.0f);
	EXPECT_FLOAT_EQ(WaterlineShare(6.0f, 8.0f), 0.5f);
	EXPECT_FLOAT_EQ(WaterlineShare(8.0f, 8.0f), 0.0f);
	EXPECT_FLOAT_EQ(WaterlineShare(12.0f, 8.0f), 0.0f);
	// a kind without the rule
	EXPECT_FLOAT_EQ(WaterlineShare(50.0f, 0.0f), 1.0f);
}

TEST(ModPlants, TheWaterlineIsTheEdgeOrCornerOfTheNearestFreshWaterNeighbour)
{
	Around around;
	around.fill(Ground {.freshWater = 10.0f});
	// a fresh-water cell itself
	around[4].freshWater = 0.0f;
	EXPECT_FLOAT_EQ(WaterlineDistance({0.5f, 0.5f}, around), 0.0f);
	// the water to the west (-x): the distance along x to the cell's west edge
	around.fill(Ground {.freshWater = 10.0f});
	around[3].freshWater = 0.0f;
	EXPECT_NEAR(WaterlineDistance({0.25f, 0.5f}, around), 2.5f, 1e-5f);
	EXPECT_NEAR(WaterlineDistance({0.9f, 0.1f}, around), 9.0f, 1e-5f);
	// and across the north-east (+x, +z) corner too: to the corner
	around[8].freshWater = 0.0f;
	EXPECT_NEAR(WaterlineDistance({0.7f, 0.6f}, around), 5.0f, 1e-5f);
	// none beside: the cell's own distance less a cell
	around.fill(Ground {.freshWater = 22.0f});
	EXPECT_FLOAT_EQ(WaterlineDistance({0.5f, 0.5f}, around), 12.0f);
}

TEST(ModPlants, TheReedsStandInABandAlongTheWater)
{
	std::string error;
	const auto reed = MakeKind("plants", "r", "assets/r", "", "grass", "", 400, 1, 1, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, {}, 8);
	ASSERT_TRUE(reed.has_value()) << error;
	// a grass cell with the water to its west
	Around around;
	around.fill(Ground {.material = k_Grass, .freshWater = 10.0f});
	around[0].freshWater = 0.0f;
	around[3].freshWater = 0.0f;
	around[6].freshWater = 0.0f;
	std::vector<Plant> plants;
	PlantsOf({100, 100}, std::span(&*reed, 1), around, 1.0f, plants);
	const auto within = [&plants](float least, float most) {
		return std::ranges::count_if(plants, [least, most](const Plant& plant) {
			const float metres = plant.position.x - 1000.0f;
			return metres >= least && metres < most;
		});
	};
	// every plant within 8 m of the water, all of the first 4 m's (about 160) kept and about half of 4 to 8 m's
	EXPECT_EQ(within(8.0f, 10.0f), 0);
	EXPECT_GT(within(0.0f, 4.0f), 130);
	EXPECT_LT(within(4.0f, 8.0f), within(0.0f, 4.0f));
	EXPECT_GT(within(4.0f, 8.0f), 50);
}

TEST(ModPlants, ARiverBedsWaterlineIsItsOwnTrianglesEdgeNotItsCells)
{
	// a bed 4 m wide along z, from x 1000 to 1004, over the cells x 100 (its triangles two, as land_prints gives them)
	const std::vector<glm::vec2> corners {{1000.0f, 990.0f}, {1004.0f, 990.0f},  {1004.0f, 1030.0f},
	                                      {1000.0f, 990.0f}, {1004.0f, 1030.0f}, {1000.0f, 1030.0f}};
	const auto index = RiverBedIndexOf(corners);
	EXPECT_EQ(index.triangles.size(), 2u);
	EXPECT_FLOAT_EQ(DistanceToRiverBed(index, {1002.0f, 1005.0f}), 0.0f);
	EXPECT_NEAR(DistanceToRiverBed(index, {1007.0f, 1005.0f}), 3.0f, 1e-4f);
	EXPECT_NEAR(DistanceToRiverBed(index, {995.0f, 1005.0f}), 5.0f, 1e-4f);
	// none within a cell around: far
	EXPECT_FLOAT_EQ(DistanceToRiverBed(index, {1040.0f, 1005.0f}), k_FarFromFreshWater);
	// a cell beside a bed's cell: no waterline of its own from the cells, the bed decides
	Around around;
	around.fill(Ground {.freshWater = 10.0f});
	around[3] = Ground {.freshWater = 0.0f, .riverBed = true};
	EXPECT_FLOAT_EQ(WaterlineDistance({0.5f, 0.5f}, around), k_FarFromFreshWater);
	// the bed's own cell too, where the bed covers only part of it
	around[4] = Ground {.freshWater = 0.0f, .riverBed = true};
	EXPECT_FLOAT_EQ(WaterlineDistance({0.5f, 0.5f}, around), k_FarFromFreshWater);
	// a lake's cell beside it still is the lake's waterline
	around[5] = Ground {.freshWater = 0.0f};
	EXPECT_NEAR(WaterlineDistance({0.75f, 0.5f}, around), 2.5f, 1e-5f);
}

TEST(ModPlants, TheReedsStandInABandAlongARiverBedsEdge)
{
	std::string error;
	const auto reed = MakeKind("plants", "r", "assets/r", "", "grass", "", 400, 1, 1, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, {}, 8);
	ASSERT_TRUE(reed.has_value()) << error;
	// the cell 100, 100 (x 1000 to 1010), a bed over its first 2 m and over the cells to its west
	const std::vector<glm::vec2> corners {{990.0f, 990.0f}, {1002.0f, 990.0f},  {1002.0f, 1020.0f},
	                                      {990.0f, 990.0f}, {1002.0f, 1020.0f}, {990.0f, 1020.0f}};
	const auto index = RiverBedIndexOf(corners);
	Around around;
	around.fill(Ground {.material = k_Grass, .freshWater = 10.0f});
	for (const size_t i : {0U, 3U, 6U, 4U})
	{
		around.at(i).freshWater = 0.0f;
		around.at(i).riverBed = true;
	}
	std::vector<Plant> plants;
	PlantsOf(
	    {100, 100}, std::span(&*reed, 1), around, 1.0f, [&index](glm::vec2 place) { return DistanceToRiverBed(index, place); },
	    plants);
	const auto within = [&plants](float least, float most) {
		return std::ranges::count_if(plants, [least, most](const Plant& plant) {
			const float metres = plant.position.x - 1002.0f;
			return metres >= least && metres < most;
		});
	};
	// on the bed itself all kept (the footprints keep them off it as they are drawn), then all within 4 m of its edge,
	// fewer to 8 m and none past
	EXPECT_GT(within(0.0f, 4.0f), 130);
	EXPECT_GT(within(4.0f, 8.0f), 40);
	EXPECT_LT(within(4.0f, 8.0f), within(0.0f, 4.0f));
	EXPECT_EQ(within(8.0f, 10.0f), 0);
	// without the beds' distance the cell would keep none of them (its waterline far)
	std::vector<Plant> without;
	PlantsOf({100, 100}, std::span(&*reed, 1), around, 1.0f, without);
	EXPECT_TRUE(without.empty());
}

TEST(ModPlants, AKindNearFreshWaterGrowsOnlyOnCellsThatNearALakeOrARiver)
{
	std::string error;
	const auto reed = MakeKind("plants", "r", "assets/r", "", "grass", "", 4, 1, 1, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, {}, 15);
	ASSERT_TRUE(reed.has_value()) << error;
	EXPECT_FLOAT_EQ(reed->nearFreshWater, 15.0f);
	EXPECT_FLOAT_EQ(ShareOf(*reed, {.material = k_Grass, .freshWater = 10.0f}), 1.0f);
	EXPECT_FLOAT_EQ(ShareOf(*reed, {.material = k_Grass, .freshWater = 0.0f}), 1.0f);
	// a cell two away along a row: its nearest edge 10 m from the water, within the 15
	EXPECT_FLOAT_EQ(ShareOf(*reed, {.material = k_Grass, .freshWater = 20.0f}), 1.0f);
	EXPECT_FLOAT_EQ(ShareOf(*reed, {.material = k_Grass, .freshWater = 30.0f}), 0.0f);
	// a cell with no fresh water read near it
	EXPECT_FLOAT_EQ(ShareOf(*reed, {.material = k_Grass}), 0.0f);
	// a kind without the rule grows whatever the water
	EXPECT_FLOAT_EQ(ShareOf(Made("grass_1", "grass", "", 1), {.material = k_Grass}), 1.0f);
}

TEST(ModPlants, AFootprintsTriangleIsAtNoDistanceInsideAndAtItsNearestEdgeOutside)
{
	// a right triangle, either way round
	const PrintTriangle triangle {.a = {0.0f, 0.0f}, .b = {4.0f, 0.0f}, .c = {0.0f, 4.0f}};
	const PrintTriangle reversed {.a = {0.0f, 0.0f}, .b = {0.0f, 4.0f}, .c = {4.0f, 0.0f}};
	EXPECT_FLOAT_EQ(DistanceToTriangle({1.0f, 1.0f}, triangle), 0.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({1.0f, 1.0f}, reversed), 0.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({2.0f, -3.0f}, triangle), 3.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({-3.0f, -4.0f}, triangle), 5.0f);
	// beyond the long edge, along its normal
	EXPECT_NEAR(DistanceToTriangle({3.0f, 3.0f}, triangle), std::sqrt(2.0f), 1e-5f);
}

TEST(ModPlants, ThePlantsRiseSmoothlyAcrossTheMarginFromNoneOnAFootprint)
{
	EXPECT_FLOAT_EQ(FootprintRamp(0.0f, 4.0f), 0.0f);
	EXPECT_FLOAT_EQ(FootprintRamp(2.0f, 4.0f), 0.5f);
	EXPECT_FLOAT_EQ(FootprintRamp(1.0f, 4.0f), 0.15625f);
	EXPECT_FLOAT_EQ(FootprintRamp(4.0f, 4.0f), 1.0f);
	EXPECT_FLOAT_EQ(FootprintRamp(9.0f, 4.0f), 1.0f);
	// no margin: none on the footprint, all off it
	EXPECT_FLOAT_EQ(FootprintRamp(0.0f, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(FootprintRamp(0.1f, 0.0f), 1.0f);
}

namespace
{
// The footprints' field the plants read before their shares were their own: each 2 m texel about the camera stamped
// with its centre's distance to the nearest triangle as a share of the margin, 0 to 255 (the field's code, kept here as
// the reference the shares are checked against)
std::vector<uint8_t> OldField(std::span<const PrintTriangle> triangles, glm::vec2 origin, int side, float texel, float margin)
{
	std::vector<uint8_t> distances(static_cast<size_t>(side) * static_cast<size_t>(side), 255);
	for (const auto& triangle : triangles)
	{
		const glm::vec2 low = glm::min(glm::min(triangle.a, triangle.b), triangle.c) - margin;
		const glm::vec2 high = glm::max(glm::max(triangle.a, triangle.b), triangle.c) + margin;
		const auto first = glm::max(glm::ivec2(glm::floor((low - origin) / texel)), glm::ivec2(0));
		const auto last = glm::min(glm::ivec2(glm::floor((high - origin) / texel)), glm::ivec2(side - 1));
		for (int z = first.y; z <= last.y; ++z)
		{
			for (int x = first.x; x <= last.x; ++x)
			{
				const glm::vec2 centre = origin + ((glm::vec2(x, z) + 0.5f) * texel);
				const float share = std::min(DistanceToTriangle(centre, triangle) / margin, 1.0f);
				auto& stored = distances[(static_cast<size_t>(z) * static_cast<size_t>(side)) + static_cast<size_t>(x)];
				stored = std::min(stored, static_cast<uint8_t>(std::lround(share * 255.0f)));
			}
		}
	}
	return distances;
}

std::vector<glm::vec2> CornersOf(std::span<const PrintTriangle> triangles)
{
	std::vector<glm::vec2> corners;
	for (const auto& triangle : triangles)
	{
		corners.insert(corners.end(), {triangle.a, triangle.b, triangle.c});
	}
	return corners;
}
} // namespace

// A plant's share of the footprints, from the triangles near its cell only, is what the field about the camera gave at
// its place, within the field's rounding (a 255th): a town's houses and a field, and a river's banks
TEST(ModPlants, APlantsFootprintsShareFromItsCellsTrianglesIsWhatTheWholeFieldGaveThere)
{
	const std::vector<PrintTriangle> town {
	    {.a = {110.0f, 210.0f}, .b = {122.0f, 210.0f}, .c = {110.0f, 222.0f}},
	    {.a = {122.0f, 210.0f}, .b = {122.0f, 222.0f}, .c = {110.0f, 222.0f}},
	    {.a = {131.0f, 205.0f}, .b = {140.5f, 207.0f}, .c = {133.0f, 216.0f}},
	    {.a = {150.0f, 230.0f}, .b = {178.0f, 231.0f}, .c = {149.0f, 262.0f}},
	    {.a = {178.0f, 231.0f}, .b = {177.0f, 263.0f}, .c = {149.0f, 262.0f}},
	};
	const std::vector<PrintTriangle> banks {
	    {.a = {100.0f, 270.0f}, .b = {190.0f, 276.0f}, .c = {100.0f, 274.0f}},
	    {.a = {190.0f, 276.0f}, .b = {190.0f, 280.0f}, .c = {100.0f, 274.0f}},
	};
	constexpr float k_Margin = 4.0f;
	constexpr float k_Texel = 2.0f;
	constexpr int k_Side = 48;
	const glm::vec2 origin {96.0f, 196.0f};
	const auto townCorners = CornersOf(town);
	const auto bankCorners = CornersOf(banks);
	for (const auto& [triangles, corners] :
	     {std::pair {std::span<const PrintTriangle>(town), std::span<const glm::vec2>(townCorners)},
	      std::pair {std::span<const PrintTriangle>(banks), std::span<const glm::vec2>(bankCorners)}})
	{
		const auto field = OldField(triangles, origin, k_Side, k_Texel, k_Margin);
		size_t onPrints = 0;
		for (int z = 0; z < k_Side; ++z)
		{
			for (int x = 0; x < k_Side; ++x)
			{
				const glm::vec2 centre = origin + ((glm::vec2(x, z) + 0.5f) * k_Texel);
				// the triangles its 10 m cell takes, within the margin of the cell
				const glm::vec2 cell = glm::floor(centre / 10.0f) * 10.0f;
				std::vector<PrintTriangle> near;
				TrianglesNear(corners, cell - k_Margin, cell + 10.0f + k_Margin, near);
				const float share = FootprintDistanceShare(centre, near, k_Margin);
				const auto stored = field[(static_cast<size_t>(z) * k_Side) + static_cast<size_t>(x)];
				EXPECT_NEAR(share * 255.0f, static_cast<float>(stored), 0.5f + 1e-3f) << centre.x << ", " << centre.y;
				onPrints += stored == 0 ? 1U : 0U;
			}
		}
		EXPECT_GT(onPrints, 10u);
	}
	// off every triangle's margin, and with none near, all kept; with no margin none on a footprint and all off it
	EXPECT_FLOAT_EQ(FootprintDistanceShare({300.0f, 300.0f}, town, k_Margin), 1.0f);
	EXPECT_FLOAT_EQ(FootprintDistanceShare({115.0f, 215.0f}, {}, k_Margin), 1.0f);
	EXPECT_FLOAT_EQ(FootprintDistanceShare({115.0f, 215.0f}, town, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(FootprintDistanceShare({124.0f, 215.0f}, town, 0.0f), 1.0f);
}

// A cell takes only the triangles within the margin of it
// A patch's edge: along a line from a cell of all of a kind's share into one of a tenth, then on into a cell that does
// not grow it, the share kept and the plants' size fall with no step at the cells' edges, to nothing at the last
TEST(ModPlants, APatchsShareAndSizeFallSmoothlyAcrossTheCellsEdgesToNothing)
{
	// a row of cells along x: 1, 1, 0.1, then none
	const std::array<float, 5> row {1.0f, 1.0f, 0.1f, 0.0f, 0.0f};
	const auto sharesOf = [&row](int cell) {
		std::array<float, 9> shares {};
		for (int dz = -1; dz <= 1; ++dz)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				shares.at(static_cast<size_t>(((dz + 1) * 3) + dx + 1)) = row.at(static_cast<size_t>(cell + dx));
			}
		}
		return shares;
	};
	const auto kept = [&](float x) {
		const int cell = static_cast<int>(std::floor(x));
		const auto shares = sharesOf(cell);
		std::array<bool, 9> grows {};
		for (size_t i = 0; i < grows.size(); ++i)
		{
			grows.at(i) = shares.at(i) > 0.0f;
		}
		const glm::vec2 inCell(x - static_cast<float>(cell), 0.5f);
		return shares[4] > 0.0f ? BorderShare(inCell, grows) * BlendedShare(inCell, shares) : 0.0f;
	};
	float before = kept(1.5f);
	EXPECT_FLOAT_EQ(before, 1.0f);
	for (float x = 1.5f; x < 3.0f; x += 0.01f)
	{
		const float now = kept(x + 0.01f);
		// falling, and never by a step
		EXPECT_LE(now, before + 1.0e-5f) << x;
		EXPECT_LT(before - now, 0.05f) << x;
		before = now;
	}
	// across the edge into the tenth's cell the same on both sides
	EXPECT_NEAR(kept(1.9999f), kept(2.0001f), 1.0e-3f);
	EXPECT_NEAR(kept(1.9999f), 0.55f, 1.0e-3f);
	// and to nothing at the edge of the cell that does not grow it
	EXPECT_NEAR(kept(2.9999f), 0.0f, 1.0e-3f);
	// the plants smaller as their share falls, whole at all of it
	EXPECT_NEAR(PatchSize(1.0f), 1.0f, 1.0e-6f);
	EXPECT_LT(PatchSize(0.5f), PatchSize(0.8f));
	EXPECT_NEAR(PatchSize(0.0f), 0.35f, 1.0e-6f);
}

// The patches' noise leads the density: the same at a place whatever the cell asks, running on with no step, with gaps
// and hearts over a land, and wider for a denser kind
TEST(ModPlants, ThePatchesNoiseRunsOnAcrossCellsWithGapsAndHearts)
{
	float before = PatchNoise({0.0f, 50.0f}, 16.0f, 7);
	size_t gaps = 0;
	size_t hearts = 0;
	for (float x = 0.05f; x < 400.0f; x += 0.05f)
	{
		const float now = PatchNoise({x, 50.0f}, 16.0f, 7);
		EXPECT_LT(std::abs(now - before), 0.02f) << x;
		before = now;
		gaps += PatchDensity(now) == 0.0f ? 1U : 0U;
		hearts += PatchDensity(now) == 1.0f ? 1U : 0U;
	}
	EXPECT_GT(gaps, 100u);
	EXPECT_GT(hearts, 100u);
	EXPECT_EQ(PatchNoise({123.0f, 45.0f}, 16.0f, 7), PatchNoise({123.0f, 45.0f}, 16.0f, 7));
	EXPECT_NE(PatchNoise({123.0f, 45.0f}, 16.0f, 7), PatchNoise({123.0f, 45.0f}, 16.0f, 8));
	auto grass = Made("grass_1", "grass", "", 40);
	auto shrub = Made("bush_1", "grass", "", 1);
	EXPECT_GT(PatchMetres(grass, 16.0f), PatchMetres(shrub, 16.0f));
}

// A plant's biome reads the land's colour as the land draws it: its cell's four corners blended across the cell, so
// across a cell's edge it runs on with no step (user, 2026-12-16: the grass's clumps showed as squares)
TEST(ModPlants, TheColourABiomeIsReadByRunsOnAcrossACellsEdgeAsTheLandDrawsIt)
{
	const auto uniform = [](uint8_t r, uint8_t g, uint8_t b) {
		openblack::LandMaterialInfo material;
		for (int i = 0; i < openblack::LandMaterialInfo::k_SmallSize * openblack::LandMaterialInfo::k_SmallSize; ++i)
		{
			material.small.insert(material.small.end(), {r, g, b});
		}
		return material;
	};
	const std::vector<openblack::LandMaterialInfo> materials {uniform(255, 0, 0), uniform(0, 255, 0)};
	const auto drawnAs = [](size_t index) {
		return openblack::mod_ground::DrawnMaterials {.firstShare = 1.0f, .firstIndex = index, .secondIndex = index};
	};
	// a row of corners along x: red, green, red, red
	const std::array<size_t, 4> row {0, 1, 0, 0};
	const auto aroundOf = [&](int cell) {
		Around around;
		for (int dz = -1; dz <= 1; ++dz)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				around.at(static_cast<size_t>(((dz + 1) * 3) + dx + 1)).painted =
				    drawnAs(row.at(static_cast<size_t>(cell + dx)));
			}
		}
		return around;
	};
	const glm::vec2 world(105.0f, 105.0f);
	const auto first = aroundOf(1);
	const auto second = aroundOf(2);
	// the first cell green at its own corner, red at the next; the second red; half way between the two
	EXPECT_EQ(BlendedColour(glm::vec2(0.0f, 0.5f), world, second, materials), glm::vec3(1.0f, 0.0f, 0.0f));
	EXPECT_EQ(BlendedColour(glm::vec2(0.0f, 0.5f), world, first, materials), glm::vec3(0.0f, 1.0f, 0.0f));
	EXPECT_EQ(BlendedColour(glm::vec2(0.5f, 0.5f), world, first, materials), glm::vec3(0.5f, 0.5f, 0.0f));
	// the same on either side of the cells' edge
	EXPECT_EQ(BlendedColour(glm::vec2(1.0f, 0.3f), world, first, materials),
	          BlendedColour(glm::vec2(0.0f, 0.3f), world, second, materials));
	// none where a corner is off the land
	auto off = first;
	off.at(8).painted.reset();
	EXPECT_FALSE(BlendedColour(glm::vec2(0.5f, 0.5f), world, off, materials).has_value());
}

// A kind's plants made a few candidates at a time are those made at once, in the same order
TEST(ModPlants, AKindsPlantsMadeInPartsAreThoseMadeAtOnce)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 40), Made("grass_2", "grass", "", 25)};
	Around around;
	around.fill({.material = k_Grass});
	for (size_t k = 0; k < kinds.size(); ++k)
	{
		std::vector<Plant> whole;
		EXPECT_TRUE(PlantsOf({30, 40}, kinds, around, 1.0f, {}, whole, 0.0f, k));
		ASSERT_GT(whole.size(), 4u);
		std::vector<Plant> parts;
		uint32_t next = 0;
		size_t calls = 1;
		while (!PlantsOf({30, 40}, kinds, around, 1.0f, {}, parts, 0.0f, k, &next, 3))
		{
			++calls;
		}
		EXPECT_GT(calls, 2u);
		EXPECT_EQ(next, 0u);
		ASSERT_EQ(parts.size(), whole.size());
		for (size_t i = 0; i < whole.size(); ++i)
		{
			EXPECT_EQ(parts[i].position, whole[i].position);
			EXPECT_EQ(parts[i].height, whole[i].height);
			EXPECT_EQ(parts[i].pick, whole[i].pick);
		}
	}
}

TEST(ModPlants, ACellTakesTheTrianglesWithinTheMarginOfItOnly)
{
	const std::vector<glm::vec2> corners {{100.0f, 100.0f}, {104.0f, 100.0f}, {100.0f, 104.0f},
	                                      {200.0f, 200.0f}, {204.0f, 200.0f}, {200.0f, 204.0f}};
	std::vector<PrintTriangle> near;
	// the cell from 108 to 118: the first triangle's box is 4 m from it, within a margin of 4, not of 3
	TrianglesNear(corners, glm::vec2(108.0f) - 4.0f, glm::vec2(118.0f) + 4.0f, near);
	ASSERT_EQ(near.size(), 1u);
	EXPECT_EQ(near[0].a, glm::vec2(100.0f, 100.0f));
	near.clear();
	TrianglesNear(corners, glm::vec2(108.0f) - 3.0f, glm::vec2(118.0f) + 3.0f, near);
	EXPECT_TRUE(near.empty());
}

TEST(ModPlants, NoSpriteTakesANearWhiteDrawingsColour)
{
	// white and pale grey drawings are near white; the grass, sand and a light stone are not
	EXPECT_TRUE(NearWhite(255, 255, 255));
	EXPECT_TRUE(NearWhite(230, 225, 210));
	EXPECT_FALSE(NearWhite(88, 98, 30));
	EXPECT_FALSE(NearWhite(191, 152, 107));
	EXPECT_FALSE(NearWhite(160, 160, 160));
}

TEST(ModPlants, AGroupsSettingsAdjustItsKindsAsDefined)
{
	std::string error;
	const auto defined =
	    MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, true, false, 90, false, 100, "grass");
	ASSERT_TRUE(defined.has_value()) << error;
	EXPECT_EQ(defined->group, "grass");
	// nothing set: as defined
	const auto same = Adjusted(*defined, {}, true);
	EXPECT_FLOAT_EQ(same.density, 40.0f);
	EXPECT_FLOAT_EQ(same.most, 1.5f);
	EXPECT_TRUE(same.tinted);
	// half the density, a fifth taller, 30 degrees at most, no tint, greyer, facing the camera
	const auto set = Adjusted(
	    *defined, {.density = 50, .size = 120, .maxSlope = 30, .tint = false, .saturation = 40, .billboard = true}, true);
	EXPECT_FLOAT_EQ(set.density, 20.0f);
	EXPECT_FLOAT_EQ(set.least, 0.6f);
	EXPECT_FLOAT_EQ(set.most, 1.8f);
	EXPECT_FLOAT_EQ(set.maxSlope, 30.0f);
	EXPECT_FALSE(set.tinted);
	EXPECT_FLOAT_EQ(set.saturation, 0.4f);
	EXPECT_TRUE(set.billboard);
	// set again from the definition, not from the adjusted kind; a tint only with a tint picture
	const auto twice = Adjusted(*defined, {.density = 50}, true);
	EXPECT_FLOAT_EQ(twice.density, 20.0f);
	const auto plain = Made("flower", "grass", "", 2);
	EXPECT_FALSE(Adjusted(plain, {.tint = true}, false).tinted);
	EXPECT_TRUE(Adjusted(plain, {.tint = true}, true).tinted);
	// a mesh takes no sprite's settings
	const auto fern = MakeKind("plants", "f", "", "assets/f", "ferns", "", 3, 400, 800, error);
	ASSERT_TRUE(fern.has_value()) << error;
	const auto meshSet = Adjusted(*fern, {.density = 200, .tint = true, .saturation = 10, .billboard = true}, true);
	EXPECT_FLOAT_EQ(meshSet.density, 6.0f);
	EXPECT_FALSE(meshSet.tinted);
	EXPECT_FLOAT_EQ(meshSet.saturation, 1.0f);
	EXPECT_FALSE(meshSet.billboard);
}

TEST(ModPlants, TheDensitySettingScalesACellsPlants)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 10)};
	std::vector<Plant> none;
	PlantsOf({10, 10}, kinds, k_Grass, 0, 0.0f, none);
	EXPECT_TRUE(none.empty());
	std::vector<Plant> half;
	PlantsOf({10, 10}, kinds, k_Grass, 0, 0.5f, half);
	EXPECT_EQ(half.size(), 5u);
	// a fraction left grows one plant more in some cells, not in others
	size_t total = 0;
	for (uint16_t x = 0; x < 100; ++x)
	{
		std::vector<Plant> some;
		PlantsOf({x, 0}, kinds, k_Grass, 0, 0.25f, some);
		EXPECT_TRUE(some.size() == 2u || some.size() == 3u);
		total += some.size();
	}
	EXPECT_GT(total, 200u);
	EXPECT_LT(total, 300u);
}

TEST(ModPlants, AKindThinsOutOverHalfACellTowardsANeighbourItDoesNotGrowOn)
{
	std::array<bool, 9> all {};
	all.fill(true);
	EXPECT_FLOAT_EQ(BorderShare({0.9f, 0.1f}, all), 1.0f);
	// the neighbour along +x does not grow it: none on that edge, half at a quarter of a cell from it
	auto east = all;
	east[5] = false;
	EXPECT_FLOAT_EQ(BorderShare({1.0f, 0.5f}, east), 0.0f);
	EXPECT_NEAR(BorderShare({0.75f, 0.5f}, east), 0.5f, 1e-5f);
	EXPECT_FLOAT_EQ(BorderShare({0.4f, 0.5f}, east), 1.0f);
	// one across a corner only: by the distance to that corner
	auto corner = all;
	corner[8] = false;
	EXPECT_NEAR(BorderShare({0.9f, 0.9f}, corner), std::sqrt(0.02f) / k_BorderFade, 1e-5f);
	EXPECT_FLOAT_EQ(BorderShare({0.9f, 0.1f}, corner), 1.0f);
}

TEST(ModPlants, ABorderCellGrowsFewerPlantsNearTheEdgeAndNonePastItTheSameEveryTime)
{
	const std::vector<Kind> kinds {Made("grass_1", "grass", "", 200)};
	Around around;
	around.fill(Ground {.material = k_Grass});
	// wet sand along +x
	around[2].material = k_WetSand;
	around[5].material = k_WetSand;
	around[8].material = k_WetSand;
	std::vector<Plant> inside;
	PlantsOf({50, 60}, kinds, k_Grass, 0, 1.0f, inside);
	ASSERT_EQ(inside.size(), 200u);
	std::vector<Plant> border;
	PlantsOf({50, 60}, kinds, around, 1.0f, border);
	EXPECT_LT(border.size(), inside.size());
	EXPECT_GT(border.size(), 120u);
	// the half of the cell away from the sand keeps every plant; the band next to it thins towards the edge
	size_t far = 0;
	size_t nearHalf = 0;
	size_t nearEdge = 0;
	for (const auto& plant : border)
	{
		const float x = (plant.position.x - 500.0f) / 10.0f;
		EXPECT_LT(x, 1.0f);
		far += x < 0.5f ? 1 : 0;
		nearHalf += x >= 0.5f && x < 0.75f ? 1 : 0;
		nearEdge += x >= 0.75f ? 1 : 0;
	}
	const auto farInside =
	    static_cast<size_t>(std::ranges::count_if(inside, [](const Plant& p) { return p.position.x - 500.0f < 5.0f; }));
	EXPECT_EQ(far, farInside);
	EXPECT_LT(nearEdge, nearHalf);
	// none past it: the sand cell grows none of the kind
	Around sand;
	sand.fill(Ground {.material = k_Grass});
	sand[4].material = k_WetSand;
	std::vector<Plant> past;
	PlantsOf({51, 60}, kinds, sand, 1.0f, past);
	EXPECT_TRUE(past.empty());
	// the same plants every time
	std::vector<Plant> again;
	PlantsOf({50, 60}, kinds, around, 1.0f, again);
	ASSERT_EQ(again.size(), border.size());
	for (size_t i = 0; i < border.size(); ++i)
	{
		EXPECT_EQ(again[i].position, border[i].position);
		EXPECT_EQ(again[i].shade, border[i].shade);
	}
}

TEST(ModPlants, ASpritesLeavesTakeTheGroundsColourAndItsFlowersKeepTheirs)
{
	// a green blade and a yellow-green one are tinted
	EXPECT_FLOAT_EQ(TintShare(80, 150, 40), 1.0f);
	EXPECT_FLOAT_EQ(TintShare(150, 180, 60), 1.0f);
	// a red petal, a yellow, a purple and a blue one, a white one and a grey stone keep their colours
	EXPECT_FLOAT_EQ(TintShare(220, 40, 50), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(240, 220, 30), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(150, 60, 200), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(50, 80, 220), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(240, 240, 235), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(0, 0, 0), 0.0f);
	EXPECT_FLOAT_EQ(TintShare(120, 120, 120), 0.0f);
}

TEST(ModPlants, ATintPictureHoldsTheLuminanceTheShareAndTheAlphaWithTheLeavesGain)
{
	// a green blade, a red petal and a clear texel
	const std::vector<uint8_t> sprite {80, 150, 40, 255, 220, 40, 50, 255, 80, 150, 40, 0};
	const auto picture = TintOf(sprite, {});
	ASSERT_EQ(picture.texels.size(), sprite.size());
	const auto blade = static_cast<uint8_t>((0.2126f * 80.0f) + (0.7152f * 150.0f) + (0.0722f * 40.0f) + 0.5f);
	EXPECT_EQ(picture.texels[0], blade);
	EXPECT_EQ(picture.texels[1], 255);
	EXPECT_EQ(picture.texels[3], 255);
	EXPECT_EQ(picture.texels[5], 0);
	EXPECT_EQ(picture.texels[11], 0);
	// the one drawn leaf's luminance brought to 1
	EXPECT_NEAR(picture.gain, 255.0f / static_cast<float>(blade), 1e-4f);
	// a mask decides instead: the petal tinted, the blade kept
	const std::vector<uint8_t> mask {0, 0, 0, 255, 255, 255, 255, 255, 0, 0, 0, 255};
	const auto masked = TintOf(sprite, mask);
	EXPECT_EQ(masked.texels[1], 0);
	EXPECT_EQ(masked.texels[5], 255);
	// nothing tinted: no gain
	const std::vector<uint8_t> petal {220, 40, 50, 255};
	EXPECT_FLOAT_EQ(TintOf(petal, {}).gain, 1.0f);
}

TEST(ModPlants, APlantGrowsOnlyAboveTheSeasSurface)
{
	// the land where it meets the sea is flattened to 0, the water's level: nothing grows there
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(0.0f));
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(-1.0f));
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(openblack::mod_plants::k_SeaLevelFoot));
	EXPECT_TRUE(openblack::mod_plants::AboveTheSea(0.67f));
}

TEST(ModPlants, AKindsShapeIsInTheCellsTokenSoAChangedShapeMakesTheCellsAgain)
{
	std::string error;
	const auto kind = MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error);
	ASSERT_TRUE(kind.has_value()) << error;
	const auto tokenOf = [](const Kind& k) { return CellsToken(std::span<const Kind>(&k, 1)); };
	const auto plane = tokenOf(*kind);
	auto billboard = *kind;
	billboard.billboard = true;
	auto cross = *kind;
	cross.planes = 2;
	auto cross3 = *kind;
	cross3.planes = 3;
	auto flat = *kind;
	flat.flat = true;
	EXPECT_NE(tokenOf(billboard), plane);
	EXPECT_NE(tokenOf(cross), plane);
	EXPECT_NE(tokenOf(cross3), tokenOf(cross));
	EXPECT_NE(tokenOf(flat), plane);
	// the same kinds, the same token
	EXPECT_EQ(tokenOf(*kind), plane);
	// and what was in it before: the density, the heights and the slope
	auto denser = *kind;
	denser.density += 1;
	EXPECT_NE(tokenOf(denser), plane);
}

TEST(ModPlants, AKindsBiomesAreReadByNameAndWithReplaceItsGroundsAreLeftAside)
{
	std::string error;
	const auto both = MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, "", 0, "meadow\nforest", true);
	ASSERT_TRUE(both.has_value()) << error;
	EXPECT_TRUE(both->biomes.test(static_cast<size_t>(openblack::mod_biomes::Biome::Meadow)));
	EXPECT_TRUE(both->biomes.test(static_cast<size_t>(openblack::mod_biomes::Biome::Forest)));
	EXPECT_EQ(both->biomes.count(), 2u);
	EXPECT_TRUE(both->biomeReplace);
	// an unknown biome leaves the kind out, with its name
	EXPECT_FALSE(MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape, 90,
	                      k_AnyGroundColour, 100, "", 0, "tundra", true)
	                 .has_value());
	EXPECT_NE(error.find("tundra"), std::string::npos);
	// replace: it grows on a cell of any ground (each plant then kept by its foot's biome); multiply: on its grounds only
	const Ground rock {.material = 15};
	EXPECT_FLOAT_EQ(ShareOf(*both, rock), 1.0f);
	const auto multiply = MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape,
	                               90, k_AnyGroundColour, 100, "", 0, "meadow", false);
	ASSERT_TRUE(multiply.has_value()) << error;
	EXPECT_FALSE(multiply->biomeReplace);
	EXPECT_FLOAT_EQ(ShareOf(*multiply, rock), 0.0f);
	// a kind's biomes are in the cells' token
	EXPECT_NE(CellsToken(std::span<const Kind>(&*both, 1)), CellsToken(std::span<const Kind>(&*multiply, 1)));
}

TEST(ModPlants, APlaceIsReadFromTheCellsFlags)
{
	const auto place = PlaceOf({0.5f, 0.6f, 0.2f}, 30.0f, 12.0f, 15.0f, 1U | 2U | (5U << 8U));
	EXPECT_TRUE(place.water);
	EXPECT_TRUE(place.coast);
	EXPECT_EQ(place.ambient, 5u);
	EXPECT_FLOAT_EQ(place.freshWater, 15.0f);
	EXPECT_FLOAT_EQ(place.slope, 12.0f);
	EXPECT_FALSE(place.temperature.has_value());
}

TEST(ModPlants, TheLibrarysBiomeNamesAreTheGamesInTheSameOrder)
{
	ASSERT_EQ(k_ModSdkBiomes.size(), openblack::mod_biomes::k_BiomeNames.size());
	for (size_t i = 0; i < k_ModSdkBiomes.size(); ++i)
	{
		EXPECT_EQ(std::string_view(k_ModSdkBiomes.at(i)), openblack::mod_biomes::k_BiomeNames.at(i));
	}
}

TEST(ModPlants, AKindsOwnSettingsGoOverItsGroupsAndTheirDefaultsLeaveItAsItWas)
{
	std::string error;
	const auto kind = MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape, 60,
	                           k_AnyGroundColour, 100, "", 0, "meadow\nforest", true);
	ASSERT_TRUE(kind.has_value()) << error;
	using openblack::mod_biomes::Biome;
	constexpr uint64_t k_Every = 0xFF;
	// the defaults (on, 100%, 100%, 90 degrees, every biome) leave it as it was
	const auto same =
	    WithKindSettings(*kind, {.enabled = true, .density = 100, .size = 100, .maxSlope = 90, .biomes = k_Every});
	EXPECT_EQ(CellsToken(std::span<const Kind>(&same, 1)), CellsToken(std::span<const Kind>(&*kind, 1)));
	// off: no plant
	EXPECT_FLOAT_EQ(WithKindSettings(*kind, {.enabled = false}).density, 0.0f);
	// its density and heights scaled
	const auto denser = WithKindSettings(*kind, {.density = 150, .size = 50});
	EXPECT_FLOAT_EQ(denser.density, 60.0f);
	EXPECT_FLOAT_EQ(denser.least, 0.25f);
	EXPECT_FLOAT_EQ(denser.most, 0.75f);
	// the steeper of the two slopes kept out
	EXPECT_FLOAT_EQ(WithKindSettings(*kind, {.maxSlope = 30}).maxSlope, 30.0f);
	// a kind of one plant a cell keeps its fraction: a mod's setting for all its kinds and its own stack, and the cells
	// grow that share of a plant each, kept by their hash
	const auto one = MakeKind("plants", "shell", "assets/shell", "", "grass", "", 1, 100, 200, error);
	ASSERT_TRUE(one.has_value()) << error;
	const auto quarter = WithKindSettings(WithKindSettings(*one, {.density = 50}), {.density = 50});
	EXPECT_FLOAT_EQ(quarter.density, 0.25f);
	std::vector<Plant> grown;
	for (uint16_t x = 0; x < 20; ++x)
	{
		for (uint16_t z = 0; z < 20; ++z)
		{
			PlantsOf({x, z}, std::span<const Kind>(&quarter, 1), 18U, 0U, 1.0f, grown);
		}
	}
	EXPECT_GT(grown.size(), 60u);
	EXPECT_LT(grown.size(), 140u);
	// a group's density raised from 100% to 160% and 300% grows that many more plants over the same cells, once made
	const auto grownAt = [&](int64_t percent) {
		const auto denser = Adjusted(*kind, {.density = percent}, true);
		std::vector<Plant> plants;
		for (uint16_t x = 0; x < 20; ++x)
		{
			for (uint16_t z = 0; z < 20; ++z)
			{
				PlantsOf({x, z}, std::span<const Kind>(&denser, 1), 18U, 0U, 1.0f, plants);
			}
		}
		return static_cast<double>(plants.size());
	};
	const double base = grownAt(100);
	EXPECT_NEAR(grownAt(160) / base, 1.6, 0.02);
	EXPECT_NEAR(grownAt(300) / base, 3.0, 0.02);
	EXPECT_FLOAT_EQ(WithKindSettings(*kind, {.maxSlope = 80}).maxSlope, 60.0f);
	// its biomes narrowed to those checked: the meadow alone; none of its own checked, or none at all, no plant
	const auto meadow = WithKindSettings(*kind, {.biomes = 1ULL << static_cast<size_t>(Biome::Meadow)});
	EXPECT_TRUE(meadow.biomes.test(static_cast<size_t>(Biome::Meadow)));
	EXPECT_FALSE(meadow.biomes.test(static_cast<size_t>(Biome::Forest)));
	EXPECT_FLOAT_EQ(meadow.density, 40.0f);
	EXPECT_FLOAT_EQ(WithKindSettings(*kind, {.biomes = 1ULL << static_cast<size_t>(Biome::Snow)}).density, 0.0f);
	EXPECT_FLOAT_EQ(WithKindSettings(*kind, {.biomes = 0}).density, 0.0f);
	// a kind of any biome takes those checked
	const auto any = MakeKind("plants", "h", "assets/h", "", "grass", "", 40, 500, 1500, error);
	ASSERT_TRUE(any.has_value()) << error;
	EXPECT_EQ(WithKindSettings(*any, {.biomes = 1ULL << static_cast<size_t>(Biome::Beach)}).biomes.count(), 1u);
}

TEST(ModPlants, APreviewShowsAKindsPlantsOnAPatchOfItsBiomeAsItsSettingsHaveThem)
{
	std::string error;
	const auto kind = MakeKind("plants", "g", "assets/g", "", "grass", "", 42, 600, 1400, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, "", 0, "forest\nmeadow", true);
	ASSERT_TRUE(kind.has_value()) << error;
	// the page's fields, by name
	const std::vector<std::pair<std::string, int64_t>> values = {{"enabled", 1}, {"density", 50}, {"size", 100}};
	const auto settings = KindSettingsOf(values);
	EXPECT_EQ(settings.enabled, std::optional<bool>(true));
	EXPECT_EQ(settings.density, std::optional<int64_t>(50));
	EXPECT_FALSE(settings.biomes.has_value());
	// 42 a cell at 50%: 21 a cell, about 3 on the 16 m2 patch, at least 8
	const auto plants = PreviewPlantsOf(WithKindSettings(*kind, settings), 0.5f);
	EXPECT_EQ(plants.size(), 8u);
	for (const auto& plant : plants)
	{
		EXPECT_LE(std::abs(plant.foot.x), k_PreviewPatch / 2.0f);
		EXPECT_LE(std::abs(plant.foot.z), k_PreviewPatch / 2.0f);
		EXPECT_GE(plant.foot.w, 0.6f);
		EXPECT_LE(plant.foot.w, 1.4f);
		EXPECT_FLOAT_EQ(plant.shape.x, plant.foot.w * 0.5f);
		EXPECT_FLOAT_EQ(plant.colour.a, 1.0f);
	}
	// the same plants every time; denser, more of them, at most 60; off, none
	EXPECT_EQ(PreviewPlantsOf(*kind, 0.5f).size(), 8u);
	EXPECT_FLOAT_EQ(PreviewPlantsOf(*kind, 0.5f)[2].foot.x, PreviewPlantsOf(*kind, 0.5f)[2].foot.x);
	EXPECT_EQ(PreviewPlantsOf(WithKindSettings(*kind, {.density = 1000}), 0.5f).size(), 60u);
	EXPECT_TRUE(PreviewPlantsOf(WithKindSettings(*kind, {.enabled = false}), 0.5f).empty());
	// its ground: the first of its biomes (the forest), a meadow for a kind of any
	EXPECT_EQ(PreviewBiomeOf(*kind), openblack::mod_biomes::Biome::Forest);
	const auto any = MakeKind("plants", "h", "assets/h", "", "grass", "", 40, 500, 1500, error);
	ASSERT_TRUE(any.has_value()) << error;
	EXPECT_EQ(PreviewBiomeOf(*any), openblack::mod_biomes::Biome::Meadow);
	EXPECT_NE(BiomeColour(openblack::mod_biomes::Biome::Forest), BiomeColour(openblack::mod_biomes::Biome::Meadow));
}

namespace
{
using openblack::LandMaterialInfo;
namespace lnd = openblack::lnd;

/// A flat green land read as plain reads: every cell of country 0 drawn with one green grass material (type 18), its
/// small boxes all that green, at altitude 30 and `height` metres; no cell where `off` says
struct FlatLand
{
	std::vector<lnd::LNDCountry> countries = std::vector<lnd::LNDCountry>(1);
	std::vector<LandMaterialInfo> materials = std::vector<LandMaterialInfo>(1);
	lnd::LNDCell cell {};
	float height {10.0f};
	std::function<float(glm::vec2)> heightAt;
	std::function<std::optional<float>(glm::vec3)> temperatureAt;
	std::function<bool(glm::u16vec2)> off = [](glm::u16vec2) { return false; };

	FlatLand()
	{
		for (auto& entry : countries[0].materials)
		{
			entry = {.indices = {0, 0}, .coefficient = 128};
		}
		const glm::vec3 green(0.45f, 0.55f, 0.18f);
		materials[0] = {.type = 18, .colour = green};
		materials[0].small.resize(static_cast<size_t>(LandMaterialInfo::k_SmallSize) * LandMaterialInfo::k_SmallSize * 3);
		for (size_t i = 0; i < materials[0].small.size(); i += 3)
		{
			materials[0].small[i] = static_cast<uint8_t>(green.r * 255.0f);
			materials[0].small[i + 1] = static_cast<uint8_t>(green.g * 255.0f);
			materials[0].small[i + 2] = static_cast<uint8_t>(green.b * 255.0f);
		}
		heightAt = [this](glm::vec2) { return height; };
	}

	[[nodiscard]] LandReads Reads() const
	{
		return {.material = [](glm::u16vec2) { return 18U; },
		        .cell = [this](glm::u16vec2 at) -> const lnd::LNDCell* { return off(at) ? nullptr : &cell; },
		        .altitude = [](const lnd::LNDCell&) { return static_cast<uint16_t>(30); },
		        .heightAt = [this](glm::vec2 place) { return heightAt(place); },
		        .temperatureAt = temperatureAt,
		        .countries = countries,
		        .materials = materials};
	}
};

/// A plant of kind 0 at a place in the cell (40, 40), its turn `turn`
Plant PlantAt(glm::vec2 position, float turn = 0.5f)
{
	Plant plant;
	plant.kind = 0;
	plant.position = position;
	plant.turn = turn;
	plant.height = 1.0f;
	return plant;
}
} // namespace

TEST(ModPlants, ThePreviewFramesAKindToItsOwnSize)
{
	std::string error;
	constexpr float k_HalfView = 0.392699081699f;
	const auto filled = [k_HalfView](const PreviewFrame& frame, float subject) {
		return subject / (2.0f * std::tan(k_HalfView) * glm::distance(frame.eye, frame.target));
	};
	const auto elevation = [](const PreviewFrame& frame) {
		const auto away = frame.eye - frame.target;
		return glm::degrees(std::asin(away.y / glm::length(away)));
	};
	// a tall grass, 0.6 to 1.4 m: its tallest fills 60% of the view, from 20 degrees above, on a 4 m patch
	const auto tall = MakeKind("plants", "tall", "assets/tall", "", "grass", "", 12, 600, 1400, error);
	ASSERT_TRUE(tall.has_value()) << error;
	const auto tallFrame = PreviewFrameOf(*tall, 0.0f);
	EXPECT_FLOAT_EQ(tallFrame.patch, 4.0f);
	EXPECT_NEAR(filled(tallFrame, 1.4f), 0.6f, 1e-4f);
	EXPECT_NEAR(elevation(tallFrame), 20.0f, 1e-3f);
	EXPECT_FLOAT_EQ(tallFrame.target.y, 0.7f);
	// a tiny flat alga, 0.1 to 0.3 m lying on the sand: a 1.2 m patch filling 60%, looked down on from 55 degrees, and
	// eight of them lying on it
	const auto alga = MakeKind("plants", "alga", "assets/alga", "", "sand", "", 1, 100, 300, error, true);
	ASSERT_TRUE(alga.has_value()) << error;
	const auto algaFrame = PreviewFrameOf(*alga, 0.0f);
	EXPECT_FLOAT_EQ(algaFrame.patch, 1.2f);
	EXPECT_NEAR(filled(algaFrame, 1.2f), 0.6f, 1e-4f);
	EXPECT_NEAR(elevation(algaFrame), 55.0f, 1e-3f);
	const auto lying = PreviewPlantsOf(*alga, 1.0f, algaFrame.patch);
	ASSERT_EQ(lying.size(), 8u);
	for (const auto& plant : lying)
	{
		EXPECT_FLOAT_EQ(plant.shape.w, 1.0f);
		EXPECT_FLOAT_EQ(plant.colour.a, 0.0f);
		EXPECT_LE(std::abs(plant.foot.x), 0.6f);
	}
	// a 3D fern, 0.5 to 1 m: framed upright by its tallest
	const auto fern = MakeKind("plants", "fern", "", "assets/fern", "ferns", "", 3, 500, 1000, error);
	ASSERT_TRUE(fern.has_value()) << error;
	const auto fernFrame = PreviewFrameOf(*fern, 1.0f);
	EXPECT_FLOAT_EQ(fernFrame.patch, 4.0f);
	EXPECT_NEAR(filled(fernFrame, 1.0f), 0.6f, 1e-4f);
	EXPECT_NEAR(elevation(fernFrame), 20.0f, 1e-3f);
	// turned about the upright by the yaw
	EXPECT_NEAR(fernFrame.eye.x / fernFrame.eye.z, std::tan(1.0f), 1e-4f);
}

TEST(ModPlants, ACellsAroundIsReadFromTheLandsPlainReads)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x == 41 && at.y == 40; };
	const auto around = AroundOf({40, 40}, land.Reads(), 0);
	EXPECT_EQ(around.at(4).material, 18u);
	EXPECT_TRUE(around.at(4).green);
	EXPECT_EQ(around.at(4).drawn, 18u);
	// the neighbour off the land's blocks: its material only
	EXPECT_EQ(around.at(5).material, 18u);
	EXPECT_FALSE(around.at(5).green);
	EXPECT_EQ(around.at(5).flags, 0u);
}

TEST(ModPlants, APlantIsKeptOnItsFootUnlessOnAFigureTheSeaTooSteepGroundOrAnotherBiome)
{
	std::string error;
	const auto meadow = MakeKind("plants", "g", "assets/g", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape,
	                             30, k_AnyGroundColour, 100, "", 0, "meadow", false);
	ASSERT_TRUE(meadow.has_value()) << error;
	FlatLand land;
	const auto around = AroundOf({40, 40}, land.Reads(), 0);
	const glm::vec2 place(405.0f, 405.0f);
	// a flat green meadow 10 m up: kept, at 10 m
	const auto kept = KeptPlantFoot(*meadow, PlantAt(place), {40, 40}, around, land.Reads(), {});
	EXPECT_EQ(kept.why, PlantDrop::Kept);
	EXPECT_FLOAT_EQ(kept.height, 10.0f);
	// another biome's kind: left out
	const auto snow = MakeKind("plants", "s", "assets/s", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, "", 0, "snow", false);
	ASSERT_TRUE(snow.has_value()) << error;
	EXPECT_EQ(KeptPlantFoot(*snow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
	// on a figure painted in the material: left out by the share the cell draws it with, against its turn
	const std::vector<std::vector<bool>> figures = {std::vector<bool>(32 * 32, true)};
	EXPECT_EQ(KeptPlantFoot(*meadow, PlantAt(place, 0.5f), {40, 40}, around, land.Reads(), figures).why, PlantDrop::Figure);
	// steeper than its kind's 30 degrees (a rise of a metre a metre, 45 degrees): left out
	land.heightAt = [](glm::vec2 at) { return 10.0f + (at.x - 400.0f); };
	EXPECT_EQ(KeptPlantFoot(*meadow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Slope);
	// on the sea's surface: left out
	land.heightAt = [](glm::vec2) { return 0.0f; };
	EXPECT_EQ(KeptPlantFoot(*meadow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Sea);
}

// The cacti only on desert lands (user, 2026-12-15): a kind of desert lands is left out elsewhere, kept on one
TEST(ModPlants, AKindOfDesertLandsGrowsOnlyOnADesertLand)
{
	std::string error;
	const auto cactus = MakeKind("plants", "c", "assets/c", "", "grass", "", 4, 500, 1500, error, false, false, k_PlaneShape,
	                             90, k_AnyGroundColour, 100, "", 0, "", false, true);
	ASSERT_TRUE(cactus.has_value()) << error;
	EXPECT_TRUE(cactus->desertLand);
	FlatLand land;
	auto reads = land.Reads();
	const auto around = AroundOf({40, 40}, reads, 0);
	const glm::vec2 place(405.0f, 405.0f);
	EXPECT_EQ(KeptPlantFoot(*cactus, PlantAt(place), {40, 40}, around, reads, {}).why, PlantDrop::Biome);
	reads.desertLand = true;
	EXPECT_EQ(KeptPlantFoot(*cactus, PlantAt(place), {40, 40}, around, reads, {}).why, PlantDrop::Kept);
	// and the green grass of the other lands (`land = "not_desert"`) none on a desert land (user, 2026-12-16)
	auto grass = *cactus;
	grass.desertLand = false;
	grass.notDesertLand = true;
	EXPECT_EQ(KeptPlantFoot(grass, PlantAt(place), {40, 40}, around, reads, {}).why, PlantDrop::Biome);
	reads.desertLand = false;
	EXPECT_EQ(KeptPlantFoot(grass, PlantAt(place), {40, 40}, around, reads, {}).why, PlantDrop::Kept);
}

// Where the sea is near: the cells within 40 m (four cells) of one off the land's blocks
TEST(ModPlants, TheSeaIsNearTheCellsWithinFortyMetresOfIt)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	const auto sea = SeaNearMapOf(land.Reads());
	const auto at = [&sea](int x, int z) { return sea.at((static_cast<size_t>(x) * 512) + z); };
	EXPECT_TRUE(at(9, 100));
	EXPECT_TRUE(at(13, 100));
	EXPECT_FALSE(at(14, 100));
	EXPECT_FALSE(at(200, 200));
}

// a land's maps are made at its own side, a cell's index x times the side plus z: a small land's sea map is the same as
// the 512 one's over its cells, indexed by its own side
TEST(ModPlants, ALandsMapsAreMadeAndIndexedAtItsOwnSide)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	auto reads = land.Reads();
	ASSERT_EQ(reads.side, 512);
	const auto whole = SeaNearMapOf(reads);
	reads.side = 32;
	const auto small = SeaNearMapOf(reads);
	ASSERT_EQ(whole.size(), 512u * 512u);
	ASSERT_EQ(small.size(), 32u * 32u);
	for (size_t x = 0; x < 32; ++x)
	{
		for (size_t z = 0; z < 32; ++z)
		{
			EXPECT_EQ(small.at((x * 32) + z), whole.at((x * 512) + z)) << x << ", " << z;
		}
	}
	EXPECT_TRUE(small.at((13 * 32) + 20));
	EXPECT_FALSE(small.at((14 * 32) + 20));
	// and the river beds' map too: a bed across a small land's cell at its own index
	const std::vector<glm::vec2> bed = {{150.0f, 50.0f}, {170.0f, 50.0f}, {150.0f, 70.0f}};
	const auto beds = RiverBedMapOf(bed, 32);
	ASSERT_EQ(beds.size(), 32u * 32u);
	EXPECT_TRUE(beds.at((15 * 32) + 5));
	EXPECT_EQ(RiverBedMapOf(bed, 512).at((15 * 512) + 5), beds.at((15 * 32) + 5));
}

TEST(ModPlants, AKindInTheShallowsKeepsItsShareOnTheLandFlattenedToTheWater)
{
	std::string error;
	auto shell = MakeKind("plants", "shell", "assets/shell", "", "grass", "", 4, 100, 200, error);
	ASSERT_TRUE(shell.has_value()) << error;
	// none by default: every plant on the water's level left out, as on the sea
	EXPECT_FALSE(KeptInShallows(*shell, 0.1f, 0U));
	// a share of 30%: the plants whose turn is below it, but never on a water cell itself
	const auto shallow = Adjusted(*shell, {.shallows = 30}, false);
	EXPECT_FLOAT_EQ(shallow.inShallows, 0.3f);
	EXPECT_TRUE(KeptInShallows(shallow, 0.1f, 0U));
	EXPECT_FALSE(KeptInShallows(shallow, 0.5f, 0U));
	EXPECT_FALSE(KeptInShallows(shallow, 0.1f, k_ModSdkGroundWater));
	EXPECT_FLOAT_EQ(Adjusted(*shell, {.shallows = 250}, false).inShallows, 1.0f);
	// at a plant's foot: the land flattened to 0 keeps it there, at the water's level
	FlatLand land;
	land.height = 0.0f;
	const auto around = AroundOf({40, 40}, land.Reads(), 0);
	const glm::vec2 place(405.0f, 405.0f);
	EXPECT_EQ(KeptPlantFoot(*shell, PlantAt(place, 0.1f), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Sea);
	const auto kept = KeptPlantFoot(shallow, PlantAt(place, 0.1f), {40, 40}, around, land.Reads(), {});
	EXPECT_EQ(kept.why, PlantDrop::Kept);
	EXPECT_FLOAT_EQ(kept.height, 0.0f);
	EXPECT_EQ(KeptPlantFoot(shallow, PlantAt(place, 0.6f), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Sea);
	// and changes what a cell makes
	EXPECT_NE(CellsToken(std::span<const Kind>(&shallow, 1)), CellsToken(std::span<const Kind>(&*shell, 1)));
}

TEST(ModPlants, AVolcanicGroundIsBareButForTheKindsThatNameIt)
{
	std::string error;
	const auto any = MakeKind("plants", "b", "assets/b", "", "grass", "", 40, 500, 1500, error);
	ASSERT_TRUE(any.has_value()) << error;
	const auto volcanic = MakeKind("plants", "v", "assets/v", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape,
	                               90, k_AnyGroundColour, 100, "", 0, "volcanic", true);
	ASSERT_TRUE(volcanic.has_value()) << error;
	// a dark grey ground (value 0.2, no colour): a kind of any biome left out, the volcanic kind kept
	FlatLand land;
	std::ranges::fill(land.materials[0].small, static_cast<uint8_t>(50));
	const glm::vec2 place(405.0f, 405.0f);
	const auto around = AroundOf({40, 40}, land.Reads(), 0);
	EXPECT_EQ(KeptPlantFoot(*any, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
	EXPECT_EQ(KeptPlantFoot(*volcanic, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Kept);
	// a middle grey: the kind of any biome kept, the volcanic one not
	std::ranges::fill(land.materials[0].small, static_cast<uint8_t>(110));
	EXPECT_EQ(KeptPlantFoot(*any, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Kept);
	EXPECT_EQ(KeptPlantFoot(*volcanic, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
}

TEST(ModPlants, ANearWhiteGroundLowDownIsSnowWhereTheClimatesAreCold)
{
	std::string error;
	const auto snow = MakeKind("plants", "s", "assets/s", "", "grass", "", 40, 500, 1500, error, false, false, k_PlaneShape, 90,
	                           k_AnyGroundColour, 100, "", 0, "snow", false);
	ASSERT_TRUE(snow.has_value()) << error;
	// a near-white ground at altitude 30, no arctic sound: not snow by itself
	FlatLand land;
	std::ranges::fill(land.materials[0].small, static_cast<uint8_t>(230));
	const glm::vec2 place(405.0f, 405.0f);
	const auto around = AroundOf({40, 40}, land.Reads(), 0);
	EXPECT_EQ(KeptPlantFoot(*snow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
	// a climate of 20 degrees there: still not
	land.temperatureAt = [](glm::vec3) { return std::optional(20.0f); };
	EXPECT_EQ(KeptPlantFoot(*snow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
	// none given (no climate): not
	land.temperatureAt = [](glm::vec3) { return std::optional<float> {}; };
	EXPECT_EQ(KeptPlantFoot(*snow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Biome);
	// a cold climate, read at the plant's foot (its place and the land's height there): snow
	glm::vec3 readAt(0.0f);
	land.temperatureAt = [&readAt](glm::vec3 at) {
		readAt = at;
		return std::optional(-15.0f);
	};
	EXPECT_EQ(KeptPlantFoot(*snow, PlantAt(place), {40, 40}, around, land.Reads(), {}).why, PlantDrop::Kept);
	EXPECT_EQ(readAt, glm::vec3(405.0f, 10.0f, 405.0f));
}

// A kind of three crossed planes shows them in its preview: three rows a plant, at its foot, turned a third of a half
// turn apart
TEST(ModPlants, APreviewShowsEachOfAKindsCrossedPlanes)
{
	std::string error;
	const auto kind = MakeKind("plants", "cactus", "assets/cactus", "", "sand", "", 1, 600, 1500, error, false, false,
	                           k_Cross3Shape, 90, k_AnyGroundColour, 100, "", 0, "desert", true);
	ASSERT_TRUE(kind.has_value()) << error;
	ASSERT_EQ(kind->planes, 3);
	const auto rows = PreviewPlantsOf(*kind, 0.5f);
	ASSERT_EQ(rows.size(), 8u * 3u);
	for (size_t i = 0; i + 2 < rows.size(); i += 3)
	{
		for (size_t p = 1; p < 3; ++p)
		{
			EXPECT_EQ(rows[i + p].foot, rows[i].foot);
			// the planes' directions across, 60 and 120 degrees from the first's
			const float dot = (rows[i].shape.y * rows[i + p].shape.y) + (rows[i].shape.z * rows[i + p].shape.z);
			EXPECT_NEAR(dot, std::cos(3.14159265f * static_cast<float>(p) / 3.0f), 1e-5f);
		}
	}
}

// A kind of words grows by its cell's two painted materials' words, by their shares, its grounds left aside
TEST(ModPlants, AKindOfWordsGrowsOnItsWordsAloneByTheirShares)
{
	Kind kind;
	kind.wordBiomes.set(0);  // meadow
	kind.wordGrounds.set(0); // grass
	kind.grounds.set(7);     // a ground of its own, which words leave aside
	Ground ground {.material = 7};
	EXPECT_FLOAT_EQ(ShareOf(kind, ground), 0.0f);
	ground.painted = openblack::mod_ground::DrawnMaterials {.firstShare = 0.25f, .firstIndex = 0, .secondIndex = 1};
	ground.firstWords = {.biome = 0, .ground = 0};
	ground.secondWords = {.biome = 4, .ground = 1}; // desert sand
	EXPECT_FLOAT_EQ(ShareOf(kind, ground), 0.25f);
	ground.secondWords = {.biome = 0, .ground = 0};
	EXPECT_FLOAT_EQ(ShareOf(kind, ground), 1.0f);
	ground.firstWords = {};
	ground.secondWords = {};
	EXPECT_FLOAT_EQ(ShareOf(kind, ground), 0.0f);
}

TEST(ModPlants, AWordSetOfNoneTakesAnyWordButAMaterialWithNoWordsIsNone)
{
	Kind grassAnywhere;
	grassAnywhere.wordGrounds.set(0);
	EXPECT_TRUE(GrowsOnWords(grassAnywhere, {.biome = 3, .ground = 0}));
	EXPECT_TRUE(GrowsOnWords(grassAnywhere, {.biome = -1, .ground = 0}));
	EXPECT_FALSE(GrowsOnWords(grassAnywhere, {.biome = 3, .ground = 1}));
	EXPECT_FALSE(GrowsOnWords(grassAnywhere, {}));
	Kind savanna;
	savanna.wordBiomes.set(3);
	EXPECT_TRUE(GrowsOnWords(savanna, {.biome = 3, .ground = 6}));
	EXPECT_FALSE(GrowsOnWords(savanna, {.biome = 4, .ground = 6})); // desert is not savanna
	EXPECT_FALSE(GrowsOnWords(savanna, {.biome = -1, .ground = 6}));
}

// The library's own patches are as they were: a gap below 0.32 and a heart from 0.68; a kind's own mean moves them
TEST(ModPlants, ThePatchesDensityAtTheLibrarysMeanIsAsItWasAndAKindsMeanMovesIt)
{
	for (float noise = 0.0f; noise <= 1.0f; noise += 0.01f)
	{
		const float t = std::clamp((noise - 0.32f) / 0.36f, 0.0f, 1.0f);
		EXPECT_EQ(PatchDensity(noise), t * t * (3.0f - (2.0f * t))) << noise;
		EXPECT_EQ(PatchDensity(noise, k_PatchMean), PatchDensity(noise)) << noise;
	}
	EXPECT_GT(PatchDensity(0.4f, 0.8f), PatchDensity(0.4f));
	EXPECT_LT(PatchDensity(0.6f, 0.2f), PatchDensity(0.6f));
}

TEST(ModPlants, AKindOnASoftSlopeThinsEvenlyFromItsFullToItsNone)
{
	Kind kind;
	kind.slopeFull = 24.0f;
	kind.maxSlope = 31.0f;
	EXPECT_TRUE(KeptOnSlope(kind, 20.0f, {1.0f, 2.0f}));
	EXPECT_TRUE(KeptOnSlope(kind, 24.0f, {1.0f, 2.0f}));
	EXPECT_FALSE(KeptOnSlope(kind, 31.0f, {1.0f, 2.0f}));
	EXPECT_FALSE(KeptOnSlope(kind, 40.0f, {1.0f, 2.0f}));
	size_t kept = 0;
	constexpr size_t k_Places = 20000;
	for (size_t i = 0; i < k_Places; ++i)
	{
		kept += KeptOnSlope(kind, 27.5f, {static_cast<float>(i % 200) * 0.37f, static_cast<float>(i / 200) * 0.53f}) ? 1U : 0U;
	}
	EXPECT_NEAR(static_cast<float>(kept) / k_Places, 0.5f, 0.03f);
	// a kind with no soft slope keeps every plant its max_slope allows
	Kind hard;
	hard.maxSlope = 31.0f;
	EXPECT_TRUE(KeptOnSlope(hard, 30.0f, {1.0f, 2.0f}));
}

TEST(ModPlants, AKindsWordsPatchesAndSoftSlopeMakeItsCellsAgain)
{
	Kind kind;
	const std::array<Kind, 1> before {kind};
	kind.wordGrounds.set(0);
	const std::array<Kind, 1> worded {kind};
	EXPECT_NE(CellsToken(before), CellsToken(worded));
	kind.patchMetres = 14.0f;
	const std::array<Kind, 1> patched {kind};
	EXPECT_NE(CellsToken(worded), CellsToken(patched));
	kind.slopeFull = 24.0f;
	const std::array<Kind, 1> sloped {kind};
	EXPECT_NE(CellsToken(patched), CellsToken(sloped));
}

// A kind's words, patches and slope as its mod gave them (thousandths, word bits) are set on it; none given leaves it
TEST(ModPlants, AKindTakesItsModsWordsPatchesAndSlope)
{
	Kind kind;
	kind.maxSlope = 45.0f;
	ApplyWords(kind, ModSdkPlantWords {.biomes = 0b1001U,
	                                   .grounds = 0b1U,
	                                   .patchMetres = 14000,
	                                   .patchMean = 600,
	                                   .slopeFull = 24000,
	                                   .slopeNone = 31000});
	EXPECT_TRUE(kind.ByWords());
	EXPECT_TRUE(kind.wordBiomes.test(0));
	EXPECT_TRUE(kind.wordBiomes.test(3));
	EXPECT_FALSE(kind.wordBiomes.test(4));
	EXPECT_TRUE(kind.wordGrounds.test(0));
	EXPECT_FLOAT_EQ(kind.patchMetres, 14.0f);
	EXPECT_FLOAT_EQ(kind.patchMean, 0.6f);
	EXPECT_FLOAT_EQ(kind.slopeFull, 24.0f);
	EXPECT_FLOAT_EQ(kind.maxSlope, 31.0f);
	Kind plain;
	plain.maxSlope = 45.0f;
	ApplyWords(plain, ModSdkPlantWords {});
	EXPECT_FALSE(plain.ByWords());
	EXPECT_FLOAT_EQ(plain.maxSlope, 45.0f);
	EXPECT_FLOAT_EQ(plain.slopeFull, 90.0f);
}

// The amount presets: a group's (off, sparse, normal, lush) and a kind's own (few, normal, many), as percents of its plants
TEST(ModPlants, TheAmountPresetsAreAShareOfTheKindsPlants)
{
	EXPECT_EQ(AmountPercent("off"), 0);
	EXPECT_EQ(AmountPercent("sparse"), 50);
	EXPECT_EQ(AmountPercent("few"), 50);
	EXPECT_EQ(AmountPercent("normal"), 100);
	EXPECT_EQ(AmountPercent("lush"), 160);
	EXPECT_EQ(AmountPercent("many"), 160);
	EXPECT_FALSE(AmountPercent("loads").has_value());
}

// A choice's amount is read by the word it chose, so a list giving its values in another order keeps their meaning
TEST(ModPlants, AChosenAmountIsReadByItsWordInWhateverOrderTheValuesAreListed)
{
	const std::vector<std::string> inOrder = {"few", "normal", "many"};
	const std::vector<std::string> outOfOrder = {"many", "few", "normal"};
	EXPECT_EQ(ChosenAmountPercent(0, inOrder), 50);
	EXPECT_EQ(ChosenAmountPercent(2, inOrder), 160);
	EXPECT_EQ(ChosenAmountPercent(0, outOfOrder), 160);
	EXPECT_EQ(ChosenAmountPercent(1, outOfOrder), 50);
	EXPECT_EQ(ChosenAmountPercent(2, outOfOrder), 100);
	const std::vector<std::string> group = {"lush", "off", "normal", "sparse"};
	EXPECT_EQ(ChosenAmountPercent(0, group), 160);
	EXPECT_EQ(ChosenAmountPercent(1, group), 0);
	EXPECT_EQ(ChosenAmountPercent(3, group), 50);
	EXPECT_FALSE(ChosenAmountPercent(3, outOfOrder).has_value());
	EXPECT_FALSE(ChosenAmountPercent(-1, outOfOrder).has_value());
	const std::vector<std::string> other = {"loads"};
	EXPECT_FALSE(ChosenAmountPercent(0, other).has_value());
}
