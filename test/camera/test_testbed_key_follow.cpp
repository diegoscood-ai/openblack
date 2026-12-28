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
using testbed_key_follow::AngleAbove;
using testbed_key_follow::AngleOff;
using testbed_key_follow::k_BehindSlack;
using testbed_key_follow::k_StepSeconds;
using testbed_key_follow::k_TiltSlack;
using testbed_key_follow::Keys;
using testbed_key_follow::KeysFor;
using testbed_key_follow::Reach;
using testbed_key_follow::StrafeBehind;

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

// Looking north in the left-handed world, the screen's right is east (+x): a thing to the east turns the camera right,
// one to the west left
TEST(TestbedKeyFollow, AThingOffToASideTurnsTheCameraTheWayThatTurnsLeast)
{
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2590.0f, 0.0f, 2590.0f}, k_Reach), Keys {.rotateRight = true});
	EXPECT_EQ(KeysFor(k_Origin, k_Focus, {2530.0f, 0.0f, 2590.0f}, k_Reach), Keys {.rotateLeft = true});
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
	// looking along +z in the left-handed world, the screen's right is +x across the ground, so a thing at -x is to the
	// left
	const glm::vec3 origin {0.0f, 10.0f, 0.0f};
	const glm::vec3 focus {0.0f, 0.0f, 10.0f};
	EXPECT_NEAR(*AngleOff(origin, focus, {-10.0f, 0.0f, 10.0f}), 0.7853982f, 1e-5f);
	EXPECT_NEAR(*AngleOff(origin, focus, {10.0f, 0.0f, 10.0f}), -0.7853982f, 1e-5f);
	EXPECT_FALSE(AngleOff(origin, {0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 10.0f}).has_value());
	// the keys are worked out again each game turn
	EXPECT_FLOAT_EQ(k_StepSeconds, 0.1f);
}

// With a tilt slack, a thing well above the line of sight tilts the view up and one well below tilts it down; within the
// slack, or with no slack given, the tilt keys stay up
TEST(TestbedKeyFollow, AThingAboveOrBelowTheLineOfSightTiltsTheViewTowardsIt)
{
	// level camera 10 m up looking north at a point 50 m ahead at its own height
	const glm::vec3 origin {0.0f, 10.0f, 0.0f};
	const glm::vec3 focus {0.0f, 10.0f, 50.0f};
	const Reach reach {.nearMetres = 20.0f, .farMetres = 45.0f, .turnSlack = 0.25f, .tiltSlack = 0.15f};
	// 30 m ahead and 15 m higher: 0.46 rad above
	EXPECT_EQ(KeysFor(origin, focus, {0.0f, 25.0f, 30.0f}, reach), Keys {.tiltUp = true});
	// 30 m ahead and 15 m lower
	EXPECT_EQ(KeysFor(origin, focus, {0.0f, -5.0f, 30.0f}, reach), Keys {.tiltDown = true});
	// 30 m ahead and 3 m higher: 0.10 rad, within the slack
	EXPECT_EQ(KeysFor(origin, focus, {0.0f, 13.0f, 30.0f}, reach), Keys {});
	// no slack: never tilted
	EXPECT_EQ(KeysFor(origin, focus, {0.0f, 25.0f, 30.0f}, {.nearMetres = 20.0f, .farMetres = 45.0f}), Keys {});
}

TEST(TestbedKeyFollow, TheAngleAboveTheViewIsTheThingsElevationLessTheLineOfSights)
{
	// looking down at 45 degrees, a thing ahead at the camera's height is 45 degrees above the view
	const glm::vec3 origin {0.0f, 10.0f, 0.0f};
	EXPECT_NEAR(*AngleAbove(origin, {0.0f, 0.0f, 10.0f}, {0.0f, 10.0f, 30.0f}), 0.7853982f, 1e-5f);
	EXPECT_NEAR(*AngleAbove(origin, {0.0f, 10.0f, 10.0f}, {0.0f, 0.0f, 10.0f}), -0.7853982f, 1e-5f);
	// a camera looking straight down, or a thing right under it: none
	EXPECT_FALSE(AngleAbove(origin, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 10.0f}).has_value());
	EXPECT_FALSE(AngleAbove(origin, {0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 0.0f}).has_value());
	EXPECT_FLOAT_EQ(k_TiltSlack, 0.15f);
}

// The camera strafes round to the back of a thing that walks towards it: the way that brings it behind soonest, until
// it is within the slack of straight behind
TEST(TestbedKeyFollow, ACameraInFrontOfAWalkingThingStrafesRoundToItsBack)
{
	const glm::vec3 thing {0.0f, 0.0f, 0.0f};
	// the thing walks north (+z)
	const glm::vec2 north {0.0f, 1.0f};
	// the camera straight in front of it: either way round; right
	EXPECT_EQ(StrafeBehind({0.0f, 10.0f, 30.0f}, thing, north, 0.2f), 1);
	// the camera in front and to the east (+x): the back (south) is reached clockwise, by a strafe left
	EXPECT_EQ(StrafeBehind({20.0f, 10.0f, 20.0f}, thing, north, 0.2f), -1);
	// in front and to the west: anticlockwise, a strafe right
	EXPECT_EQ(StrafeBehind({-20.0f, 10.0f, 20.0f}, thing, north, 0.2f), 1);
	// level with it to the east: not yet behind
	EXPECT_EQ(StrafeBehind({30.0f, 10.0f, 0.0f}, thing, north, 0.2f), -1);
	// well behind it: no strafe
	EXPECT_EQ(StrafeBehind({5.0f, 10.0f, -30.0f}, thing, north, 0.2f), 0);
	// no heading, or the camera right above it: none
	EXPECT_EQ(StrafeBehind({0.0f, 10.0f, 30.0f}, thing, {0.0f, 0.0f}, 0.2f), 0);
	EXPECT_EQ(StrafeBehind({0.0f, 10.0f, 0.0f}, thing, north, 0.2f), 0);
}

// The follow gives the strafe keys only with a behind slack and a heading; a strafe right moves a camera looking at the
// thing round it anticlockwise, as the world's left-handed screen right gives
TEST(TestbedKeyFollow, TheStrafeKeysAreGivenOnlyWithABehindSlackAndAHeading)
{
	// a camera 30 m north of the thing, looking at it (south), the thing walking north towards it
	const glm::vec3 origin {0.0f, 10.0f, 30.0f};
	const glm::vec3 thing {0.0f, 0.0f, 0.0f};
	const glm::vec3 focus {0.0f, 0.0f, 0.0f};
	const Reach reach {.nearMetres = 20.0f, .farMetres = 45.0f, .turnSlack = 0.25f, .behindSlack = k_BehindSlack};
	EXPECT_EQ(KeysFor(origin, focus, thing, reach, glm::vec2 {0.0f, 1.0f}), Keys {.strafeRight = true});
	EXPECT_EQ(KeysFor(origin, focus, thing, reach), Keys {});
	EXPECT_EQ(KeysFor(origin, focus, thing, {.nearMetres = 20.0f, .farMetres = 45.0f}, glm::vec2 {0.0f, 1.0f}), Keys {});
	// looking south, the screen's right is west (-x): the strafe takes the camera west, anticlockwise about the thing
	const glm::vec2 out(origin.x - thing.x, origin.z - thing.z);
	const glm::vec2 right(-out.y, out.x);
	EXPECT_LT(right.x, 0.0f);
	EXPECT_FLOAT_EQ(k_BehindSlack, 0.2f);
}
