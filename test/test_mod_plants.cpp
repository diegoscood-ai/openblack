/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModPlants.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack::mod_plants;

namespace
{
Kind Made(std::string_view name, std::string_view grounds, std::string_view near, int64_t density)
{
	std::string error;
	auto kind = MakeKind("plants", name, "textures/" + std::string(name), "", grounds, near, density, 500, 1500, error);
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
	EXPECT_FALSE(MakeKind("plants", "x", "textures/x", "", "meadow", "", 1, 1, 1, error).has_value());
	EXPECT_EQ(error, "plants:x: the game has no ground meadow");
	EXPECT_FALSE(MakeKind("plants", "x", "textures/x", "", "grass", "beach", 1, 1, 1, error).has_value());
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

TEST(ModPlants, APlantGrowsOnlyAboveTheSeasSurface)
{
	// the land where it meets the sea is flattened to 0, the water's level: nothing grows there
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(0.0f));
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(-1.0f));
	EXPECT_FALSE(openblack::mod_plants::AboveTheSea(openblack::mod_plants::k_SeaLevelFoot));
	EXPECT_TRUE(openblack::mod_plants::AboveTheSea(0.67f));
}
