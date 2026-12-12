/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <array>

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
