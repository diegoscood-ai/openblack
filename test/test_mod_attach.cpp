/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include "ModAttach.h"

using openblack::mod_attach::PlaceOf;

TEST(ModAttach, AnAttachedThingStandsAtItsOffsetTurnedWithItsLiving)
{
	// unturned: 1 across along x and 2 ahead along z from the living at (10, 0, 20)
	const auto straight = PlaceOf({10.0f, 3.0f, 20.0f}, glm::mat3(1.0f), {1.0f, 2.0f});
	EXPECT_FLOAT_EQ(straight.x, 11.0f);
	EXPECT_FLOAT_EQ(straight.y, 22.0f);
	// the living turned a quarter about its upright: its ahead is along x now, its across along -z
	const glm::mat3 quarter(glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f)));
	const auto turned = PlaceOf({10.0f, 3.0f, 20.0f}, quarter, {1.0f, 2.0f});
	EXPECT_NEAR(turned.x, 12.0f, 1e-5f);
	EXPECT_NEAR(turned.y, 19.0f, 1e-5f);
}
