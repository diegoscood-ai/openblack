/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <vector>

#include <gtest/gtest.h>

#include "Graphics/ModPlantsPass.h"

using namespace openblack::graphics::mod_plants_pass;

namespace
{
/// A grow that counts its calls and gives each cell one plant
struct Counting
{
	size_t calls {0};
	std::vector<PlacedPlant> operator()(glm::u16vec2 cell)
	{
		++calls;
		return {PlacedPlant {.kind = 0, .foot = {cell.x, 0.0f, cell.y, 1.0f}}};
	}
};
} // namespace

TEST(ModPlantsPass, TheCellsWithinADistanceAreThoseOfTheirCentresNearestFirst)
{
	const auto cells = CellsWithin({1905.0f, 2605.0f}, 10.0f);
	ASSERT_EQ(cells.size(), 5u);
	EXPECT_EQ(cells[0], glm::u16vec2(190, 260));
	EXPECT_EQ(cells[1], glm::u16vec2(190, 259));
	EXPECT_EQ(cells[2], glm::u16vec2(189, 260));
	EXPECT_TRUE(CellsWithin({5.0f, 5.0f}, 0.0f).empty());
	// on the map only
	for (const auto cell : CellsWithin({2.0f, 2.0f}, 30.0f))
	{
		EXPECT_LT(cell.x, 512);
		EXPECT_LT(cell.y, 512);
	}
}

TEST(ModPlantsPass, ACellsPlantsAreMadeOnceAsItComesWithinReachAFewAFrame)
{
	PlantCache cache;
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	const View view {.distance = 30.0f, .density = 1.0f};
	const auto within = CellsWithin({1000.0f, 1000.0f}, 30.0f).size();
	EXPECT_TRUE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call));
	EXPECT_EQ(grow.calls, 8u);
	// the rest on the next frames, then nothing more
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 8, call))
	{
	}
	EXPECT_EQ(grow.calls, within);
	EXPECT_EQ(cache.Cells().size(), within);
	EXPECT_FALSE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call));
	EXPECT_EQ(grow.calls, within);
	// a step: the cells gone are dropped, the new ones made, the others kept
	const auto before = grow.calls;
	EXPECT_TRUE(cache.Update({1010.0f, 1000.0f}, view, 7, 100, call));
	EXPECT_LT(grow.calls - before, within);
	EXPECT_EQ(cache.Cells().size(), CellsWithin({1010.0f, 1000.0f}, 30.0f).size());
}

TEST(ModPlantsPass, AnotherLandOrKindsOrDensityMakesEveryCellAgain)
{
	PlantCache cache;
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	View view {.distance = 15.0f, .density = 1.0f};
	cache.Update({500.0f, 500.0f}, view, 1, 100, call);
	const auto first = grow.calls;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 2 * first);
	view.density = 0.5f;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 3 * first);
	// a farther distance only adds the cells come within it
	view.distance = 25.0f;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 3 * first + (CellsWithin({500.0f, 500.0f}, 25.0f).size() - first));
	cache.Clear();
	EXPECT_TRUE(cache.Cells().empty());
}

TEST(ModPlantsPass, AMeshPlantsRowTurnsAndScalesItToItsHeightAtItsFoot)
{
	const PlacedPlant plant {.kind = 0, .foot = {100.0f, 5.0f, 200.0f, 2.0f}, .turn = 0.25f};
	const auto row = MeshRowOf(plant, 0.5f);
	// four times the mesh's height, a quarter turn: x goes to -z
	EXPECT_NEAR(row[0].x, 0.0f, 1e-5f);
	EXPECT_NEAR(row[0].z, -4.0f, 1e-5f);
	EXPECT_FLOAT_EQ(row[1].y, 4.0f);
	EXPECT_NEAR(row[2].x, 4.0f, 1e-5f);
	EXPECT_EQ(row[3], glm::vec4(100.0f, 5.0f, 200.0f, 0.0f));
	// the land's light, no colour of its own, not faded
	EXPECT_EQ(row[4], glm::vec4(0.0f));
	EXPECT_FLOAT_EQ(row[0].w, 0.0f);
	EXPECT_FLOAT_EQ(MeshRowOf(plant, 0.0f)[1].y, 1.0f);
}

TEST(ModPlantsPass, TheHandBendsPlantsAwayFromItAndAlongItsMovementWithinItsRadius)
{
	const HandPush still {.point = {100.0f, 100.0f}, .above = 0.0f, .radius = 4.0f, .strength = 1.0f};
	// a plant 1 east of the hand, 2 tall: three quarters of its nearness, away to the east
	const auto east = HandBend({101.0f, 100.0f}, 2.0f, still);
	EXPECT_NEAR(east.x, 0.75f * 2.0f * k_MostBend, 1e-5f);
	EXPECT_NEAR(east.y, 0.0f, 1e-6f);
	// none at or beyond the radius, none from a hand too high, none with no strength
	EXPECT_EQ(HandBend({104.0f, 100.0f}, 2.0f, still), glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight}),
	          glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .strength = 0.0f}), glm::vec2(0.0f));
	// a hand half its height up bends half as much
	EXPECT_NEAR(
	    HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight / 2.0f, .radius = 4.0f})
	        .x,
	    east.x / 2.0f, 1e-5f);
	// moving north fast: the plant under it is pushed north, and no bend is more than its most
	const HandPush moving {.point = {100.0f, 100.0f}, .velocity = {0.0f, 20.0f}, .radius = 4.0f, .strength = 2.0f};
	const auto under = HandBend({100.0f, 100.0f}, 2.0f, moving);
	EXPECT_NEAR(under.x, 0.0f, 1e-6f);
	EXPECT_NEAR(under.y, 2.0f * k_MostBend, 1e-5f);
	EXPECT_LE(glm::length(HandBend({100.5f, 100.0f}, 2.0f, moving)), 2.0f * k_MostBend + 1e-5f);
}

TEST(ModPlantsPass, ABentPlantFollowsAPushQuicklyAndSpringsBackSlowly)
{
	const glm::vec2 push(1.0f, 0.0f);
	const auto pushed = SpringBend(glm::vec2(0.0f), push, 0.1f);
	EXPECT_GT(pushed.x, 0.9f);
	const auto back = SpringBend(push, glm::vec2(0.0f), 0.1f);
	EXPECT_GT(back.x, 0.5f);
	EXPECT_LT(back.x, 1.0f);
	// it comes to rest upright
	glm::vec2 bend = push;
	for (int frame = 0; frame < 300; ++frame)
	{
		bend = SpringBend(bend, glm::vec2(0.0f), 1.0f / 60.0f);
	}
	EXPECT_EQ(bend, glm::vec2(0.0f));
	EXPECT_EQ(SpringBend(push, push, 0.0f), push);
}

TEST(ModPlantsPass, TheCacheBendsThePlantsNearTheHandAndStandsThemUpAfter)
{
	PlantCache cache;
	cache.Update({1005.0f, 1005.0f}, View {.distance = 30.0f}, 1, 100, [](glm::u16vec2 cell) {
		return std::vector<PlacedPlant> {{.kind = 0, .foot = {(cell.x * 10.0f) + 5.0f, 0.0f, (cell.y * 10.0f) + 5.0f, 1.0f}}};
	});
	const auto bendAt = [&cache](uint32_t cell) {
		return glm::vec2(cache.Cells().at(cell).front().look.z, cache.Cells().at(cell).front().look.w);
	};
	const uint32_t near = (100U * 512U) + 100U;
	const uint32_t far = (102U * 512U) + 100U;
	// the hand 1 west of the plant of cell 100, 100
	cache.Bend(HandPush {.point = {1004.0f, 1005.0f}, .radius = 3.0f}, 0.5f);
	EXPECT_GT(bendAt(near).x, 0.0f);
	EXPECT_EQ(bendAt(far), glm::vec2(0.0f));
	// the hand gone up: the plant stands up again
	for (int frame = 0; frame < 300; ++frame)
	{
		cache.Bend(HandPush {.point = {1004.0f, 1005.0f}, .above = 50.0f, .radius = 3.0f}, 1.0f / 60.0f);
	}
	EXPECT_EQ(bendAt(near), glm::vec2(0.0f));
}

TEST(ModPlantsPass, AMeshPlantsBendShearsItsUprightSoItsTopMovesByTheBend)
{
	const PlacedPlant plant {.kind = 0, .foot = {0.0f, 0.0f, 0.0f, 2.0f}, .look = {0.0f, 0.0f, 0.3f, -0.2f}};
	const auto row = MeshRowOf(plant, 0.5f);
	// the mesh's top, 0.5 up, lands 0.3 east and 0.2 south of its foot
	EXPECT_NEAR(row[1].x * 0.5f, 0.3f, 1e-6f);
	EXPECT_NEAR(row[1].z * 0.5f, -0.2f, 1e-6f);
	EXPECT_FLOAT_EQ(row[1].y, 4.0f);
}

TEST(ModPlantsPass, TheSpritesAreTestedInDepthAsTheLandIsWithTheInvertedDepth)
{
	// the renderer's depth is inverted: nearer is greater, so a plant behind a hill fails and one in front passes
	EXPECT_EQ(k_SpriteState & BGFX_STATE_DEPTH_TEST_MASK, BGFX_STATE_DEPTH_TEST_GREATER);
	EXPECT_NE(k_SpriteState & BGFX_STATE_WRITE_Z, 0U);
	EXPECT_EQ(k_SpriteState & BGFX_STATE_BLEND_MASK, 0U);
}

TEST(ModPlantsPass, AFlatSpritesRowGivesItsTurnAndTheLandsSlopeUnderIt)
{
	// a quarter turn, the land rising 0.5 along x across the metre and falling 0.25 along z
	const auto lying = LyingOf(0.25f, {10.0f, 10.5f}, {10.0f, 9.75f});
	EXPECT_NEAR(lying.x, 0.0f, 1e-6f);
	EXPECT_NEAR(lying.y, 1.0f, 1e-6f);
	EXPECT_FLOAT_EQ(lying.z, 0.5f);
	EXPECT_FLOAT_EQ(lying.w, -0.25f);
	// unturned on flat land: its turn's cosine alone, so the shader tells it from an upright one's zeros
	EXPECT_EQ(LyingOf(0.0f, {3.0f, 3.0f}, {3.0f, 3.0f}), glm::vec4(1.0f, 0.0f, 0.0f, 0.0f));
}
