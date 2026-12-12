/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Debug/TestbedKeyFollow.h"

using namespace openblack;
using testbed_key_follow::AngleOff;
using testbed_key_follow::k_StepSeconds;
using testbed_key_follow::Keys;
using testbed_key_follow::KeysFor;
using testbed_key_follow::Reach;

namespace
{
// A camera 30 m up at the map's middle, looking north (along +z) at a point 50 m ahead
constexpr glm::vec3 k_Origin {2560.0f, 30.0f, 2560.0f};
constexpr glm::vec3 k_Focus {2560.0f, 0.0f, 2610.0f};
constexpr Reach k_Reach {.nearMetres = 20.0f, .farMetres = 45.0f, .turnSlack = 0.25f};
} // namespace

// A thing straight ahead within reach holds no key
TEST(TestbedKeyFollow, AThingAheadWithinReachHoldsNoKey)
{
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2560.0f, 0.0f, 2590.0f}, k_Reach), Keys {});
}

// Straight ahead but too far, the camera moves forwards; too near, backwards
TEST(TestbedKeyFollow, AheadButOutOfReachItMovesForwardsOrBackwards)
{
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2560.0f, 0.0f, 2620.0f}, k_Reach), Keys {.forwards = true});
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2560.0f, 0.0f, 2570.0f}, k_Reach), Keys {.backwards = true});
}

// Looking north, the screen's right is west (−x): a thing to the west turns the camera right, one to the east left
TEST(TestbedKeyFollow, AThingOffToASideTurnsTheCameraTheWayThatTurnsLeast)
{
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2530.0f, 0.0f, 2590.0f}, k_Reach), Keys {.rotateRight = true});
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2590.0f, 0.0f, 2590.0f}, k_Reach), Keys {.rotateLeft = true});
}

// Within the slack it only moves; well off the line it only turns, and does not move while it turns away
TEST(TestbedKeyFollow, ItMovesOnlyWhileRoughlyFacingTheThing)
{
	// 0.2 rad off and far: forwards, no turn
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2560.0f - 60.0f * 0.2f, 0.0f, 2620.0f}, k_Reach), Keys {.forwards = true});
	// behind the camera and far: a turn alone
	const auto behind = KeysFor(k_Origin, k_Focus, {2570.0f, 0.0f, 2500.0f}, k_Reach);
	EXPECT_FALSE(behind.forwards);
	EXPECT_FALSE(behind.backwards);
	EXPECT_TRUE(behind.rotateLeft || behind.rotateRight);
}

// A camera looking straight down, or a thing right under it, holds nothing
TEST(TestbedKeyFollow, NoLineOfSightAcrossTheGroundHoldsNoKey)
{
	EXPECT_EQ(KeysFor(k_Origin, {2560.0f, 0.0f, 2560.0f}, {2600.0f, 0.0f, 2600.0f}, k_Reach), Keys {});
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2560.0f, 0.0f, 2560.0f}, k_Reach), Keys {});
}

TEST(TestbedKeyFollow, TheAngleOffTheViewIsPositiveTowardsTheScreensLeft)
{
	// looking along +z, the screen's right is -x across the ground, so a thing at +x is to the left
	const glm::vec3 origin {0.0f, 10.0f, 0.0f};
	const glm::vec3 focus {0.0f, 0.0f, 10.0f};
	EXPECT_NEAR(*AngleOff(origin, focus, {10.0f, 0.0f, 10.0f}), 0.7853982f, 1e-5f);
	EXPECT_NEAR(*AngleOff(origin, focus, {-10.0f, 0.0f, 10.0f}), -0.7853982f, 1e-5f);
	EXPECT_FALSE(AngleOff(origin, {0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 10.0f}).has_value());
	// the keys are worked out again each game turn
	EXPECT_FLOAT_EQ(k_StepSeconds, 0.1f);
}
