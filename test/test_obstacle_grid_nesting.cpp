/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The route planner's circles, added one by one: a pair too far apart to nest is passed over without its distance's
// root, and every circle kept, every circle left out and every circle made inactive is as before. A frozen copy of the
// adding, which takes the root for every pair, is the reference, on random circles and on pairs placed at the
// difference of their radii and 0.001, a few float steps either way.

#include <cmath>
#include <cstdint>

#include <array>
#include <bit>
#include <memory>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "Common/TruncateToInt.h"
#include "RoutePlanner/ObstacleGrid.h"
#include "RoutePlanner/Point2D.h"

using openblack::route_planner::ObstacleGrid;
using openblack::route_planner::Point2D;
using openblack::route_planner::RouteObstacle;

namespace
{
/// The adding as it was: every entry already in the new circle's squares tested with its distance's root
class FrozenGrid
{
public:
	void AddObject(int32_t id, const Point2D& c, float r)
	{
		if (count >= ObstacleGrid::k_MaxObjects)
		{
			return;
		}
		const int32_t x0 = SquareOf(c.x - r);
		const int32_t x1 = SquareOf(r + c.x);
		const int32_t z0 = SquareOf(c.z - r);
		const int32_t z1 = SquareOf(r + c.z);
		if ((z1 - z0 + 1) * (x1 - x0 + 1) + chainCount > ObstacleGrid::k_MaxChains)
		{
			return;
		}
		if (x0 < 0 || x1 >= ObstacleGrid::k_Squares || z0 < 0 || z1 >= ObstacleGrid::k_Squares)
		{
			return;
		}
		for (int32_t z = z0; z <= z1; ++z)
		{
			for (int32_t x = x0; x <= x1; ++x)
			{
				for (int16_t at = heads[static_cast<size_t>(z * ObstacleGrid::k_Squares + x)]; at != ObstacleGrid::k_End;
				     at = chains[static_cast<size_t>(at)].next)
				{
					auto& other = objects[static_cast<size_t>(chains[static_cast<size_t>(at)].object)];
					if (other.id == -1 && id == -1 && other.c.x == c.x && other.c.z == c.z)
					{
						return;
					}
					const float d = other.c.DistanceTo(c);
					if ((d + r) - 0.001f < other.r)
					{
						return;
					}
					if ((d + other.r) - 0.001f < r)
					{
						other.active = 0;
					}
				}
			}
		}
		auto& entry = objects[static_cast<size_t>(count)];
		entry = {id, 1, c, r};
		for (int32_t z = z0; z <= z1; ++z)
		{
			for (int32_t x = x0; x <= x1; ++x)
			{
				auto& head = heads[static_cast<size_t>(z * ObstacleGrid::k_Squares + x)];
				const int16_t oldHead = head;
				head = static_cast<int16_t>(chainCount);
				if (chainCount < ObstacleGrid::k_MaxChains)
				{
					chains[static_cast<size_t>(chainCount)] = {static_cast<int16_t>(count), oldHead};
					++chainCount;
				}
			}
		}
		++count;
	}

	struct Chain
	{
		int16_t object {0};
		int16_t next {ObstacleGrid::k_End};
	};
	std::vector<RouteObstacle> objects = std::vector<RouteObstacle>(ObstacleGrid::k_MaxObjects);
	std::vector<Chain> chains = std::vector<Chain>(ObstacleGrid::k_MaxChains);
	std::vector<int16_t> heads = std::vector<int16_t>(ObstacleGrid::k_Squares * ObstacleGrid::k_Squares, ObstacleGrid::k_End);
	int32_t count {0};
	int32_t chainCount {0};

private:
	static int32_t SquareOf(float v) { return openblack::TruncateToInt(v / ObstacleGrid::k_SquareSize); }
};

void ExpectSame(const ObstacleGrid& grid, const FrozenGrid& frozen)
{
	ASSERT_EQ(grid.ObjectCount(), frozen.count);
	for (int32_t i = 0; i < frozen.count; ++i)
	{
		const auto& got = grid.Object(i);
		const auto& want = frozen.objects[static_cast<size_t>(i)];
		ASSERT_EQ(got.id, want.id) << i;
		ASSERT_EQ(got.active, want.active) << i;
		ASSERT_EQ(std::bit_cast<uint32_t>(got.c.x), std::bit_cast<uint32_t>(want.c.x)) << i;
		ASSERT_EQ(std::bit_cast<uint32_t>(got.c.z), std::bit_cast<uint32_t>(want.c.z)) << i;
		ASSERT_EQ(std::bit_cast<uint32_t>(got.r), std::bit_cast<uint32_t>(want.r)) << i;
	}
}

/// `v` moved `steps` floats up (or down)
float Steps(float v, int steps)
{
	for (; steps > 0; --steps)
	{
		v = std::nextafter(v, 1e30f);
	}
	for (; steps < 0; ++steps)
	{
		v = std::nextafter(v, -1e30f);
	}
	return v;
}
} // namespace

TEST(ObstacleGridNesting, RandomCirclesAreKeptLeftOutAndMadeInactiveAsBefore)
{
	std::mt19937 random(1217);
	std::uniform_real_distribution<float> place(100.0f, 900.0f);
	std::uniform_real_distribution<float> size(0.05f, 30.0f);
	for (int round = 0; round < 20; ++round)
	{
		auto grid = std::make_unique<ObstacleGrid>();
		grid->Empty();
		FrozenGrid frozen;
		for (int i = 0; i < 600; ++i)
		{
			const Point2D c {place(random), place(random)};
			const float r = size(random);
			const int32_t id = static_cast<int32_t>(random() % 5) == 0 ? -1 : i;
			grid->AddObject(id, c, r, 0);
			frozen.AddObject(id, c, r);
		}
		ExpectSame(*grid, frozen);
	}
}

TEST(ObstacleGridNesting, PairsAtTheDifferenceOfTheirRadiiNestAsBefore)
{
	// a first circle, then a second one whose centre is the difference of the radii and 0.001 away, a few float steps
	// nearer or further, along many ways: the exact tests decide each, as before
	std::mt19937 random(7);
	std::uniform_real_distribution<float> size(0.01f, 50.0f);
	std::uniform_real_distribution<float> way(0.0f, 6.2831853f);
	int nested = 0;
	for (int i = 0; i < 4000; ++i)
	{
		auto grid = std::make_unique<ObstacleGrid>();
		grid->Empty();
		FrozenGrid frozen;
		const Point2D first {2000.0f, 2000.0f};
		const float firstR = size(random);
		grid->AddObject(1, first, firstR, 0);
		frozen.AddObject(1, first, firstR);
		const float secondR = size(random);
		const float apart = std::abs(firstR - secondR) + 0.001f;
		const float angle = way(random);
		const int steps = static_cast<int>(random() % 9) - 4;
		const Point2D second {Steps(first.x + apart * std::cos(angle), steps),
		                      Steps(first.z + apart * std::sin(angle), -steps)};
		grid->AddObject(2, second, secondR, 0);
		frozen.AddObject(2, second, secondR);
		ExpectSame(*grid, frozen);
		nested += frozen.count == 1 || frozen.objects[0].active == 0 ? 1 : 0;
	}
	// the boundary is met from both sides
	EXPECT_GT(nested, 100);
	EXPECT_LT(nested, 3900);
}
