/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <array>
#include <limits>
#include <vector>

#include <glm/vec2.hpp>
#include <gtest/gtest.h>

#include "ECS/AnimalTraits.h"

using namespace openblack::ecs::animal_traits;

TEST(AnimalTraits, TheNearestPlaceWithinTheDistanceIsTakenTheFirstOfEquals)
{
	const std::array<glm::vec2, 4> places {glm::vec2 {30, 0}, glm::vec2 {0, 10}, glm::vec2 {10, 0}, glm::vec2 {0, 5}};
	EXPECT_EQ(NearestWithin({0, 0}, places, 20.0f), 3u);
	EXPECT_EQ(NearestWithin({0, 0}, places, 5.0f), 3u);
	EXPECT_FALSE(NearestWithin({0, 0}, places, 4.0f).has_value());
	// of two at the same distance, the first
	EXPECT_EQ(NearestWithin({5, 5}, std::array<glm::vec2, 2> {glm::vec2 {5, 0}, glm::vec2 {0, 5}}, 10.0f), 0u);
	EXPECT_FALSE(NearestWithin({0, 0}, std::array<glm::vec2, 0> {}, 100.0f).has_value());
}

// The places filed in squares give what the walk of the list gives: the nearest within the distance, the first of
// equals, for any distance (one wider than the places are many walks the list), places on squares' edges, many at one
// place, below zero and not a number
TEST(AnimalTraits, ThePlacesFiledInSquaresGiveTheNearestTheListWould)
{
	std::vector<glm::vec2> places;
	uint32_t seed = 4242U;
	const auto next = [&seed]() {
		seed = seed * 1664525U + 1013904223U;
		return static_cast<float>(seed >> 8U) / static_cast<float>(1U << 24U);
	};
	for (int i = 0; i < 600; ++i)
	{
		// on a 2 m lattice too, so equal distances come often
		places.emplace_back(std::round(((next() * 400.0f) - 200.0f) / 2.0f) * 2.0f,
		                    std::round(((next() * 400.0f) - 200.0f) / 2.0f) * 2.0f);
	}
	places.emplace_back(10.0f, 0.0f);
	places.emplace_back(10.0f, 0.0f);
	places.emplace_back(std::numeric_limits<float>::quiet_NaN(), 0.0f);
	const PlacesGrid grid(places);
	for (int q = 0; q < 400; ++q)
	{
		const glm::vec2 at(std::round(((next() * 440.0f) - 220.0f)), std::round(((next() * 440.0f) - 220.0f)));
		for (const float distance : {0.0f, 2.0f, 10.0f, 20.0f, 30.0f, 1000.0f})
		{
			EXPECT_EQ(grid.NearestWithin(at, distance), NearestWithin(at, places, distance)) << q << " " << distance;
		}
	}
	// at a square's edge, exactly the distance away
	EXPECT_EQ(grid.NearestWithin({0.0f, 0.0f}, 10.0f), NearestWithin({0.0f, 0.0f}, places, 10.0f));
	EXPECT_FALSE(PlacesGrid(std::vector<glm::vec2> {}).NearestWithin({0.0f, 0.0f}, 30.0f).has_value());
	EXPECT_FALSE(grid.NearestWithin({std::numeric_limits<float>::quiet_NaN(), 0.0f}, 30.0f).has_value());
}
