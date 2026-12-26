/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/ECS/HandPickGrid.h: the hand's pick's grid gives every thing the pick's first test keeps. Synthetic circles.

#include <cstdint>

#include <algorithm>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/HandPickGrid.h"
#include "ECS/HandPickReject.h"

using openblack::ecs::hand_pick::MissesFromAbove;
using openblack::ecs::hand_pick_grid::Grid;

namespace
{
entt::entity Thing(uint32_t index)
{
	return entt::entity {index};
}

bool Has(const std::vector<entt::entity>& things, entt::entity thing)
{
	return std::ranges::find(things, thing) != things.end();
}
} // namespace

// The original's 512 cells a side: 64 cells of 80 m; a bigger land's own, the map covered whole
TEST(HandPickGrid, theCellsCoverTheMap)
{
	EXPECT_EQ(Grid::SideFor(512), 64);
	EXPECT_EQ(Grid::SideFor(1024), 128);
	EXPECT_EQ(Grid::SideFor(520), 65);
}

// Thousands of circles and lines across the map, every way: each thing the pick's first test keeps is given, each
// once, and a thing far from the line is not
TEST(HandPickGrid, everyThingTheFirstTestKeepsIsGiven)
{
	Grid grid;
	grid.Reset(512);
	std::mt19937 random(1234);
	std::uniform_real_distribution<float> place(-100.0f, 5220.0f);
	std::uniform_real_distribution<float> size(0.0f, 60.0f);
	std::uniform_real_distribution<float> turn(-1.0f, 1.0f);
	struct Circle
	{
		glm::vec2 centre;
		float radius;
	};
	std::vector<Circle> circles;
	for (uint32_t i = 0; i < 3000; ++i)
	{
		circles.push_back({{place(random), place(random)}, size(random)});
		grid.File(Thing(i), circles.back().centre, circles.back().radius, i % 50 == 0);
	}
	EXPECT_EQ(grid.Count(), 3000u);
	std::vector<entt::entity> given;
	size_t far = 0;
	for (int line = 0; line < 300; ++line)
	{
		const glm::vec2 origin {place(random), place(random)};
		glm::vec2 direction {turn(random), turn(random)};
		// a few straight down: no direction seen from above
		if (line % 37 == 0)
		{
			direction = {0.0f, 0.0f};
		}
		given.clear();
		grid.Along(origin, direction, given);
		std::vector<entt::entity> sorted = given;
		std::ranges::sort(sorted);
		EXPECT_EQ(std::ranges::adjacent_find(sorted), sorted.end()) << "a thing given twice, line " << line;
		for (uint32_t i = 0; i < circles.size(); ++i)
		{
			const bool kept = !MissesFromAbove(origin, direction, circles[i].centre, circles[i].radius);
			if (kept)
			{
				EXPECT_TRUE(Has(given, Thing(i))) << "thing " << i << ", line " << line;
			}
			far += !kept && !Has(given, Thing(i)) ? 1 : 0;
		}
	}
	// the grid leaves out most of what the first test drops
	EXPECT_GT(far, 300u * 3000u / 2u);
}

// A thing filed again leaves its old cells; one taken out is given no more; one off the map is in the list
TEST(HandPickGrid, aThingFiledAgainOrTakenOutLeavesItsCells)
{
	Grid grid;
	grid.Reset(512);
	grid.File(Thing(1), {100.0f, 100.0f}, 5.0f, false);
	std::vector<entt::entity> given;
	grid.Along({0.0f, 100.0f}, {1.0f, 0.0f}, given);
	EXPECT_TRUE(Has(given, Thing(1)));
	// moved far up the map: the line along z = 100 no longer passes it
	grid.File(Thing(1), {100.0f, 4000.0f}, 5.0f, false);
	given.clear();
	grid.Along({0.0f, 100.0f}, {1.0f, 0.0f}, given);
	EXPECT_FALSE(Has(given, Thing(1)));
	const auto filed = grid.Filed(Thing(1));
	ASSERT_TRUE(filed.has_value());
	EXPECT_EQ(filed->centreXZ, glm::vec2(100.0f, 4000.0f));
	EXPECT_FALSE(filed->linear);
	EXPECT_LE(filed->firstCell.x * 80.0f, 100.0f - 6.5f);
	// off the map: tested at every pick
	grid.File(Thing(2), {-500.0f, 100.0f}, 5.0f, false);
	ASSERT_TRUE(grid.Filed(Thing(2)).has_value());
	EXPECT_TRUE(grid.Filed(Thing(2))->linear);
	given.clear();
	grid.Along({0.0f, 4000.0f}, {0.0f, 1.0f}, given);
	EXPECT_TRUE(Has(given, Thing(2)));
	EXPECT_EQ(grid.LinearCount(), 1u);
	grid.Unfile(Thing(2));
	grid.Unfile(Thing(1));
	EXPECT_EQ(grid.Count(), 0u);
	EXPECT_FALSE(grid.Filed(Thing(1)).has_value());
	given.clear();
	grid.Along({0.0f, 4000.0f}, {1.0f, 0.0f}, given);
	EXPECT_TRUE(given.empty());
}
