/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The object draw list's block stage (src/ECS/DrawList/BlockCull.h) against the original's rules: the box cull's
// outcodes (strict compares, "left only if not right", a NaN depth counted as near, no far side), the box centre's
// distance with its sum order pinned as bits, a culled block keeping its old state, the nearest-first insertion with
// ties and NaN, and the near clip's bands. Then the level of detail: the two lines' values at a land's creation,
// their rebuild from the camera (bits pinned, the axis tie and the straight-down camera), the corner sides with ties on
// the band's ends, every step and blending the corners give, and the seam bits. Synthetic values only; the one check on
// the original's data (Land1.lnd) skips without it.

#include <cmath>
#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "3D/AffineMatrix.h"
#include "ECS/DrawList/BlockCull.h"

using namespace openblack;
namespace draw_list = openblack::ecs::draw_list;

namespace
{
constexpr float k_NaN = std::numeric_limits<float>::quiet_NaN();

/// A matrix that leaves a point as it is: X = x, Y = y and the depth is z
affine::AffineMatrix Identity()
{
	return {};
}

/// The identity plus a translation
affine::AffineMatrix Translated(glm::vec3 t)
{
	affine::AffineMatrix m;
	m.m[9] = t.x;
	m.m[10] = t.y;
	m.m[11] = t.z;
	return m;
}

/// 8 corners, the first `count` at `a` and the rest at `b`
std::array<glm::vec3, 8> Corners(glm::vec3 a, size_t count, glm::vec3 b)
{
	std::array<glm::vec3, 8> corners {};
	for (size_t i = 0; i < corners.size(); ++i)
	{
		corners.at(i) = i < count ? a : b;
	}
	return corners;
}

std::array<glm::vec3, 8> AllAt(glm::vec3 a)
{
	return Corners(a, 8, a);
}

uint32_t Bits(float value)
{
	return std::bit_cast<uint32_t>(value);
}

/// A line across z: along (1, 0, 0) through (0, 0, z), so v = z - z' for a corner at z', whatever its x
draw_list::LodLine LineAtZ(float z, float halfWidth = 25.0f)
{
	return {.along = {1.0f, 0.0f, 0.0f}, .point = {0.0f, 0.0f, z}, .width = 2.0f * halfWidth, .halfWidth = halfWidth};
}

/// The inner line at z = 1000 and the outer one at z = 2000, each band 25 either side
draw_list::LodLines LinesAtZ(float inner = 1000.0f, float outer = 2000.0f)
{
	return {.inner = LineAtZ(inner), .outer = LineAtZ(outer)};
}

/// The step and blending the corners of the block at (0, z) give
std::pair<uint32_t, uint32_t> LodAtZ(float z, const draw_list::LodLines& lines = LinesAtZ())
{
	const auto lod = draw_list::ChooseBlockLod(glm::vec2(0.0f, z), lines);
	EXPECT_EQ(lod.meshLodType, 0u);
	return {lod.meshLod, lod.meshBlending};
}

std::filesystem::path Land1Path()
{
	if (const char* env = std::getenv("OPENBLACK_LAND1_LND"))
	{
		return env;
	}
	// the game folder every data-backed test reads; without it the test that needs Land1 skips
	if (const char* game = std::getenv("OPENBLACK_GAME_PATH"); game != nullptr && *game != '\0')
	{
		return std::filesystem::path(game) / "Data" / "Landscape" / "Land1.lnd";
	}
	return {};
}
} // namespace

TEST(DrawListBlocks, CornerOnAPlaneIsInside)
{
	// d at the near clip is not near; X == d is not right and X == -d is not left; the same for Y
	auto cull = draw_list::CullBlock(AllAt(glm::vec3(1.0f, 1.0f, 1.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_FALSE(cull.partlyOutside);
	cull = draw_list::CullBlock(AllAt(glm::vec3(-1.0f, -1.0f, 1.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_FALSE(cull.partlyOutside);
	// just past each plane, every corner: culled
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, 0.0f, 0.999f)), Identity(), 1.0f).visible);
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(1.001f, 0.0f, 1.0f)), Identity(), 1.0f).visible);
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(-1.001f, 0.0f, 1.0f)), Identity(), 1.0f).visible);
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, 1.001f, 1.0f)), Identity(), 1.0f).visible);
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, -1.001f, 1.0f)), Identity(), 1.0f).visible);
}

TEST(DrawListBlocks, LeftOnlyWhenNotRight)
{
	// a corner behind the camera (d = -2) at X = 0 is both "X > d" and "-d > X"; only right is set. With the other 4
	// corners left of the view, setting left for it too would fill the left mask and cull the block
	const glm::vec3 behind(0.0f, 0.0f, -2.0f);
	auto cull = draw_list::CullBlock(Corners(behind, 4, glm::vec3(-10.0f, 0.0f, 5.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_TRUE(cull.partlyOutside);
	// the same for Y: top, and only otherwise bottom
	cull = draw_list::CullBlock(Corners(behind, 4, glm::vec3(0.0f, -10.0f, 5.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_TRUE(cull.partlyOutside);
}

TEST(DrawListBlocks, OneSideForAllCornersCulls)
{
	EXPECT_FALSE(
	    draw_list::CullBlock(Corners(glm::vec3(10.0f, 0.0f, 5.0f), 4, glm::vec3(20.0f, 3.0f, 6.0f)), Identity(), 1.0f).visible);
	// every corner outside some side, but no side with all of them: visible
	const auto cull =
	    draw_list::CullBlock(Corners(glm::vec3(10.0f, 0.0f, 5.0f), 4, glm::vec3(-10.0f, 0.0f, 5.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_TRUE(cull.partlyOutside);
}

TEST(DrawListBlocks, PartlyOutside)
{
	const glm::vec3 inside(0.0f, 0.0f, 5.0f);
	auto cull = draw_list::CullBlock(AllAt(inside), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_FALSE(cull.partlyOutside);
	// one corner out of each side in turn
	for (const auto out : {glm::vec3(0.0f, 0.0f, 0.5f), glm::vec3(6.0f, 0.0f, 5.0f), glm::vec3(-6.0f, 0.0f, 5.0f),
	                       glm::vec3(0.0f, 6.0f, 5.0f), glm::vec3(0.0f, -6.0f, 5.0f)})
	{
		cull = draw_list::CullBlock(Corners(out, 1, inside), Identity(), 1.0f);
		EXPECT_TRUE(cull.visible);
		EXPECT_TRUE(cull.partlyOutside);
	}
}

TEST(DrawListBlocks, NaNDepthIsNear)
{
	// a NaN depth is not at or beyond the near clip, so it sets near, and no other compare holds
	auto cull = draw_list::CullBlock(Corners(glm::vec3(0.0f, 0.0f, k_NaN), 1, glm::vec3(0.0f, 0.0f, 5.0f)), Identity(), 1.0f);
	EXPECT_TRUE(cull.visible);
	EXPECT_TRUE(cull.partlyOutside);
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, 0.0f, k_NaN)), Identity(), 1.0f).visible);
}

TEST(DrawListBlocks, DepthIsTheThirdColumnAndTranslation)
{
	// d = z + t.z: with t.z = -3 a corner at z = 3.5 has d = 0.5, nearer than the near clip
	EXPECT_FALSE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, 0.0f, 3.5f)), Translated({0.0f, 0.0f, -3.0f}), 1.0f).visible);
	EXPECT_TRUE(draw_list::CullBlock(AllAt(glm::vec3(0.0f, 0.0f, 4.5f)), Translated({0.0f, 0.0f, -3.0f}), 1.0f).visible);
}

TEST(DrawListBlocks, DistanceToTheBoxCentre)
{
	// centre (160 + 80, 100 x 0.67 x 0.5 = 33.5, 320 + 80); the eye 3 and 4 away: 5, not 25
	EXPECT_EQ(draw_list::BlockDistance(glm::vec2(160.0f, 320.0f), 100, false, glm::vec3(243.0f, 37.5f, 400.0f)), 5.0f);
	// with the land reflection the centre is at y = 0
	EXPECT_EQ(draw_list::BlockDistance(glm::vec2(160.0f, 320.0f), 100, true, glm::vec3(243.0f, 4.0f, 400.0f)), 5.0f);
}

TEST(DrawListBlocks, DistanceSumOrder)
{
	// (dz dz + dy dy) + dx dx, then the root. Here the other order, (dx dx + dy dy) + dz dz, is one bit lower
	const glm::vec3 eye(159.6f, 177.2f, 248.8f);
	const float distance = draw_list::BlockDistance(glm::vec2(0.0f), 0, true, eye);
	EXPECT_EQ(std::bit_cast<uint32_t>(distance), 0x4380ACE8u);
	const float dx = 80.0f - eye.x;
	const float dy = 0.0f - eye.y;
	const float dz = 80.0f - eye.z;
	EXPECT_EQ(std::bit_cast<uint32_t>(std::sqrt((dx * dx + dy * dy) + dz * dz)), 0x4380ACE7u);
}

TEST(DrawListBlocks, VisibleBlockTakesTheNewState)
{
	// the block at (0, 0) with height 0: X in -80..80 and the depth 1000..1160, inside every side
	draw_list::DrawCamera camera;
	camera.worldToClipping = Translated({-80.0f, 0.0f, 1000.0f});
	camera.nearW = 1.0f;
	camera.eye = glm::vec3(80.0f, 3.0f, 84.0f);
	const draw_list::BlockState previous {
	    .distance = 7.0f, .visibility = 0x8u | draw_list::k_LandClipBit, .partlyOutside = true};
	auto next = draw_list::NextBlockState(previous, glm::vec2(0.0f), 0, camera, LinesAtZ());
	EXPECT_EQ(next.visibility, 0x8u | draw_list::k_LandClipBit | draw_list::k_InViewBit | draw_list::k_InViewSecondBit);
	EXPECT_FALSE(next.partlyOutside);
	EXPECT_EQ(next.distance, 5.0f);
	// X 1000..1160 against the depth 1000..1160: some corners right of the view, not all
	camera.worldToClipping = Translated({1000.0f, 0.0f, 1000.0f});
	next = draw_list::NextBlockState(previous, glm::vec2(0.0f), 0, camera, LinesAtZ());
	EXPECT_TRUE(next.partlyOutside);
}

TEST(DrawListBlocks, CulledBlockKeepsItsDistanceAndLandClipBit)
{
	// every depth below 0: culled
	draw_list::DrawCamera camera;
	camera.worldToClipping = Translated({0.0f, 0.0f, -1000.0f});
	camera.nearW = 1.0f;
	camera.eye = glm::vec3(80.0f, 3.0f, 84.0f);
	const draw_list::BlockState previous {.distance = 7.0f,
	                                      .visibility = 0x8u | draw_list::k_LandClipBit | draw_list::k_InViewBit |
	                                                    draw_list::k_InViewSecondBit,
	                                      .partlyOutside = true};
	const auto next = draw_list::NextBlockState(previous, glm::vec2(0.0f), 0, camera, LinesAtZ());
	EXPECT_EQ(next.visibility, 0x8u | draw_list::k_LandClipBit);
	EXPECT_TRUE(next.partlyOutside);
	EXPECT_EQ(next.distance, 7.0f);
}

TEST(DrawListBlocks, VisibleBlockTakesItsLodAndKeepsItsSeams)
{
	draw_list::DrawCamera camera;
	camera.worldToClipping = Translated({-80.0f, 0.0f, 1000.0f});
	camera.nearW = 1.0f;
	const draw_list::BlockState previous {.lod = {.meshLod = 2, .meshBlending = 4, .meshLodType = 5}};
	// the block's z 0..160, well inside the inner line at 1000: full detail
	auto next = draw_list::NextBlockState(previous, glm::vec2(0.0f), 0, camera, LinesAtZ());
	EXPECT_EQ(next.lod.meshLod, 0u);
	EXPECT_EQ(next.lod.meshBlending, 0u);
	EXPECT_EQ(next.lod.meshLodType, 5u);
	// both lines behind the block: quarter detail
	next = draw_list::NextBlockState({}, glm::vec2(0.0f), 0, camera, LinesAtZ(-500.0f, -300.0f));
	EXPECT_EQ(next.lod.meshLod, 2u);
	EXPECT_EQ(next.lod.meshBlending, 4u);
}

TEST(DrawListBlocks, CulledBlockTakesStepZeroBlendingFourAndKeepsItsSeams)
{
	draw_list::DrawCamera camera;
	camera.worldToClipping = Translated({0.0f, 0.0f, -1000.0f});
	camera.nearW = 1.0f;
	const draw_list::BlockState previous {.lod = {.meshLod = 2, .meshBlending = 3, .meshLodType = 9}};
	const auto next = draw_list::NextBlockState(previous, glm::vec2(0.0f), 0, camera, LinesAtZ());
	EXPECT_EQ(next.lod.meshLod, 0u);
	EXPECT_EQ(next.lod.meshBlending, 4u);
	EXPECT_EQ(next.lod.meshLodType, 9u);
}

TEST(DrawListBlocks, ALandLoadClearsEverythingButTheDistance)
{
	const auto state = draw_list::InitialBlockState(12.5f);
	EXPECT_EQ(state.visibility, 0u); // the land clip's last result too: a block's first kept triangle is a change
	EXPECT_FALSE(state.partlyOutside);
	EXPECT_EQ(state.lod.meshLod, 0u);
	EXPECT_EQ(state.lod.meshBlending, 0u);
	EXPECT_EQ(state.lod.meshLodType, 0u);
	EXPECT_EQ(state.distance, 12.5f);
}

TEST(DrawListBlocks, SortNearestFirstLaterBlockFirstOnATie)
{
	const auto in = [](float distance) {
		return draw_list::BlockState {.distance = distance, .visibility = draw_list::k_InViewBit};
	};
	const std::vector<draw_list::BlockState> blocks {
	    in(5.0f), in(3.0f), {.distance = 0.5f, .visibility = draw_list::k_LandClipBit}, in(5.0f), in(1.0f)};
	std::vector<uint16_t> out {9, 9, 9};
	draw_list::SortVisible(blocks, out);
	// block 2 is not in view; block 3 ties with block 0 and goes before it
	EXPECT_EQ(out, (std::vector<uint16_t> {4, 1, 3, 0}));
}

TEST(DrawListBlocks, SortNaN)
{
	const auto in = [](float distance) {
		return draw_list::BlockState {.distance = distance, .visibility = draw_list::k_InViewBit};
	};
	std::vector<uint16_t> out;
	// a NaN distance compares unordered with every block, so the walk passes them all: it goes last
	draw_list::SortVisible(std::vector {in(2.0f), in(k_NaN), in(1.0f)}, out);
	EXPECT_EQ(out, (std::vector<uint16_t> {2, 0, 1}));
	// and a NaN already in the list is walked past
	draw_list::SortVisible(std::vector {in(k_NaN), in(3.0f), in(2.0f)}, out);
	EXPECT_EQ(out, (std::vector<uint16_t> {0, 2, 1}));
}

// The blocks the land's stamps are written into: those whose cull set bit 2 (the land pass rewrites only bit 0), by
// their slot (block x << 5) + block z
TEST(DrawListBlocks, DrawnBlocksAreTheCullsBitTwo)
{
	const std::vector<draw_list::BlockState> blocks {
	    {.visibility = draw_list::k_InViewBit | draw_list::k_InViewSecondBit},
	    {.visibility = draw_list::k_InViewSecondBit}, // the land pass found no front triangle: still drawn
	    {.visibility = draw_list::k_InViewBit | draw_list::k_LandClipBit},
	    {.visibility = 0}};
	const std::vector<glm::ivec2> coords {{3, 4}, {1, 1}, {0, 7}, {0, 8}};
	const auto drawn = draw_list::DrawnBlocks(blocks, coords, draw_list::k_BlocksPerSide);
	ASSERT_EQ(drawn.size(), draw_list::k_BlockLookupSize);
	EXPECT_EQ(drawn.at((3u << 5u) + 4u), 1);
	EXPECT_EQ(drawn.at(33u), 1);
	EXPECT_EQ(drawn.at(7u), 0);
	EXPECT_EQ(drawn.at(8u), 0);
	EXPECT_EQ(std::count(drawn.begin(), drawn.end(), uint8_t {1}), 2);
	// a block off the grid (x 32 on the original's 32 blocks a side) marks nothing
	const std::vector<glm::ivec2> outside {{32, 0}, {0, 1}, {0, 2}, {0, 3}};
	const auto inTable = draw_list::DrawnBlocks(blocks, outside, draw_list::k_BlocksPerSide);
	EXPECT_EQ(inTable.at(1u), 1);
	EXPECT_EQ(std::count(inTable.begin(), inTable.end(), uint8_t {1}), 1);
	// on a land of 64 blocks a side the grid is 64 by 64: the block 40, 50 at 40 x 64 + 50
	const std::vector<glm::ivec2> big {{40, 50}, {63, 63}, {0, 7}, {0, 8}};
	const auto wide = draw_list::DrawnBlocks(blocks, big, 64);
	ASSERT_EQ(wide.size(), 64u * 64u);
	EXPECT_EQ(wide.at((40u * 64u) + 50u), 1);
	EXPECT_EQ(wide.at((63u * 64u) + 63u), 1);
	EXPECT_EQ(std::count(wide.begin(), wide.end(), uint8_t {1}), 2);
	// written in place over the last frame's: the same entries, the last frame's marks gone, its room kept
	auto kept = wide;
	const auto* room = kept.data();
	draw_list::DrawnBlocksInto(blocks, outside, 64, kept);
	EXPECT_EQ(kept, draw_list::DrawnBlocks(blocks, outside, 64));
	EXPECT_EQ(kept.data(), room);
	// with the drawn entries listed: the same grid, frame after frame, clearing only the last frame's entries; the list
	// in entry order (40 x 64 + 50 = 2610, 63 x 64 + 63 = 4095; then outside's on 64 a side: (0, 1) at 1 and (32, 0) at
	// 32 x 64 = 2048)
	std::vector<uint8_t> told;
	std::vector<uint16_t> slots;
	draw_list::DrawnBlocksInto(blocks, big, 64, told, slots);
	EXPECT_EQ(told, wide);
	EXPECT_EQ(slots, (std::vector<uint16_t> {2610, 4095}));
	draw_list::DrawnBlocksInto(blocks, outside, 64, told, slots);
	EXPECT_EQ(told, draw_list::DrawnBlocks(blocks, outside, 64));
	EXPECT_EQ(slots, (std::vector<uint16_t> {1, 2048}));
	// another side: the grid made again
	draw_list::DrawnBlocksInto(blocks, coords, 32, told, slots);
	EXPECT_EQ(told, drawn);
}

TEST(DrawListBlocks, NearClipBands)
{
	EXPECT_EQ(draw_list::NearClipFor(10.0f, true), 0.1f);
	EXPECT_EQ(draw_list::NearClipFor(0.0f, false), 0.3f);
	EXPECT_EQ(draw_list::NearClipFor(-5.0f, false), 0.3f);
	EXPECT_EQ(draw_list::NearClipFor(k_NaN, false), 0.3f);
	// (h x 0.05) x 3.2 + 0.3
	EXPECT_EQ(std::bit_cast<uint32_t>(draw_list::NearClipFor(0.5f, false)), 0x3EC28F5Du);
	EXPECT_EQ(std::bit_cast<uint32_t>(draw_list::NearClipFor(10.0f, false)), 0x3FF33334u);
	EXPECT_EQ(draw_list::NearClipFor(20.0f, false), 3.5f);
	EXPECT_EQ(draw_list::NearClipFor(25.0f, false), 3.5f);
}

TEST(DrawListBlocks, LodLinesAtLandCreation)
{
	const auto& start = draw_list::k_StartLodLines;
	EXPECT_EQ(start.inner.distance, 300.0f);
	EXPECT_EQ(start.inner.width, 50.0f);
	EXPECT_EQ(start.inner.halfWidth, 25.0f);
	EXPECT_EQ(start.outer.distance, 600.0f);
	EXPECT_EQ(start.outer.width, 50.0f);
	EXPECT_EQ(start.outer.halfWidth, 25.0f);
	EXPECT_EQ(start.inner.along, glm::vec3(1.0f, 0.0f, 0.0f));
	EXPECT_EQ(start.inner.point, glm::vec3(0.0f));

	// index 4 sets both afresh, the direction and point included
	draw_list::LodLines moved = start;
	moved.inner.along = moved.outer.along = glm::vec3(0.0f, 0.0f, -1.0f);
	moved.inner.point = moved.outer.point = glm::vec3(5.0f, 0.0f, 6.0f);
	const auto lines = draw_list::LodLinesAtLandCreation(moved, 4);
	EXPECT_EQ(lines.inner.distance, 1600.0f);
	EXPECT_EQ(lines.inner.width, 550.0f);
	EXPECT_EQ(lines.inner.halfWidth, 275.0f);
	EXPECT_EQ(lines.outer.distance, 2500.0f);
	EXPECT_EQ(lines.outer.width, 550.0f);
	EXPECT_EQ(lines.outer.halfWidth, 275.0f);
	EXPECT_EQ(lines.inner.along, glm::vec3(1.0f, 0.0f, 0.0f));
	EXPECT_EQ(lines.outer.point, glm::vec3(0.0f));

	// any other index leaves them as they are
	for (const int32_t index : {0, 1, 2, 3})
	{
		const auto kept = draw_list::LodLinesAtLandCreation(moved, index);
		EXPECT_EQ(kept.inner.distance, 300.0f) << index;
		EXPECT_EQ(kept.outer.distance, 600.0f) << index;
		EXPECT_EQ(kept.inner.point, glm::vec3(5.0f, 0.0f, 6.0f)) << index;
		EXPECT_EQ(kept.outer.along, glm::vec3(0.0f, 0.0f, -1.0f)) << index;
	}
}

TEST(DrawListBlocks, LodLineAlongTheAxes)
{
	// looking along +z from (100, 50, 200): the line 1600 ahead is z = 1800, across x
	draw_list::LodLine line = draw_list::k_StartLodLines.inner;
	line.distance = 1600.0f;
	auto rebuilt = draw_list::RebuildLodLine(line, glm::vec3(100.0f, 50.0f, 200.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	EXPECT_EQ(rebuilt.along, glm::vec3(1.0f, 0.0f, 0.0f));
	EXPECT_EQ(rebuilt.point, glm::vec3(0.0f, 0.0f, 1800.0f));
	EXPECT_EQ(rebuilt.distance, 1600.0f);
	EXPECT_EQ(rebuilt.halfWidth, 25.0f);
	// the camera's side is near
	EXPECT_EQ(draw_list::SideOfLine(rebuilt, 9999.0f, 1700.0f), draw_list::LineSide::Near);
	EXPECT_EQ(draw_list::SideOfLine(rebuilt, -9999.0f, 1900.0f), draw_list::LineSide::Far);

	// looking along +x: the line is x = 100 + 1600, across z
	rebuilt = draw_list::RebuildLodLine(line, glm::vec3(100.0f, 50.0f, 200.0f), glm::vec3(1.0f, 0.0f, 0.0f));
	EXPECT_EQ(rebuilt.along, glm::vec3(0.0f, 0.0f, -1.0f));
	EXPECT_EQ(rebuilt.point.x, 1700.0f);
	EXPECT_EQ(draw_list::SideOfLine(rebuilt, 1600.0f, 9999.0f), draw_list::LineSide::Near);
	EXPECT_EQ(draw_list::SideOfLine(rebuilt, 1800.0f, -9999.0f), draw_list::LineSide::Far);
}

TEST(DrawListBlocks, LodLineBits)
{
	const glm::vec3 eye(1234.5f, 87.25f, 2345.75f);
	draw_list::LodLine line = draw_list::k_StartLodLines.inner;
	line.distance = 1600.0f;
	// the line runs more across x than z: the point is on x = 0
	auto rebuilt = draw_list::RebuildLodLine(line, eye, glm::vec3(0.48f, -0.6f, 0.64f));
	EXPECT_EQ(Bits(rebuilt.along.x), 0x3F4CCCCCu);
	EXPECT_EQ(Bits(rebuilt.along.y), 0x0u);
	EXPECT_EQ(Bits(rebuilt.along.z), 0xBF199999u);
	EXPECT_EQ(Bits(rebuilt.point.x), 0x0u);
	EXPECT_EQ(Bits(rebuilt.point.z), 0x45B1CEA0u);
	// more across z: the point is on z = 0, and the reciprocal's sign reaches the zero components
	line.distance = 2500.0f;
	rebuilt = draw_list::RebuildLodLine(line, eye, glm::vec3(0.64f, -0.6f, 0.48f));
	EXPECT_EQ(Bits(rebuilt.along.x), 0x3F199999u);
	EXPECT_EQ(Bits(rebuilt.along.z), 0xBF4CCCCCu);
	EXPECT_EQ(Bits(rebuilt.point.x), 0x45D51220u);
	EXPECT_EQ(Bits(rebuilt.point.y), 0x80000000u);
	EXPECT_EQ(Bits(rebuilt.point.z), 0x80000000u);
}

TEST(DrawListBlocks, LodLineTieGoesToTheXAxis)
{
	// equal squares: the strict compare does not take z = 0, so the point is on x = 0
	draw_list::LodLine line = draw_list::k_StartLodLines.inner;
	line.distance = 1600.0f;
	const auto rebuilt = draw_list::RebuildLodLine(line, glm::vec3(10.0f, 20.0f, 30.0f), glm::vec3(0.6f, 0.0f, 0.6f));
	EXPECT_EQ(Bits(rebuilt.along.x), 0x3F3504F3u);
	EXPECT_EQ(Bits(rebuilt.along.z), 0xBF3504F3u);
	EXPECT_EQ(Bits(rebuilt.point.x), 0x0u);
	EXPECT_EQ(Bits(rebuilt.point.z), 0x44F50001u);
}

TEST(DrawListBlocks, StraightDownKeepsLastFramesPoint)
{
	draw_list::LodLine line = draw_list::k_StartLodLines.inner;
	line.distance = 1600.0f;
	line.point = glm::vec3(7.0f, 8.0f, 9.0f);
	// 0.01 squared is the threshold itself, and the compare is strict
	auto rebuilt = draw_list::RebuildLodLine(line, glm::vec3(10.0f, 20.0f, 30.0f), glm::vec3(0.01f, -0.9999f, 0.0f));
	EXPECT_EQ(rebuilt.point, glm::vec3(7.0f, 8.0f, 9.0f));
	EXPECT_EQ(Bits(rebuilt.along.x), 0x0u);
	EXPECT_EQ(Bits(rebuilt.along.z), 0xBC23D70Au);
	// both below: the direction stays unscaled
	rebuilt = draw_list::RebuildLodLine(line, glm::vec3(10.0f, 20.0f, 30.0f), glm::vec3(0.0099f, -0.9999f, 0.0099f));
	EXPECT_EQ(rebuilt.point, glm::vec3(7.0f, 8.0f, 9.0f));
	EXPECT_EQ(rebuilt.along.x, 0.0099f);
	EXPECT_EQ(rebuilt.along.z, -0.0099f);
	// straight down: the same
	rebuilt = draw_list::RebuildLodLine(line, glm::vec3(10.0f, 20.0f, 30.0f), glm::vec3(0.0f, -1.0f, 0.0f));
	EXPECT_EQ(rebuilt.point, glm::vec3(7.0f, 8.0f, 9.0f));
	EXPECT_EQ(rebuilt.along.x, 0.0f);
	EXPECT_EQ(rebuilt.along.z, 0.0f);
	// both lines at once
	const auto lines = draw_list::RebuildLodLines(LinesAtZ(), glm::vec3(0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
	EXPECT_EQ(lines.inner.point.z, 1000.0f);
	EXPECT_EQ(lines.outer.point.z, 2000.0f);
}

TEST(DrawListBlocks, SideOfLineTiesAreInTheBand)
{
	const auto line = LineAtZ(1000.0f);
	EXPECT_EQ(draw_list::SideOfLine(line, 0.0f, 974.0f), draw_list::LineSide::Near);
	EXPECT_EQ(draw_list::SideOfLine(line, 0.0f, 975.0f), draw_list::LineSide::Band);
	EXPECT_EQ(draw_list::SideOfLine(line, 0.0f, 1000.0f), draw_list::LineSide::Band);
	EXPECT_EQ(draw_list::SideOfLine(line, 0.0f, 1025.0f), draw_list::LineSide::Band);
	EXPECT_EQ(draw_list::SideOfLine(line, 0.0f, 1026.0f), draw_list::LineSide::Far);
	// a NaN distance is far
	EXPECT_EQ(draw_list::SideOfLine(LineAtZ(k_NaN), 0.0f, 0.0f), draw_list::LineSide::Far);
	// across x: v = (x - point.x) along.z
	const draw_list::LodLine acrossX {.along = {0.0f, 0.0f, -1.0f}, .point = {1000.0f, 0.0f, 0.0f}, .halfWidth = 25.0f};
	EXPECT_EQ(draw_list::SideOfLine(acrossX, 974.0f, 5.0f), draw_list::LineSide::Near);
	EXPECT_EQ(draw_list::SideOfLine(acrossX, 1025.0f, 5.0f), draw_list::LineSide::Band);
	EXPECT_EQ(draw_list::SideOfLine(acrossX, 1026.0f, 5.0f), draw_list::LineSide::Far);
}

TEST(DrawListBlocks, LodFromTheInnerLine)
{
	using Lod = std::pair<uint32_t, uint32_t>;
	// all 4 corners near: full detail
	EXPECT_EQ(LodAtZ(0.0f), Lod(0u, 0u));
	EXPECT_EQ(LodAtZ(814.0f), Lod(0u, 0u));
	// the far side's corners on the band's near end: in the band
	EXPECT_EQ(LodAtZ(815.0f), Lod(0u, 1u));
	// the near side's corners on the band's far end: in the band
	EXPECT_EQ(LodAtZ(1025.0f), Lod(0u, 1u));
	// near and far corners, none in the band: across the line
	EXPECT_EQ(LodAtZ(920.0f), Lod(0u, 1u));
	// all far: half detail, unless the outer line says otherwise
	EXPECT_EQ(LodAtZ(1026.0f), Lod(1u, 2u));
}

TEST(DrawListBlocks, LodFromTheOuterLine)
{
	using Lod = std::pair<uint32_t, uint32_t>;
	EXPECT_EQ(LodAtZ(1814.0f), Lod(1u, 2u));
	EXPECT_EQ(LodAtZ(1815.0f), Lod(1u, 3u));
	EXPECT_EQ(LodAtZ(1850.0f), Lod(1u, 3u));
	EXPECT_EQ(LodAtZ(1920.0f), Lod(1u, 3u));
	EXPECT_EQ(LodAtZ(2025.0f), Lod(1u, 3u));
	EXPECT_EQ(LodAtZ(2026.0f), Lod(2u, 4u));
	// the outer line is only asked when every corner is past the inner one
	EXPECT_EQ(LodAtZ(920.0f, LinesAtZ(1000.0f, 1000.0f)), Lod(0u, 1u));
	// NaN lines: every corner far of both
	EXPECT_EQ(LodAtZ(0.0f, LinesAtZ(k_NaN, k_NaN)), Lod(2u, 4u));
	// the corners at x + 160 count too
	const draw_list::LodLine acrossX {.along = {0.0f, 0.0f, -1.0f}, .point = {1000.0f, 0.0f, 0.0f}, .halfWidth = 25.0f};
	const auto lod = draw_list::ChooseBlockLod(glm::vec2(815.0f, 0.0f), {.inner = acrossX, .outer = acrossX});
	EXPECT_EQ(lod.meshLod, 0u);
	EXPECT_EQ(lod.meshBlending, 1u);
}

namespace
{
using Lookup = std::array<uint16_t, draw_list::k_BlockLookupSize>;

/// Puts block `index` (from 1) at (x, z) of the block grid
void Place(Lookup& lookup, int x, int z, uint16_t index)
{
	lookup.at(static_cast<size_t>(x) * 32 + static_cast<size_t>(z)) = index;
}

draw_list::BlockState WithStep(uint32_t meshLod, uint32_t meshBlending = 0)
{
	return {.lod = {.meshLod = meshLod, .meshBlending = meshBlending}};
}
} // namespace

TEST(DrawListBlocks, SeamBitsTowardsCoarserNeighbours)
{
	Lookup lookup {};
	Place(lookup, 5, 5, 1);
	Place(lookup, 4, 5, 2);
	Place(lookup, 5, 4, 3);
	Place(lookup, 5, 6, 4);
	Place(lookup, 6, 5, 5);
	std::vector<draw_list::BlockState> blocks {WithStep(0), WithStep(1), WithStep(1), WithStep(2), WithStep(1)};
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 15u);
	// one bit each
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 1, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamHigherZ);
	blocks = {WithStep(0), WithStep(1), WithStep(0), WithStep(0), WithStep(0)};
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamLowerX);
	blocks = {WithStep(0), WithStep(0), WithStep(1), WithStep(0), WithStep(0)};
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamLowerZ);
	blocks = {WithStep(0), WithStep(0), WithStep(0), WithStep(0), WithStep(1)};
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamHigherX);
	// an equal or finer neighbour, and a culled one (step 0 whatever its blending), give none
	blocks = {WithStep(1), WithStep(1), WithStep(0), WithStep(0, 4), WithStep(1)};
	EXPECT_EQ(draw_list::SeamBits({5, 5}, 1, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
	// no block there
	EXPECT_EQ(draw_list::SeamBits({20, 20}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
}

TEST(DrawListBlocks, SeamBitsStayOnTheGrid)
{
	const std::vector<draw_list::BlockState> blocks {WithStep(2), WithStep(2)};
	// the lookup entry before (5, 0) is (4, 31), which is not its z - 1 neighbour
	Lookup lookup {};
	Place(lookup, 4, 31, 1);
	EXPECT_EQ(draw_list::SeamBits({5, 0}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
	EXPECT_EQ(draw_list::SeamBits({4, 30}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamHigherZ);
	// the entry after (5, 31) is (6, 0), which is not its z + 1 neighbour
	lookup = {};
	Place(lookup, 6, 0, 1);
	EXPECT_EQ(draw_list::SeamBits({5, 31}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
	EXPECT_EQ(draw_list::SeamBits({6, 1}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamLowerZ);
	// nothing is read past the grid's corners
	lookup = {};
	Place(lookup, 0, 0, 1);
	Place(lookup, 31, 31, 2);
	EXPECT_EQ(draw_list::SeamBits({0, 0}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
	EXPECT_EQ(draw_list::SeamBits({31, 31}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
	EXPECT_EQ(draw_list::SeamBits({1, 0}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamLowerX);
	EXPECT_EQ(draw_list::SeamBits({30, 31}, 0, lookup, blocks, draw_list::k_BlocksPerSide), draw_list::k_SeamHigherX);
}

TEST(DrawListBlocks, MarkSeamsRewritesEveryBlock)
{
	Lookup lookup {};
	Place(lookup, 5, 5, 1);
	Place(lookup, 6, 5, 2);
	Place(lookup, 7, 5, 3);
	std::vector<draw_list::BlockState> blocks {WithStep(0), WithStep(1), WithStep(2)};
	blocks[0].lod.meshLodType = 4;
	blocks[2].lod.meshLodType = 15;
	const std::vector<glm::ivec2> coords {{5, 5}, {6, 5}, {7, 5}};
	draw_list::MarkSeams(blocks, coords, lookup, draw_list::k_BlocksPerSide);
	EXPECT_EQ(blocks[0].lod.meshLodType, draw_list::k_SeamHigherX);
	EXPECT_EQ(blocks[1].lod.meshLodType, draw_list::k_SeamHigherX);
	EXPECT_EQ(blocks[2].lod.meshLodType, 0u);
	// the steps are left as they were
	EXPECT_EQ(blocks[1].lod.meshLod, 1u);
}

// No synthetic twin: the block numbers are Land1.lnd's own data, which the land file reader only copies; the sort's
// tie order is pinned on synthetic blocks by SortNearestFirstLaterBlockFirstOnATie
TEST(DrawListBlocks, Land1BlocksInFileOrder)
{
	// the sort takes the blocks in index order, so its tie order is the original's when our block i is its block
	// i + 1 (its slot 0 is never used)
	const auto path = Land1Path();
	if (!std::filesystem::exists(path))
	{
		GTEST_SKIP() << "no Land1.lnd at " << path.string();
	}
	lnd::LNDFile file;
	ASSERT_EQ(file.Open(path), lnd::LNDResult::Success);
	const auto& blocks = file.GetBlocks();
	ASSERT_FALSE(blocks.empty());
	for (size_t i = 0; i < blocks.size(); ++i)
	{
		EXPECT_EQ(blocks[i].index, i + 1) << "block " << i;
	}
}

namespace
{
/// SortVisible as it was made before its sort: the list one block at a time, each put before the first listed one not
/// nearer (walking past an unordered compare)
std::vector<uint16_t> SortVisibleByInsertion(std::span<const draw_list::BlockState> blocks)
{
	std::vector<uint16_t> out;
	for (size_t i = 0; i < blocks.size(); ++i)
	{
		const auto& block = blocks[i];
		if ((block.visibility & draw_list::k_InViewBit) == 0)
		{
			continue;
		}
		const auto at = std::ranges::find_if(out, [&](uint16_t listed) { return blocks[listed].distance >= block.distance; });
		out.insert(at, static_cast<uint16_t>(i));
	}
	return out;
}
} // namespace

// The visible blocks sorted give the order the list made one block at a time gave, on random sets of up to 4,096
// blocks (a 64 by 64-block land): few distances (many ties), many, the blocks in view or not, with 0 and -0, the
// infinities, and a NaN among them (made one at a time then)
TEST(DrawListBlocks, TheSortGivesTheOrderOfTheListMadeOneBlockAtATime)
{
	uint32_t seed = 20261219u;
	const auto next = [&seed]() {
		seed = (seed * 1664525u) + 1013904223u;
		return seed >> 8U;
	};
	for (int round = 0; round < 60; ++round)
	{
		const size_t count = round < 50 ? 1U + (next() % 4096U) : 4096U;
		const uint32_t values = round % 3 == 0 ? 4U : (round % 3 == 1 ? 200U : 1000000U);
		std::vector<draw_list::BlockState> blocks(count);
		for (auto& block : blocks)
		{
			block.distance = static_cast<float>(next() % values) * 2.5f;
			block.visibility = (next() % 4U) != 0 ? draw_list::k_InViewBit : draw_list::k_LandClipBit;
		}
		if (round % 5 == 4 && count > 3)
		{
			blocks[0].distance = -0.0f;
			blocks[1].distance = 0.0f;
			blocks[2].distance = std::numeric_limits<float>::infinity();
			blocks[3].distance = -std::numeric_limits<float>::infinity();
		}
		if (round % 7 == 6 && count > 1)
		{
			blocks[count / 2].distance = std::numeric_limits<float>::quiet_NaN();
			blocks[count / 2].visibility = draw_list::k_InViewBit;
		}
		std::vector<uint16_t> out {1, 2, 3};
		draw_list::SortVisible(blocks, out);
		ASSERT_EQ(out, SortVisibleByInsertion(blocks)) << round << " " << count;
	}
}

// On a land of 64 blocks a side the seams are found on its own grid: a block past the 32nd sees its neighbours, and
// the grid's edge is the land's
TEST(DrawListBlocks, SeamBitsOnALandOfSixtyFourBlocksASide)
{
	constexpr int32_t k_Side = 64;
	std::vector<uint16_t> lookup(static_cast<size_t>(k_Side) * k_Side, 0);
	const auto place = [&lookup](int x, int z, uint16_t index) {
		lookup.at(static_cast<size_t>(x) * static_cast<size_t>(k_Side) + static_cast<size_t>(z)) = index;
	};
	// the block 40, 50 at step 0 with its four neighbours at step 1, and the block 63, 63 on the grid's corner
	place(40, 50, 1);
	place(39, 50, 2);
	place(40, 49, 3);
	place(40, 51, 4);
	place(41, 50, 5);
	place(63, 63, 6);
	std::vector<draw_list::BlockState> blocks(6);
	for (size_t i = 1; i < 5; ++i)
	{
		blocks[i].lod.meshLod = 1;
	}
	EXPECT_EQ(draw_list::SeamBits({40, 50}, 0, lookup, blocks, k_Side), 15u);
	// nothing past the land's last block
	blocks[5].lod.meshLod = 1;
	EXPECT_EQ(draw_list::SeamBits({63, 63}, 0, lookup, blocks, k_Side), 0u);
	// and the same block read on the original's 32-block grid is off it: no neighbours
	EXPECT_EQ(draw_list::SeamBits({40, 50}, 0, lookup, blocks, draw_list::k_BlocksPerSide), 0u);
}

namespace
{
/// The box over a block's corners, as the draw list makes a group's
draw_list::GroupBox BoxOf(const std::array<glm::vec3, 8>& corners)
{
	draw_list::GroupBox box {.min = corners[0], .max = corners[0]};
	for (const auto& corner : corners)
	{
		box.min = glm::min(box.min, corner);
		box.max = glm::max(box.max, corner);
	}
	return box;
}

/// The 8 corners of the box from `min` to `max`
std::array<glm::vec3, 8> CornersOf(glm::vec3 min, glm::vec3 max)
{
	std::array<glm::vec3, 8> corners {};
	for (uint32_t i = 0; i < 8; ++i)
	{
		corners.at(i) = {(i & 1u) != 0 ? max.x : min.x, (i & 2u) != 0 ? max.y : min.y, (i & 4u) != 0 ? max.z : min.z};
	}
	return corners;
}
} // namespace

// A group's box decides for its blocks only past the rounding margin: wholly beyond a side, wholly in view, or neither
TEST(DrawListBlocks, AGroupsBoxCullsWholeOnlyWhenItIsBeyondASideOrWhollyInView)
{
	// the identity: X = x, Y = y, depth = z; near clip 1
	// x 100..110 at depth 10..20: X > d at every corner (100 > 20) -> right -> culled whole
	EXPECT_EQ(draw_list::CullGroup({.min = {100, 0, 10}, .max = {110, 1, 20}}, Identity(), 1.0f),
	          draw_list::GroupCull::Outside);
	// depth -5..-1, all before the near clip 1 -> near -> culled whole
	EXPECT_EQ(draw_list::CullGroup({.min = {0, 0, -5}, .max = {1, 1, -1}}, Identity(), 1.0f), draw_list::GroupCull::Outside);
	// x, y -1..1 at depth 10..20: |X| < d, |Y| < d, d > 1 at every corner by far -> wholly in view
	EXPECT_EQ(draw_list::CullGroup({.min = {-1, -1, 10}, .max = {1, 1, 20}}, Identity(), 1.0f), draw_list::GroupCull::Inside);
	// x -30..30 at depth 10..20: across the right and left sides -> neither
	EXPECT_EQ(draw_list::CullGroup({.min = {-30, 0, 10}, .max = {30, 1, 20}}, Identity(), 1.0f), draw_list::GroupCull::Mixed);
	// a corner exactly on a side (X == d at x 20, depth 20) is not past the margin -> neither, whatever CullBlock says
	EXPECT_EQ(draw_list::CullGroup({.min = {0, 0, 20}, .max = {20, 1, 30}}, Identity(), 1.0f), draw_list::GroupCull::Mixed);
	// behind the eye a corner can be past both right (X > d) and left (-d > X), and CullBlock counts it right's: x -30..-20,
	// depth -40..10. Every corner is past left (-d > X: at d = 10, -10 > -20), but those at depth -40 are past right too
	// (-30 > -40), so the left mask is not whole, nor the near (d = 10 is in front) nor the right (-20 > 10 is not):
	// the block is visible and partly outside, and the group decides nothing
	EXPECT_EQ(draw_list::CullGroup({.min = {-30, 0, -40}, .max = {-20, 1, 10}}, Identity(), 1.0f), draw_list::GroupCull::Mixed);
	const auto behind = draw_list::CullBlock(CornersOf({-30, 0, -40}, {-20, 1, 10}), Identity(), 1.0f);
	EXPECT_TRUE(behind.visible);
	EXPECT_TRUE(behind.partlyOutside);
	// a NaN in the matrix -> neither
	auto nan = Identity();
	nan.m[9] = std::numeric_limits<float>::quiet_NaN();
	EXPECT_EQ(draw_list::CullGroup({.min = {-1, -1, 10}, .max = {1, 1, 20}}, nan, 1.0f), draw_list::GroupCull::Mixed);
}

// Wherever a group decides, every block inside its box gets the cull its own corners give
TEST(DrawListBlocks, AGroupsVerdictIsEveryBlocksOwnCull)
{
	// a turned, scaled, moved matrix, and boxes swept over the view's sides
	affine::AffineMatrix w;
	w.m = {0.8f, 0.1f, 0.6f, -0.2f, 0.97f, 0.05f, -0.6f, 0.2f, 0.79f, 3.0f, -2.0f, 5.0f};
	int decided = 0;
	for (int ix = -12; ix <= 12; ++ix)
	{
		for (int iz = -4; iz <= 12; ++iz)
		{
			const glm::vec3 min {static_cast<float>(ix) * 7.3f, 0.0f, static_cast<float>(iz) * 7.3f};
			const glm::vec3 max = min + glm::vec3(14.6f, 3.0f, 14.6f);
			const auto verdict = draw_list::CullGroup(BoxOf(CornersOf(min, max)), w, 1.0f);
			if (verdict == draw_list::GroupCull::Mixed)
			{
				continue;
			}
			++decided;
			// the group's two halves along x are its blocks: each block's own cull agrees with the group's verdict
			const glm::vec3 mid {min.x + 7.3f, max.y, max.z};
			for (const auto& block : {CornersOf(min, mid), CornersOf({mid.x, min.y, min.z}, max)})
			{
				const auto own = draw_list::CullBlock(block, w, 1.0f);
				EXPECT_EQ(own.visible, verdict == draw_list::GroupCull::Inside) << ix << ", " << iz;
				EXPECT_FALSE(own.partlyOutside) << ix << ", " << iz;
			}
		}
	}
	// (the sweep holds groups decided both ways)
	EXPECT_GT(decided, 10);
}
