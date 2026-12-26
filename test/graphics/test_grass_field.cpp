/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The mods' grass's field: its grid's spacing and squares, how many squares it draws, its rows about the camera's
// square, and its tufts' cards. docs/wiki/sdk/grass.md

#include <cmath>

#include <algorithm>
#include <array>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Graphics/GrassField.h"

using namespace openblack::graphics::grass_field;

// 2 tufts a square metre: 1 / sqrt(2) = 0.7071 m; 4 a square metre: 0.5 m
TEST(GrassField, TheSpacingIsOneOverTheSquareRootOfTheDensity)
{
	EXPECT_NEAR(SpacingOf(2.0f), 0.70710678f, 1e-6f);
	EXPECT_FLOAT_EQ(SpacingOf(4.0f), 0.5f);
	EXPECT_GT(SpacingOf(0.0f), 0.0f);
}

// at 0.7071 m, (1.0, -0.1) is in square (1, -1) and (-0.70, 0.70) in (-1, 0)
TEST(GrassField, APointIsInTheSquareBelowIt)
{
	const float spacing = SpacingOf(2.0f);
	EXPECT_EQ(SquareOf({1.0f, -0.1f}, spacing), glm::ivec2(1, -1));
	EXPECT_EQ(SquareOf({-0.70f, 0.70f}, spacing), glm::ivec2(-1, 0));
	EXPECT_EQ(SquareOf({0.0f, 0.0f}, spacing), glm::ivec2(0, 0));
}

// 144 m and the tussocks' 5 m at 0.7071 m: ceil(210.7) = 211 squares, one more for the camera's place in its own
// square, twice: 424; the field's half side then reaches past the rows' disc
TEST(GrassField, TheFieldCoversItsReachFromAnywhereInTheCamerasSquare)
{
	const float spacing = SpacingOf(2.0f);
	const auto across = AcrossFor(144.0f, spacing);
	EXPECT_EQ(across, 424);
	EXPECT_EQ(across % 2, 0);
	EXPECT_GE(static_cast<float>(across / 2 - 1), RowsRadiusFor(144.0f, spacing));
	EXPECT_EQ(AcrossFor(0.0f, spacing), 0);
	EXPECT_EQ(AcrossFor(10.0f, 0.0f), 0);
}

// 4 a side: offsets -2 to 1, z then x
TEST(GrassField, RowsCoverTheirSquareAboutTheCamera)
{
	const auto rows = RowsOf(4);
	ASSERT_EQ(rows.size(), 16U);
	EXPECT_EQ(rows.front().a.x, -2.0f);
	EXPECT_EQ(rows.front().a.y, -2.0f);
	EXPECT_EQ(rows[1].a.x, -1.0f);
	EXPECT_EQ(rows[1].a.y, -2.0f);
	EXPECT_EQ(rows.back().a.x, 1.0f);
	EXPECT_EQ(rows.back().a.y, 1.0f);
	EXPECT_TRUE(RowsOf(0).empty());
}

// The blocked rows are RowsOf's squares, each once, laid block by block; each block's run covers its own squares only
TEST(GrassField, TheBlockedRowsAreTheRowsSquaresBlockByBlock)
{
	const auto plain = RowsOf(40, 15.0f);
	const auto blocked = BlockedRowsOf(40, 15.0f);
	ASSERT_EQ(blocked.rows.size(), plain.size());
	for (const auto& row : plain)
	{
		EXPECT_EQ(std::ranges::count_if(blocked.rows, [&row](const Row& r) { return r.a == row.a; }), 1) << row.a.x;
	}
	uint32_t next = 0;
	for (const auto& block : blocked.blocks)
	{
		EXPECT_EQ(block.first, next);
		EXPECT_GT(block.count, 0U);
		EXPECT_LE(block.most.x - block.least.x, k_BlockSide - 1);
		for (uint32_t i = block.first; i < block.first + block.count; ++i)
		{
			EXPECT_GE(blocked.rows[i].a.x, static_cast<float>(block.least.x));
			EXPECT_LE(blocked.rows[i].a.x, static_cast<float>(block.most.x));
			EXPECT_GE(blocked.rows[i].a.y, static_cast<float>(block.least.y));
			EXPECT_LE(blocked.rows[i].a.y, static_cast<float>(block.most.y));
		}
		next = block.first + block.count;
	}
	EXPECT_EQ(next, blocked.rows.size());
}

// A view looking along +x from the origin sees the blocks ahead and to the sides within its angle, none behind; every
// block a seen square is in is kept; joined blocks make one run; no block is seen through two runs
TEST(GrassField, TheViewKeepsTheBlocksItMaySeeAndJoinsTheirRuns)
{
	const auto blocked = BlockedRowsOf(64);
	const glm::mat4 view =
	    glm::lookAt(glm::vec3(0.0f, 10.0f, 0.0f), glm::vec3(100.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const glm::mat4 viewProj = glm::perspective(glm::radians(50.0f), 4.0f / 3.0f, 1.0f, 1000.0f) * view;
	const auto runs = SeenRuns(blocked.blocks, viewProj, {0, 0}, 1.0f, 0.0f, 0.0f, 1.0f);
	ASSERT_FALSE(runs.empty());
	std::vector<bool> drawn(blocked.rows.size(), false);
	for (size_t r = 0; r < runs.size(); ++r)
	{
		if (r > 0)
		{
			EXPECT_GT(runs[r].first, runs[r - 1].first + runs[r - 1].count);
		}
		for (uint32_t i = runs[r].first; i < runs[r].first + runs[r].count; ++i)
		{
			drawn[i] = true;
		}
	}
	size_t ahead = 0;
	size_t behind = 0;
	for (size_t i = 0; i < blocked.rows.size(); ++i)
	{
		const glm::vec4 clip = viewProj * glm::vec4(blocked.rows[i].a.x + 0.5f, 0.0f, blocked.rows[i].a.y + 0.5f, 1.0f);
		const bool onScreen = clip.w > 0.0f && std::abs(clip.x) <= clip.w && std::abs(clip.y) <= clip.w;
		if (onScreen)
		{
			EXPECT_TRUE(drawn[i]) << blocked.rows[i].a.x << " " << blocked.rows[i].a.y;
		}
		ahead += drawn[i] && blocked.rows[i].a.x > 0.0f ? 1 : 0;
		behind += drawn[i] && blocked.rows[i].a.x < -20.0f ? 1 : 0;
	}
	EXPECT_GT(ahead, 0U);
	EXPECT_EQ(behind, 0U);
	EXPECT_LT(std::ranges::count(drawn, true), static_cast<std::ptrdiff_t>(blocked.rows.size() / 2));
}

// With a radius only the squares within it of the camera's square stay, a disc: the camera's square and its eight
// neighbours at 0, the corners of a big field gone, every square a tuft within the reach can stand in kept; the radius
// takes the tussocks' pull past the reach
TEST(GrassField, TheRowsWithinARadiusMakeADisc)
{
	EXPECT_EQ(RowsOf(4, 0.0f).size(), 9U);
	const auto all = RowsOf(40);
	const auto disc = RowsOf(40, 15.0f);
	EXPECT_LT(disc.size(), all.size());
	// about pi / 4 of the square, and more than the disc of the radius alone
	EXPECT_LT(static_cast<double>(disc.size()), 0.83 * static_cast<double>(all.size()));
	EXPECT_GT(static_cast<double>(disc.size()), 3.14159 * 15.0 * 15.0);
	for (const auto& row : all)
	{
		const float nearestX = std::max({0.0f, row.a.x - 1.0f, -row.a.x - 1.0f});
		const float nearestZ = std::max({0.0f, row.a.y - 1.0f, -row.a.y - 1.0f});
		const bool kept = std::ranges::any_of(disc, [&row](const Row& r) { return r.a == row.a; });
		EXPECT_EQ(kept, std::hypot(nearestX, nearestZ) <= 15.0f) << row.a.x << " " << row.a.y;
	}
	EXPECT_FLOAT_EQ(RowsRadiusFor(160.0f, 0.5f), (160.0f + 2.0f * k_ClusterCell) / 0.5f);
	EXPECT_FLOAT_EQ(RowsRadiusFor(160.0f, 0.0f), 0.0f);
}

// card 1's corners are corners 4 to 7: (-0.5, 0), (0.5, 0), (-0.5, 1), (0.5, 1), each with z 1; its triangles 4 5 6 and
// 6 5 7; two cards, so 8 corners and 4 triangles
TEST(GrassField, CardsHaveFourCornersAndTwoTriangles)
{
	const auto corners = CardCorners();
	EXPECT_EQ(corners[(4 * 3) + 0], -0.5f);
	EXPECT_EQ(corners[(4 * 3) + 1], 0.0f);
	EXPECT_EQ(corners[(4 * 3) + 2], 1.0f);
	EXPECT_EQ(corners[(7 * 3) + 0], 0.5f);
	EXPECT_EQ(corners[(7 * 3) + 1], 1.0f);
	EXPECT_EQ(corners[(7 * 3) + 2], 1.0f);
	const auto triangles = CardTriangles();
	EXPECT_EQ(triangles[6], 4);
	EXPECT_EQ(triangles[7], 5);
	EXPECT_EQ(triangles[8], 6);
	EXPECT_EQ(triangles[9], 6);
	EXPECT_EQ(triangles[10], 5);
	EXPECT_EQ(triangles[11], 7);
	EXPECT_EQ(corners.size(), 8U * 3U);
	EXPECT_EQ(triangles.size(), 12U);
}

// A tuft stands near its own square (its tussock draws it at most 0.8 of the way to a centre within a cell's
// diagonal), keeps everything it has for its square alone, and takes its height, lean and picture from their ranges
TEST(GrassField, ATuftIsItsSquaresAloneAndWithinItsRanges)
{
	const Population population {
	    .leastHeight = 0.45f, .mostHeight = 0.85f, .leastLean = 0.1f, .mostLean = 0.4f, .spacing = 0.7f, .pictures = 3};
	for (int z = -20; z < 20; ++z)
	{
		for (int x = -20; x < 20; ++x)
		{
			const auto tuft = TuftOf({x, z}, population);
			const glm::vec2 centre = (glm::vec2(x, z) + 0.5f) * population.spacing;
			EXPECT_LE(glm::length(tuft.place - centre), population.spacing + k_ClusterPull * k_ClusterCell * 1.5f);
			EXPECT_GE(tuft.height, 0.45f);
			EXPECT_LE(tuft.height, 0.85f);
			EXPECT_GE(tuft.lean, 0.1f);
			EXPECT_LE(tuft.lean, 0.4f);
			EXPECT_LT(tuft.picture, 3u);
			EXPECT_GE(tuft.pick, 0.0f);
			EXPECT_LT(tuft.pick, 1.0f);
			const auto again = TuftOf({x, z}, population);
			EXPECT_EQ(again.place, tuft.place);
			EXPECT_EQ(again.pick, tuft.pick);
		}
	}
}

// Over many squares the hash is even: the picks, heights and pictures spread over their ranges (means within 2% of
// the middle, every picture about a third); the heights are a triangle, so an eighth of them is in the range's lowest
// quarter (2 x 0.25², against a quarter if they were even), and the leans spread evenly between their least and most
TEST(GrassField, TheFieldsHashSpreadsEvenly)
{
	const Population population {.spacing = 1.0f, .pictures = 3};
	double pick = 0.0;
	double height = 0.0;
	double lean = 0.0;
	int lowest = 0;
	std::array<int, 3> pictures {};
	constexpr int k_Side = 200;
	for (int z = 0; z < k_Side; ++z)
	{
		for (int x = 0; x < k_Side; ++x)
		{
			const auto tuft = TuftOf({x - 100, z - 100}, population);
			pick += tuft.pick;
			height += tuft.height;
			lean += tuft.lean;
			lowest += tuft.height < 0.45f + 0.25f * 0.4f ? 1 : 0;
			++pictures.at(tuft.picture);
		}
	}
	constexpr double k_Count = static_cast<double>(k_Side) * k_Side;
	EXPECT_NEAR(pick / k_Count, 0.5, 0.01);
	EXPECT_NEAR(height / k_Count, 0.65, 0.65 * 0.02);
	EXPECT_NEAR(lowest / k_Count, 0.125, 0.01);
	EXPECT_NEAR(lean / k_Count, 0.3, 0.3 * 0.02);
	for (const auto count : pictures)
	{
		EXPECT_NEAR(count / k_Count, 1.0 / 3.0, 0.02);
	}
}

// The patches keep 1 / k_FieldPeak of the grid on average, whatever the clumping, so the row's density is kept; the
// patch value stays within 0 to 1; with no clumping every square is kept alike, and at the most the densest patch
// keeps twice the mean and the emptiest none
TEST(GrassField, ThePatchesKeepTheRowsDensityOnAverage)
{
	EXPECT_FLOAT_EQ(KeptShare(0.5f, 0.7f), 1.0f / k_FieldPeak);
	EXPECT_FLOAT_EQ(KeptShare(0.1f, 0.0f), 1.0f / k_FieldPeak);
	EXPECT_FLOAT_EQ(KeptShare(1.0f, 1.0f), 2.0f / k_FieldPeak);
	// no pull leaves a point where it is; a whole pull takes it to a centre, which a second pull leaves there
	// (within 1e-4 m: the turn into the tussocks' lattice and back costs an ulp or two)
	EXPECT_NEAR(glm::length(ClusterPull({12.3f, 45.6f}, 0.0f) - glm::vec2(12.3f, 45.6f)), 0.0f, 1e-4f);
	const auto centre = ClusterPull({12.3f, 45.6f}, 1.0f);
	EXPECT_NEAR(glm::length(ClusterPull(centre, 1.0f) - centre), 0.0f, 1e-3f);
	EXPECT_FLOAT_EQ(KeptShare(0.0f, 1.0f), 0.0f);
	const Population population {.spacing = FieldSpacingOf(2.0f), .pictures = 3};
	int kept = 0;
	float least = 1.0f;
	float most = 0.0f;
	// the squares sampled 17 apart, so the sample spans about 7 km and holds hundreds of the patches' largest cells: the
	// largest size leads the patch noise, so a sample of one stretch of a few hundred metres sits a few per cent off the
	// mean by itself (a mean contrast of 0.465 against 0.500 over the 231 m the squares one apart span, measured)
	constexpr int k_Side = 400;
	constexpr int k_Stride = 17;
	for (int z = 0; z < k_Side; ++z)
	{
		for (int x = 0; x < k_Side; ++x)
		{
			const auto tuft = TuftOf({x * k_Stride + 3000, z * k_Stride + 4000}, population);
			kept += tuft.kept ? 1 : 0;
			least = std::min(least, tuft.patch);
			most = std::max(most, tuft.patch);
		}
	}
	EXPECT_NEAR(kept / static_cast<double>(k_Side * k_Side), 1.0 / k_FieldPeak, 0.02 / k_FieldPeak);
	EXPECT_GE(least, 0.0f);
	EXPECT_LE(most, 1.0f);
	EXPECT_LT(least, 0.25f);
	EXPECT_GT(most, 0.75f);
	// the grid is k_FieldPeak times as dense as the row
	EXPECT_FLOAT_EQ(FieldSpacingOf(2.0f), SpacingOf(3.0f));
}

// A tuft's size by its patch: the least in the gaps, 2 minus it in the densest patches, 1 in the middle, times the
// scale; the scale holds the field's mean tuft area at the row's (the kept-weighed mean of the size squared over the
// land is 1, also measured over another stretch of land than the scale's own); the tufts of the grid take it
TEST(GrassField, ATuftsSizeFollowsItsPatchAndTheMeanAreaIsHeld)
{
	EXPECT_FLOAT_EQ(PatchSize(0.0f, 0.6f, 1.0f), 0.6f);
	EXPECT_FLOAT_EQ(PatchSize(1.0f, 0.6f, 1.0f), 1.4f);
	EXPECT_FLOAT_EQ(PatchSize(0.5f, 0.6f, 1.0f), 1.0f);
	EXPECT_FLOAT_EQ(PatchSize(0.0f, 0.6f, 2.0f), 1.2f);
	EXPECT_FLOAT_EQ(PatchSize(0.3f, 1.0f, 1.0f), 1.0f);
	EXPECT_FLOAT_EQ(PatchSizeScale(0.4f, 1.0f), 1.0f);
	// the patches of 2026-12-24 (a strength of 0.8: a clumping of 0.4, the gaps at 0.6)
	const auto patches = PatchesOf(0.8f);
	EXPECT_FLOAT_EQ(patches.clumping, 0.4f);
	EXPECT_FLOAT_EQ(patches.leastSize, 0.6f);
	const float scale = PatchSizeScale(patches.clumping, patches.leastSize);
	// sizes spread about 1, so their squares' mean is above 1 and the scale below it
	EXPECT_LT(scale, 1.0f);
	EXPECT_GT(scale, 0.8f);
	double kept = 0.0;
	double squared = 0.0;
	for (int z = 0; z < 300; ++z)
	{
		for (int x = 0; x < 300; ++x)
		{
			const float patch = PatchAt({5000.0f + static_cast<float>(x) * 1.9f, -3000.0f + static_cast<float>(z) * 1.9f});
			const double share = KeptShare(patch, patches.clumping);
			const double size = PatchSize(patch, patches.leastSize, scale);
			kept += share;
			squared += share * size * size;
		}
	}
	EXPECT_NEAR(squared / kept, 1.0, 0.02);
	const Population population {.spacing = 1.0f, .pictures = 3, .leastPatchSize = patches.leastSize, .patchSizeScale = scale};
	const Population alike {.spacing = 1.0f, .pictures = 3};
	for (int x = 0; x < 50; ++x)
	{
		const auto tuft = TuftOf({x, 7}, population);
		const auto same = TuftOf({x, 7}, alike);
		EXPECT_FLOAT_EQ(tuft.height, same.height * PatchSize(tuft.patch, patches.leastSize, scale));
	}
}

// The patches' strength runs from a uniform prairie (every tuft kept alike, at its full size) to the strongest, both
// along one line; the grid holds the strongest's densest patch
TEST(GrassField, ThePatchesStrengthRunsFromAPrairieToTheStrongest)
{
	EXPECT_FLOAT_EQ(PatchesOf(0.0f).clumping, 0.0f);
	EXPECT_FLOAT_EQ(PatchesOf(0.0f).leastSize, 1.0f);
	EXPECT_FLOAT_EQ(PatchesOf(1.0f).clumping, k_MostClumping);
	EXPECT_FLOAT_EQ(PatchesOf(1.0f).leastSize, k_LeastSizeAtMost);
	EXPECT_FLOAT_EQ(PatchesOf(0.5f).clumping, 0.25f);
	EXPECT_FLOAT_EQ(PatchesOf(0.5f).leastSize, 0.75f);
	EXPECT_FLOAT_EQ(PatchesOf(2.0f).clumping, k_MostClumping);
	EXPECT_FLOAT_EQ(PatchesOf(-1.0f).leastSize, 1.0f);
	EXPECT_LE(1.0f + k_MostClumping, k_FieldPeak);
	// no tussocks up to half the strength, so no net of gaps; then up to the whole pull
	EXPECT_FLOAT_EQ(PatchesOf(0.3f).pull, 0.0f);
	EXPECT_FLOAT_EQ(PatchesOf(0.5f).pull, 0.0f);
	EXPECT_NEAR(PatchesOf(0.8f).pull, 0.6f * k_ClusterPull, 1e-6f);
	EXPECT_FLOAT_EQ(PatchesOf(1.0f).pull, k_ClusterPull);
	// a prairie needs no scale: every tuft at its full size
	EXPECT_FLOAT_EQ(PatchSizeScale(PatchesOf(0.0f).clumping, PatchesOf(0.0f).leastSize), 1.0f);
}

// A tuft's picture leans to the row's last pictures in the patches and its first in the gaps, by up to k_PictureBias / 2
// of the draw; in the middle of the patches' range it is its own draw
TEST(GrassField, APatchShiftsItsTuftsPictures)
{
	EXPECT_FLOAT_EQ(PictureDraw(0.4f, 0.5f), 0.4f);
	EXPECT_FLOAT_EQ(PictureDraw(0.4f, 1.0f), 0.4f + 0.5f * k_PictureBias);
	EXPECT_FLOAT_EQ(PictureDraw(0.4f, 0.0f), 0.4f - 0.5f * k_PictureBias);
	EXPECT_FLOAT_EQ(PictureDraw(0.95f, 1.0f), 0.9999f);
	EXPECT_FLOAT_EQ(PictureDraw(0.05f, 0.0f), 0.0f);
}
