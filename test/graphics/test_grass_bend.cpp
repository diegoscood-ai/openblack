/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <vector>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Graphics/GrassBend.h"

using namespace openblack::graphics::grass_bend;

// The texture about the camera: its corner half its side before the camera's ground point, snapped to whole 0.5 m
// texels (100.3 to 100.0, 50.74 to 50.5, then less 64)
TEST(GrassBend, TheTexturesCornerIsTheCamerasPointSnappedToItsTexels)
{
	EXPECT_EQ(CornerFor({100.3f, 50.74f}), glm::vec2(36.0f, -13.5f));
	EXPECT_EQ(CornerFor({100.49f, 50.99f}), glm::vec2(36.0f, -13.5f));
	EXPECT_EQ(CornerFor({100.5f, 51.0f}), glm::vec2(36.5f, -13.0f));
}

// The radius each kind bends: a villager 0.6 m at any scale; an animal 1 m a scale, 0.5 to 3; the creature 5 m a scale,
// 3 to 8
TEST(GrassBend, EachKindBendsItsOwnRadius)
{
	EXPECT_EQ(RadiusOf(Kind::Villager, 3.0f), 0.6f);
	EXPECT_EQ(RadiusOf(Kind::Animal, 1.5f), 1.5f);
	EXPECT_EQ(RadiusOf(Kind::Animal, 0.2f), 0.5f);
	EXPECT_EQ(RadiusOf(Kind::Animal, 5.0f), 3.0f);
	EXPECT_EQ(RadiusOf(Kind::Creature, 1.0f), 5.0f);
	EXPECT_EQ(RadiusOf(Kind::Creature, 0.4f), 3.0f);
	EXPECT_EQ(RadiusOf(Kind::Creature, 2.0f), 8.0f);
	// a creature's drawn body's own radius on the ground, held to 3 to 8; by its scale without one
	EXPECT_EQ(CreatureRadiusOf(4.5f, 0.6f), 4.5f);
	EXPECT_EQ(CreatureRadiusOf(12.0f, 0.6f), 8.0f);
	EXPECT_EQ(CreatureRadiusOf(1.0f, 0.6f), 3.0f);
	EXPECT_EQ(CreatureRadiusOf(std::nullopt, 1.0f), 5.0f);
}

// The texture's centre: the camera's focus on the land, or 48 m from the camera's foot along the way to a farther one
TEST(GrassBend, TheTexturesCentreIsTheFocusWithinReachOfTheCamera)
{
	// 40 m away (24, 32): the focus itself
	EXPECT_EQ(CentreFor({100.0f, 200.0f}, {124.0f, 232.0f}), glm::vec2(124.0f, 232.0f));
	// 60 m (36, 48) away: 48 m along it, 0.8 of the way
	EXPECT_EQ(CentreFor({100.0f, 200.0f}, {136.0f, 248.0f}), glm::vec2(128.8f, 238.4f));
	EXPECT_EQ(CentreFor({100.0f, 200.0f}, {100.0f, 200.0f}), glm::vec2(100.0f, 200.0f));
}

// The push fades as the hand's trail does, exp(-4 x seconds); a paused frame keeps it all
TEST(GrassBend, ThePushFadesAsTheHandsTrail)
{
	EXPECT_EQ(FadeOver(0.0f), 1.0f);
	EXPECT_FLOAT_EQ(FadeOver(0.25f), std::exp(-1.0f));
}

// A bender's speed: its step over the time it took (the frames it stood, and its own), held while it stands, let go
// after half a second; one not seen since the last Forget is let go
TEST(GrassBend, ABendersSpeedIsItsLastStepOverTheTimeItTook)
{
	Tracks tracks;
	EXPECT_EQ(tracks.Step(1, {0.0f, 0.0f}, 0.1f), glm::vec2(0.0f));
	// 1 m in 0.1 s
	EXPECT_EQ(tracks.Step(1, {1.0f, 0.0f}, 0.1f), glm::vec2(10.0f, 0.0f));
	// standing 0.2 s: held; 0.5 s: let go
	EXPECT_EQ(tracks.Step(1, {1.0f, 0.0f}, 0.2f), glm::vec2(10.0f, 0.0f));
	EXPECT_EQ(tracks.Step(1, {1.0f, 0.0f}, 0.3f), glm::vec2(0.0f));
	// 1 m over the 0.5 s it stood and this frame's 0.1
	EXPECT_FLOAT_EQ(tracks.Step(1, {2.0f, 0.0f}, 0.1f).x, 1.0f / 0.6f);
	// seen this round: kept by the first Forget; not seen since: let go by the second, so it starts again at 0
	tracks.Forget();
	tracks.Forget();
	EXPECT_EQ(tracks.Step(1, {5.0f, 0.0f}, 0.1f), glm::vec2(0.0f));
}

// The benders a frame draws: within the texture's square (a bender's disc reaching into it counts), nearer the camera
// first, at most k_MostBenders
TEST(GrassBend, AFrameDrawsTheNearestBendersInItsSquare)
{
	const std::vector<Bender> benders {{.at = {70.0f, 64.0f}, .radius = 0.6f},
	                                   {.at = {-10.0f, 0.0f}, .radius = 0.6f},
	                                   {.at = {64.0f, 64.0f}, .radius = 0.6f},
	                                   {.at = {-0.5f, 10.0f}, .radius = 0.6f}};
	const auto drawn = NearestIn(benders, {0.0f, 0.0f}, {64.0f, 64.0f});
	ASSERT_EQ(drawn.size(), 3U);
	EXPECT_EQ(drawn[0].at, glm::vec2(64.0f, 64.0f));
	EXPECT_EQ(drawn[1].at, glm::vec2(70.0f, 64.0f));
	EXPECT_EQ(drawn[2].at, glm::vec2(-0.5f, 10.0f));
	const std::vector<Bender> crowd(k_MostBenders + 10, Bender {.at = {64.0f, 64.0f}, .radius = 0.6f});
	EXPECT_EQ(NearestIn(crowd, {0.0f, 0.0f}, {64.0f, 64.0f}).size(), k_MostBenders);
}

// With the square ahead of the camera, a crowd about its centre does not push out the villager at the camera's feet:
// the 120 are the nearest to the camera
TEST(GrassBend, TheVillagerAtTheCamerasFeetIsKeptInACrowdAhead)
{
	// the camera at (20, 64), the square's centre 44 m ahead at (64, 64); 130 villagers at the centre, one at the feet
	std::vector<Bender> benders(k_MostBenders + 10, Bender {.at = {64.0f, 64.0f}, .radius = 0.6f});
	benders.push_back({.at = {21.0f, 64.0f}, .radius = 0.6f});
	const auto drawn = NearestIn(benders, {0.0f, 0.0f}, {20.0f, 64.0f});
	ASSERT_EQ(drawn.size(), k_MostBenders);
	EXPECT_EQ(drawn.front().at, glm::vec2(21.0f, 64.0f));
}

// A texel's push: the longest of the last frame's (faded) and each bender's, away from its centre and along its speed,
// the more the nearer, at most 1 long
TEST(GrassBend, ATexelTakesTheLongestPush)
{
	const std::vector<Bender> standing {{.at = {0.0f, 0.0f}, .radius = 1.0f, .velocity = {0.0f, 0.0f}}};
	// half way out: 0.5 away
	EXPECT_EQ(PushAt({0.5f, 0.0f}, {0.2f, 0.0f}, standing, 1.0f), glm::vec2(0.5f, 0.0f));
	// a longer push left from the frames before is kept
	EXPECT_EQ(PushAt({0.5f, 0.0f}, {0.0f, 0.8f}, standing, 1.0f), glm::vec2(0.0f, 0.8f));
	// outside the radius, and at the very centre of one standing still: nothing of its own
	EXPECT_EQ(PushAt({1.5f, 0.0f}, {0.1f, 0.0f}, standing, 1.0f), glm::vec2(0.1f, 0.0f));
	EXPECT_EQ(PushAt({0.0f, 0.0f}, {0.0f, 0.0f}, standing, 1.0f), glm::vec2(0.0f, 0.0f));
	// three times as strong: 0.75 x 3 = 2.25 along x, held to 1
	EXPECT_EQ(PushAt({0.25f, 0.0f}, {0.0f, 0.0f}, standing, 3.0f), glm::vec2(1.0f, 0.0f));
	// walking at 20 m/s along x: away (0, 1) and fully along (1, 0), half way out
	const std::vector<Bender> walking {{.at = {0.0f, 0.0f}, .radius = 1.0f, .velocity = {20.0f, 0.0f}}};
	EXPECT_EQ(PushAt({0.0f, 0.5f}, {0.0f, 0.0f}, walking, 1.0f), glm::vec2(0.5f, 0.5f));
}
