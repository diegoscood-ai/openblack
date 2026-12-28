/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The prints that things give the land without being in the map's cells, as the holder of a singing stone gives one:
// where a print lies, when the land takes it and the order the land paints them in
// (docs/wiki/world/terrain.md#the-prints-the-16th-step)

#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <vector>

#include <L3DFile.h>
#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include "ECS/LandFootprintRules.h"

using namespace openblack::ecs::land_footprints;

TEST(LandFootprintRules, AGroundPrintLiesAtTheMapPlaceOfItsThingWithNoTurn)
{
	// 1.0001 m is 6554 units of the map's fixed point, which is 1.00006104 m; the height is kept
	const auto placement = GroundPrintPlacement({1.0001f, -20.7f, 2.5f});
	EXPECT_EQ(std::bit_cast<uint32_t>(placement[9]), 0x3F800200u);
	EXPECT_EQ(placement[10], -20.7f);
	EXPECT_EQ(placement[11], 2.5f);
	const std::array<float, 9> axes {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
	for (size_t i = 0; i < axes.size(); ++i)
	{
		EXPECT_EQ(placement.at(i), axes.at(i)) << i;
	}
}

TEST(LandFootprintRules, GroundPrintsArePaintedNewestFirst)
{
	const std::vector<GroundPrintThing> things {
	    {.mesh = 7, .placement = GroundPrintPlacement({10.0f, 0.0f, 10.0f}), .made = 1},
	    {.mesh = 7, .placement = GroundPrintPlacement({20.0f, 0.0f, 10.0f}), .made = 0},
	    {.mesh = 7, .placement = GroundPrintPlacement({30.0f, 0.0f, 10.0f}), .made = 2},
	};
	EXPECT_EQ(GroundPrintOrder(things), (std::vector<size_t> {2, 0, 1}));
}

TEST(LandFootprintRules, APrintTheLandDidNotTakeIsNeverPainted)
{
	const std::vector<GroundPrintThing> things {
	    {.mesh = 7, .placement = GroundPrintPlacement({10.0f, 0.0f, 10.0f}), .made = 0, .printed = false},
	    {.mesh = 7, .placement = GroundPrintPlacement({20.0f, 0.0f, 10.0f}), .made = 1},
	};
	EXPECT_EQ(GroundPrintOrder(things), (std::vector<size_t> {1}));
}

TEST(LandFootprintRules, TheLandTakesNoSecondPrintOfAModelAtThePlaceOfAnother)
{
	const auto at = GroundPrintPlacement({10.0f, 3.0f, 10.0f});
	const std::vector<GroundPrintThing> things {{.mesh = 7, .placement = at, .made = 0}};
	// The same model with the same placement: not taken
	EXPECT_FALSE(IsNewGroundPrint(things, 7, at));
	// Another model at the same place, or the same model at another height: taken
	EXPECT_TRUE(IsNewGroundPrint(things, 8, at));
	EXPECT_TRUE(IsNewGroundPrint(things, 7, GroundPrintPlacement({10.0f, 5.0f, 10.0f})));
	// A print the land did not take does not keep a new one out
	const std::vector<GroundPrintThing> left {{.mesh = 7, .placement = at, .made = 0, .printed = false}};
	EXPECT_TRUE(IsNewGroundPrint(left, 7, at));
}

TEST(LandFootprintRules, APrintsBoxIsItsCornersAtItsPlace)
{
	const std::vector<glm::vec2> corners {{-2.0f, 1.0f}, {3.0f, -4.0f}, {0.5f, 6.0f}};
	const auto box = GroundPrintBox(corners, GroundPrintPlacement({100.0f, 0.0f, 200.0f}));
	EXPECT_EQ(box, glm::vec4(98.0f, 196.0f, 103.0f, 206.0f));
	// No corners: the box stays at nothing, wherever the thing is
	EXPECT_EQ(GroundPrintBox({}, GroundPrintPlacement({100.0f, 0.0f, 200.0f})), glm::vec4(0.0f));
}

TEST(LandFootprintRules, APrintsBoxIsTheBoundOfItsCornersThroughATurnedPlacement)
{
	// a placement turned a quarter about the upright, at (100, 200): x on the mesh goes along z on the ground
	std::array<float, 12> turned {};
	turned[0] = 0.0f;
	turned[2] = -1.0f;
	turned[6] = 1.0f;
	turned[8] = 0.0f;
	turned[9] = 100.0f;
	turned[11] = 200.0f;
	const std::vector<glm::vec2> corners {{-2.0f, 1.0f}, {3.0f, -4.0f}, {0.5f, 6.0f}};
	EXPECT_EQ(GroundPrintPoint(corners[0], turned), glm::vec2(101.0f, 202.0f));
	EXPECT_EQ(GroundPrintPoint(corners[1], turned), glm::vec2(96.0f, 197.0f));
	glm::vec4 bound {GroundPrintPoint(corners[0], turned), GroundPrintPoint(corners[0], turned)};
	for (const auto& corner : corners)
	{
		const auto point = GroundPrintPoint(corner, turned);
		bound = {std::min(bound.x, point.x), std::min(bound.y, point.y), std::max(bound.z, point.x),
		         std::max(bound.w, point.y)};
	}
	EXPECT_EQ(GroundPrintBox(corners, turned), bound);
}

TEST(LandFootprintRules, APrintMarksTheBlocksItsBoxReaches)
{
	// 160 m to a block, each side truncated toward zero
	const auto [low, high] = GroundPrintBlocks({159.0f, 320.0f, 481.0f, 639.9f});
	EXPECT_EQ(low, glm::ivec2(0, 2));
	EXPECT_EQ(high, glm::ivec2(3, 3));
	const auto [lowEdge, highEdge] = GroundPrintBlocks({-10.0f, -170.0f, 10.0f, 10.0f});
	EXPECT_EQ(lowEdge, glm::ivec2(0, -1));
	EXPECT_EQ(highEdge, glm::ivec2(0, 0));
}

TEST(LandFootprintRules, ATreesOrAForestsFootprintKeepsNoPlantOffButABuildingsAndAFieldsDo)
{
	// a building or a field: its mesh carries a footprint and it casts a shadow or asks for its print
	EXPECT_TRUE(KeepsPlantsOff(true, true, false));
	// vegetation, a tree (the patch under its crown) or a forest (one quad about all its trees): no paving
	EXPECT_FALSE(KeepsPlantsOff(true, true, true));
	// no footprint, or one the prints step does not print
	EXPECT_FALSE(KeepsPlantsOff(false, true, false));
	EXPECT_FALSE(KeepsPlantsOff(true, false, false));
}

// A footprint picture's runs: each row's runs of kept texels become quads, mapped as the picture's first triangle maps
// its texels to its corners (here a picture of 4 by 2 texels over a 40 by 20 quad, x along u and z along v)
TEST(LandFootprintRules, APicturesRunsOfKeptTexelsAreQuadsInTheFootprintsPlace)
{
	// alpha nibbles, row 0: 0 15 15 0; row 1: 15 0 0 15
	const std::vector<uint16_t> texels {0x0000, 0xF000, 0xF000, 0x0000, 0xF000, 0x0000, 0x0000, 0xF000};
	const std::array<glm::vec2, 3> corners {glm::vec2(0.0f, 0.0f), glm::vec2(40.0f, 0.0f), glm::vec2(0.0f, 20.0f)};
	const std::array<glm::vec2, 3> uv {glm::vec2(0.0f, 0.0f), glm::vec2(4.0f, 0.0f), glm::vec2(0.0f, 2.0f)};
	const auto runs = PictureRuns(4, 2, texels, corners, uv, [](uint8_t alpha) { return alpha != 0; });
	// row 0: one run (texels 1 and 2); row 1: two (texel 0 and texel 3); two triangles each
	ASSERT_EQ(runs.size(), 3u * 6u);
	EXPECT_EQ(runs[0], glm::vec2(10.0f, 0.0f));
	EXPECT_EQ(runs[1], glm::vec2(30.0f, 0.0f));
	EXPECT_EQ(runs[2], glm::vec2(30.0f, 10.0f));
	EXPECT_EQ(runs[5], glm::vec2(10.0f, 10.0f));
	EXPECT_EQ(runs[6], glm::vec2(0.0f, 10.0f));
	EXPECT_EQ(runs[7], glm::vec2(10.0f, 10.0f));
	EXPECT_EQ(runs[12], glm::vec2(30.0f, 10.0f));
	EXPECT_EQ(runs[14], glm::vec2(40.0f, 20.0f));
	// the other test: the texels below 15
	EXPECT_EQ(PictureRuns(4, 2, texels, corners, uv, [](uint8_t alpha) { return alpha < 15; }).size(), 3u * 6u);
	// a flat mapping or too few texels: none
	const std::array<glm::vec2, 3> flat {glm::vec2(0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(2.0f, 2.0f)};
	EXPECT_TRUE(PictureRuns(4, 2, texels, corners, flat, [](uint8_t) { return true; }).empty());
	EXPECT_TRUE(PictureRuns(4, 3, texels, corners, uv, [](uint8_t) { return true; }).empty());
}

namespace
{
/// The runs across a picture's middle row of its kept texels (first and last texel), from the game's mesh
std::vector<std::pair<int, int>> MiddleRowRuns(const openblack::l3d::L3DFootprint& footprint, bool water)
{
	const auto width = static_cast<int>(footprint.header.width);
	const auto height = static_cast<int>(footprint.header.height);
	const auto& pixels = footprint.entries.front().pixels;
	std::vector<std::pair<int, int>> runs;
	const int row = height / 2;
	for (int x = 0; x < width; ++x)
	{
		const auto alpha = static_cast<uint8_t>(pixels.at(static_cast<size_t>(row * width + x)) >> 12U);
		const bool kept = water ? alpha < 15 : alpha != 0;
		if (kept && (runs.empty() || runs.back().second != x - 1))
		{
			runs.emplace_back(x, x);
		}
		else if (kept)
		{
			runs.back().second = x;
		}
	}
	return runs;
}
} // namespace

// The game's stream prints (data\river.l3d and data\river2.l3d): one quad each, the same, 32 texels across the strip
// and 64 along it; the bed shows only in the middle (river2's alpha not 0 over texels 12 to 23 across) and the water
// lowers the land's alpha only over texels 12 to 19, so the plants' keep-off and the waterline come from the pictures,
// not the quads
TEST(LandFootprintRules, realDataTheStreamsBedAndWaterAreTheMiddleOfTheirPrintsPictures)
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	openblack::l3d::L3DFile channel;
	openblack::l3d::L3DFile bed;
	ASSERT_EQ(channel.Open(std::filesystem::path(game) / "Data" / "river.l3d"), openblack::l3d::L3DResult::Success);
	ASSERT_EQ(bed.Open(std::filesystem::path(game) / "Data" / "river2.l3d"), openblack::l3d::L3DResult::Success);
	ASSERT_TRUE(channel.GetFootprint().has_value());
	ASSERT_TRUE(bed.GetFootprint().has_value());
	const auto& water = *channel.GetFootprint();
	const auto& strip = *bed.GetFootprint();
	EXPECT_EQ(water.header.width, 32u);
	EXPECT_EQ(water.header.height, 64u);
	ASSERT_EQ(water.entries.front().triangles.size(), strip.entries.front().triangles.size());
	for (size_t i = 0; i < water.entries.front().triangles.size(); ++i)
	{
		for (size_t k = 0; k < 3; ++k)
		{
			EXPECT_EQ(water.entries.front().triangles[i].world[k].x, strip.entries.front().triangles[i].world[k].x);
			EXPECT_EQ(water.entries.front().triangles[i].world[k].y, strip.entries.front().triangles[i].world[k].y);
		}
	}
	EXPECT_EQ(MiddleRowRuns(strip, false), (std::vector<std::pair<int, int>> {{12, 23}}));
	EXPECT_EQ(MiddleRowRuns(water, true), (std::vector<std::pair<int, int>> {{12, 19}}));
}
