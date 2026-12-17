/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "ModBiomes.h"

using namespace openblack::mod_biomes;

namespace
{
// colours (0 to 1) as the land draws them
constexpr glm::vec3 k_LightYellowGreen {0.45f, 0.55f, 0.18f};
constexpr glm::vec3 k_DarkGreen {0.08f, 0.25f, 0.07f};
constexpr glm::vec3 k_Brown {0.45f, 0.30f, 0.15f};
constexpr glm::vec3 k_Grey {0.45f, 0.45f, 0.43f};
constexpr glm::vec3 k_NearWhite {0.88f, 0.89f, 0.92f};
constexpr glm::vec3 k_Sand {0.80f, 0.70f, 0.45f};
constexpr glm::vec3 k_GreyBrown {0.40f, 0.36f, 0.33f};

constexpr uint32_t k_Countryside = 7;
constexpr uint32_t k_Arctic = 5;
constexpr uint32_t k_Jungle = 4;
constexpr uint32_t k_Sea = 1;
constexpr uint32_t k_Coastal = 3;
constexpr uint32_t k_Desert = 6;
} // namespace

TEST(ModBiomes, TheMeasuresTellGreenBrownSandAndNearWhite)
{
	EXPECT_GE(MeasuresOf(k_LightYellowGreen).green, 0.9f);
	EXPECT_FLOAT_EQ(MeasuresOf(k_LightYellowGreen).brown, 0.0f);
	EXPECT_GE(MeasuresOf(k_Brown).brown, 0.9f);
	EXPECT_FLOAT_EQ(MeasuresOf(k_Brown).green, 0.0f);
	EXPECT_GE(MeasuresOf(k_Sand).sand, 0.9f);
	EXPECT_TRUE(MeasuresOf(k_NearWhite).nearWhite);
	EXPECT_FALSE(MeasuresOf(k_Sand).nearWhite);
	EXPECT_GE(MeasuresOf(k_DarkGreen).dark, 0.3f);
	EXPECT_FLOAT_EQ(MeasuresOf(k_NearWhite).dark, 0.0f);
	// a grey has no colour to measure
	EXPECT_FLOAT_EQ(MeasuresOf(k_Grey).green, 0.0f);
	EXPECT_FLOAT_EQ(MeasuresOf(k_Grey).sand, 0.0f);
}

TEST(ModBiomes, EachOfTheUsersCasesFallsInItsBiome)
{
	// light yellow-green: a meadow
	EXPECT_EQ(BiomeOf({.colour = k_LightYellowGreen, .altitude = 30.0f, .ambient = k_Countryside}), Biome::Meadow);
	// brown or grey, high up or steep: a mountain
	EXPECT_EQ(BiomeOf({.colour = k_Brown, .altitude = 40.0f, .slope = 39.0f}), Biome::Mountain);
	EXPECT_EQ(BiomeOf({.colour = k_Grey, .altitude = 160.0f}), Biome::Mountain);
	// brown high up: a mountain on a hillside, not on a high plateau's flat ground (the Indian skirmish land's, 13366 of
	// its cells flat above altitude 120)
	EXPECT_EQ(BiomeOf({.colour = k_Brown, .altitude = 160.0f, .slope = 20.0f}), Biome::Mountain);
	EXPECT_NE(BiomeOf({.colour = k_Brown, .altitude = 160.0f, .slope = 5.0f}), Biome::Mountain);
	EXPECT_NE(BiomeOf({.colour = k_Brown, .altitude = 60.0f, .slope = 20.0f}), Biome::Mountain);
	// grey low down and flat: not a mountain; steep: one
	EXPECT_NE(BiomeOf({.colour = k_Grey, .altitude = 40.0f, .slope = 5.0f}), Biome::Mountain);
	EXPECT_EQ(BiomeOf({.colour = k_Grey, .altitude = 40.0f, .slope = 40.0f}), Biome::Mountain);
	// near white and cold (arctic, high up or a cold climate): snow
	EXPECT_EQ(BiomeOf({.colour = k_NearWhite, .altitude = 30.0f, .ambient = k_Arctic}), Biome::Snow);
	EXPECT_EQ(BiomeOf({.colour = k_NearWhite, .altitude = 200.0f}), Biome::Snow);
	EXPECT_EQ(BiomeOf({.colour = k_NearWhite, .altitude = 30.0f, .temperature = -35.0f}), Biome::Snow);
	// sand far from water: a desert; by the sea or fresh water: a beach
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 25.0f, .ambient = k_Desert}), Biome::Desert);
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 5.0f, .coast = true}), Biome::Beach);
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 5.0f, .ambient = k_Coastal}), Biome::Beach);
	// sand by the sea is never the desert: a desert kind (a cactus) never grows there
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 5.0f, .ambient = k_Sea}), Biome::Beach);
	// and within 40 m of the sea, whatever its ambient type: Land 1's waterside sand under the countryside's
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 5.0f, .nearSea = true}), Biome::Beach);
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 5.0f}), Biome::Desert);
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .altitude = 25.0f, .freshWater = 12.0f}), Biome::Beach);
	// dark green, or green in a jungle: a forest
	EXPECT_EQ(BiomeOf({.colour = k_DarkGreen, .altitude = 30.0f}), Biome::Forest);
	EXPECT_EQ(BiomeOf({.colour = k_LightYellowGreen, .altitude = 30.0f, .ambient = k_Jungle}), Biome::Forest);
	// water first, whatever its colour
	EXPECT_EQ(BiomeOf({.colour = k_Sand, .water = true}), Biome::Water);
}

TEST(ModBiomes, WhatNoRuleFitsIsGenericGroundNeverNothing)
{
	// a grey-brown lowland, a near white that is not cold (a pale stone), a grey lowland
	EXPECT_EQ(BiomeOf({.colour = k_GreyBrown, .altitude = 30.0f, .ambient = k_Countryside}), Biome::Generic);
	EXPECT_EQ(BiomeOf({.colour = k_NearWhite, .altitude = 30.0f, .ambient = k_Countryside}), Biome::Generic);
	EXPECT_EQ(BiomeOf({.colour = k_Grey, .altitude = 30.0f}), Biome::Generic);
	// every colour of a coarse grid gets a biome that is a land's, at every altitude
	for (float r = 0.0f; r <= 1.0f; r += 0.125f)
	{
		for (float g = 0.0f; g <= 1.0f; g += 0.125f)
		{
			for (float b = 0.0f; b <= 1.0f; b += 0.125f)
			{
				for (const float altitude : {10.0f, 100.0f, 200.0f})
				{
					EXPECT_NE(BiomeOf({.colour = {r, g, b}, .altitude = altitude}), Biome::Water);
				}
			}
		}
	}
}

TEST(ModBiomes, TheDarkAshAndRockOfAVolcanicLandAreVolcanicGround)
{
	constexpr glm::vec3 k_Ash {0.20f, 0.19f, 0.18f};
	constexpr glm::vec3 k_DarkRedBrown {0.30f, 0.15f, 0.10f};
	constexpr glm::vec3 k_DarkPurpleRed {0.30f, 0.10f, 0.25f};
	constexpr glm::vec3 k_DarkBlue {0.10f, 0.15f, 0.30f};
	constexpr glm::vec3 k_MiddleGrey {0.40f, 0.40f, 0.40f};
	EXPECT_TRUE(IsVolcanic(k_Ash));
	EXPECT_TRUE(IsVolcanic(k_DarkRedBrown));
	EXPECT_TRUE(IsVolcanic(k_DarkPurpleRed));
	// a dark colour of a bright blue, a dark green and a lighter grey are not
	EXPECT_FALSE(IsVolcanic(k_DarkBlue));
	EXPECT_FALSE(IsVolcanic(k_DarkGreen));
	EXPECT_FALSE(IsVolcanic(k_MiddleGrey));
	EXPECT_EQ(BiomeOf({.colour = k_Ash, .altitude = 30.0f}), Biome::Volcanic);
	EXPECT_EQ(BiomeOf({.colour = k_DarkRedBrown, .altitude = 30.0f, .slope = 40.0f}), Biome::Volcanic);
	// high up too, before a mountain's grey
	EXPECT_EQ(BiomeOf({.colour = k_Ash, .altitude = 160.0f}), Biome::Volcanic);
	EXPECT_EQ(BiomeOf({.colour = k_DarkBlue, .altitude = 30.0f}), Biome::Generic);
	EXPECT_EQ(BiomeOf({.colour = k_DarkGreen, .altitude = 30.0f}), Biome::Forest);
	// water and cold near-white first
	EXPECT_EQ(BiomeOf({.colour = k_Ash, .water = true}), Biome::Water);
}

TEST(ModBiomes, TheBiomesAreFoundByTheirNames)
{
	for (size_t i = 0; i < k_BiomeNames.size(); ++i)
	{
		EXPECT_EQ(BiomeNamed(k_BiomeNames.at(i)), static_cast<Biome>(i));
	}
	EXPECT_FALSE(BiomeNamed("tundra").has_value());
}

// A volcanic land (more than half its cells volcanic) makes its generic ground volcanic too, the dark brown dirt among
// the Demon land's ash; its other biomes stay theirs, and on any other land generic ground stays generic
TEST(ModBiomes, AVolcanicLandsGenericGroundIsVolcanic)
{
	EXPECT_TRUE(IsVolcanicLand(51, 100));
	EXPECT_FALSE(IsVolcanicLand(50, 100));
	EXPECT_FALSE(IsVolcanicLand(0, 0));
	// hue 46, saturation 0.6, value 0.36: brown, just too light for volcanic ground, flat and low: generic
	const glm::vec3 darkBrown(0.36f, 0.3096f, 0.144f);
	ASSERT_FALSE(IsVolcanic(darkBrown));
	EXPECT_EQ(BiomeOf({.colour = darkBrown, .altitude = 30.0f, .slope = 5.0f}), Biome::Generic);
	EXPECT_EQ(BiomeOf({.colour = darkBrown, .altitude = 30.0f, .slope = 5.0f, .volcanicLand = true}), Biome::Volcanic);
	EXPECT_EQ(BiomeOf({.colour = k_LightYellowGreen, .altitude = 30.0f, .ambient = k_Countryside, .volcanicLand = true}),
	          Biome::Meadow);
	EXPECT_EQ(BiomeOf({.colour = k_Brown, .altitude = 40.0f, .slope = 39.0f, .volcanicLand = true}), Biome::Mountain);
}

// The cacti only on desert lands (user, 2026-12-15): a land whose desert is more than a fifth of its cells
TEST(ModBiomes, ADesertLandIsOneMoreThanAFifthDesert)
{
	EXPECT_TRUE(IsDesertLand(55, 100));
	EXPECT_TRUE(IsDesertLand(21, 100));
	EXPECT_FALSE(IsDesertLand(20, 100));
	EXPECT_FALSE(IsDesertLand(5, 100));
	EXPECT_FALSE(IsDesertLand(0, 0));
}
