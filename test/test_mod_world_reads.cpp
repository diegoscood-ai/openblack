/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// serapeum_library.land's reading of a point: the same pieces the plants grow by, composed for any point, on synthetic places

#include <cstdint>

#include <vector>

#include <gtest/gtest.h>

#include "ModSdk/ModSdkScripts.h"
#include "ModWorldReads.h"

using namespace openblack;

namespace
{
/// A material's small picture, every box the one colour
std::vector<uint8_t> SmallOf(uint8_t r, uint8_t g, uint8_t b)
{
	std::vector<uint8_t> small;
	for (int i = 0; i < 32 * 32; ++i)
	{
		small.insert(small.end(), {r, g, b});
	}
	return small;
}

/// Two materials of that small picture, the cell's first and second
std::vector<LandMaterialInfo> TwoOf(const std::vector<uint8_t>& small)
{
	return {LandMaterialInfo {.type = 18, .small = small}, LandMaterialInfo {.type = 18, .small = small}};
}

mod_world::Inputs FlatGreen(const std::vector<LandMaterialInfo>& materials)
{
	return {.point = {5.0f, 5.0f},
	        .altitude = 30.0f,
	        .flags = 7U << k_ModSdkAmbientShift,
	        .drawn =
	            mod_ground::DrawnMaterials {.first = 18, .second = 18, .firstShare = 0.25f, .firstIndex = 0, .secondIndex = 1},
	        .materials = materials};
}
} // namespace

TEST(ModWorldReads, APointIsReadAsThePlantsReadTheirFoot)
{
	const auto green = TwoOf(SmallOf(60, 160, 50));
	const auto reading = mod_world::ReadingOf(FlatGreen(green));
	EXPECT_NEAR(reading.colour.r, 60.0f / 255.0f, 1e-5f);
	EXPECT_NEAR(reading.colour.g, 160.0f / 255.0f, 1e-5f);
	EXPECT_FLOAT_EQ(reading.slope, 0.0f);
	EXPECT_FLOAT_EQ(reading.altitude, 30.0f);
	EXPECT_FLOAT_EQ(reading.figureShare, 0.0f);
	// the biome is the plants' own of the same place
	const auto place = mod_biomes::Place {.colour = reading.colour, .altitude = 30.0f, .ambient = 7};
	EXPECT_EQ(reading.biome, mod_biomes::BiomeOf(place));
	EXPECT_EQ(reading.measures.green, mod_biomes::MeasuresOf(reading.colour).green);
}

TEST(ModWorldReads, WaterIsWaterAndTheSlopeIsTheHeightsRise)
{
	const auto green = TwoOf(SmallOf(60, 160, 50));
	auto inputs = FlatGreen(green);
	inputs.flags |= k_ModSdkGroundWater;
	EXPECT_EQ(mod_world::ReadingOf(inputs).biome, mod_biomes::Biome::Water);
	inputs = FlatGreen(green);
	inputs.heightsAlongX = {0.0f, 1.0f};
	EXPECT_NEAR(mod_world::ReadingOf(inputs).slope, 45.0f, 1e-3f);
}

TEST(ModWorldReads, AFiguresShareIsItsMaterialsShareWhereItsBoxesAre)
{
	const auto green = TwoOf(SmallOf(60, 160, 50));
	const std::vector<bool> everywhere(32 * 32, true);
	auto inputs = FlatGreen(green);
	inputs.firstFigure = &everywhere;
	EXPECT_FLOAT_EQ(mod_world::ReadingOf(inputs).figureShare, 0.25f);
	inputs.secondFigure = &everywhere;
	EXPECT_FLOAT_EQ(mod_world::ReadingOf(inputs).figureShare, 1.0f);
	// a cell with no block is read without colour or figure
	inputs.drawn.reset();
	EXPECT_FLOAT_EQ(mod_world::ReadingOf(inputs).figureShare, 0.0f);
	EXPECT_FLOAT_EQ(mod_world::ReadingOf(inputs).colour.g, 0.0f);
}

// a retexture mod's words for the material drawn most at a point (sdk.define.ground_words) are its biome and ground
// for the mods' reads; a material without words keeps what the land says
TEST(ModWorldReads, ARenamedTexturesWordsAreItsPointsBiomeAndGround)
{
	const auto green = TwoOf(SmallOf(60, 160, 50));
	auto inputs = FlatGreen(green);
	const auto plain = mod_world::ReadingOf(inputs);
	EXPECT_FALSE(plain.ground.has_value());
	// the second material is drawn most there (0.75 of it)
	const std::vector<int> biomes = {-1, static_cast<int>(mod_biomes::Biome::Desert)};
	const std::vector<int> grounds = {-1, 7};
	// the words themselves too: savanna, standing for the desert, on soil (k_ModSdkBiomeWords, k_ModSdkGroundWords)
	const std::vector<int> biomeWords = {-1, 3};
	const std::vector<int> groundWords = {-1, 6};
	inputs.wordBiomes = biomes;
	inputs.wordGrounds = grounds;
	inputs.biomeWords = biomeWords;
	inputs.groundWords = groundWords;
	const auto named = mod_world::ReadingOf(inputs);
	EXPECT_EQ(named.biome, mod_biomes::Biome::Desert);
	EXPECT_EQ(named.ground, 7U);
	EXPECT_EQ(named.biomeWord, 3U);
	EXPECT_EQ(named.groundWord, 6U);
	EXPECT_EQ(named.colour, plain.colour);
	// words for the other material only: nothing changes
	const std::vector<int> firstOnly = {static_cast<int>(mod_biomes::Biome::Snow), -1};
	inputs.wordBiomes = firstOnly;
	inputs.wordGrounds = {};
	inputs.biomeWords = {};
	inputs.groundWords = {};
	const auto other = mod_world::ReadingOf(inputs);
	EXPECT_EQ(other.biome, plain.biome);
	EXPECT_FALSE(other.ground.has_value());
}
