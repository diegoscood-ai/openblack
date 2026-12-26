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

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Graphics/NatureSway.h"

using namespace openblack::graphics::nature_sway;

TEST(NatureSway, TheHandBendsPlantsAwayFromItAndAlongItsMovementWithinItsRadius)
{
	const HandPush still {.point = {100.0f, 100.0f}, .above = 0.0f, .radius = 4.0f, .strength = 1.0f};
	// a plant 1 east of the hand, 2 tall: three quarters of its nearness, away to the east
	const auto east = HandBend({101.0f, 100.0f}, 2.0f, still);
	EXPECT_NEAR(east.x, 0.75f * 2.0f * k_MostBend, 1e-5f);
	EXPECT_NEAR(east.y, 0.0f, 1e-6f);
	// none at or beyond the radius, none from a hand too high, none with no strength
	EXPECT_EQ(HandBend({104.0f, 100.0f}, 2.0f, still), glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight}),
	          glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .strength = 0.0f}), glm::vec2(0.0f));
	// a hand half its height up bends half as much
	EXPECT_NEAR(
	    HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight / 2.0f, .radius = 4.0f})
	        .x,
	    east.x / 2.0f, 1e-5f);
	// moving north fast: the plant under it is pushed north, and no bend is more than its most
	const HandPush moving {.point = {100.0f, 100.0f}, .velocity = {0.0f, 20.0f}, .radius = 4.0f, .strength = 2.0f};
	const auto under = HandBend({100.0f, 100.0f}, 2.0f, moving);
	EXPECT_NEAR(under.x, 0.0f, 1e-6f);
	EXPECT_NEAR(under.y, 2.0f * k_MostBend, 1e-5f);
	EXPECT_LE(glm::length(HandBend({100.5f, 100.0f}, 2.0f, moving)), 2.0f * k_MostBend + 1e-5f);
}

TEST(NatureSway, TheHandsTrailBendsAPlantAtOnceAndLetsItSpringBack)
{
	const glm::vec2 foot(1005.0f, 1005.0f);
	const HandSample hand {.point = {1004.0f, 1005.0f}, .above = 0.0f};
	// the hand by the plant: its trail bends the plant at once, as far as the hand's own bend
	HandTrail trail;
	trail = NextHandTrail(trail, hand, 0.033f);
	const auto pushed = TrailBend(foot, 1.0f, trail, 3.0f, 1.0f);
	const auto target = HandBend(foot, 1.0f, {.point = hand.point, .above = 0.0f, .radius = 3.0f, .strength = 1.0f});
	EXPECT_GT(pushed.x, 0.0f);
	EXPECT_EQ(pushed, target);
	// the hand gone: the bend comes back up, exp(-4 x the seconds since)
	for (int frame = 1; frame <= 30; ++frame)
	{
		trail = NextHandTrail(trail, std::nullopt, 1.0f / 30.0f);
	}
	const auto back = TrailBend(foot, 1.0f, trail, 3.0f, 1.0f);
	EXPECT_NEAR(glm::length(back), glm::length(target) * std::exp(-4.0f), 0.01f);
	// far from the hand, or with no radius, no bend
	EXPECT_EQ(TrailBend({1100.0f, 1005.0f}, 1.0f, trail, 3.0f, 1.0f), glm::vec2(0.0f));
	EXPECT_EQ(TrailBend(foot, 1.0f, trail, 0.0f, 1.0f), glm::vec2(0.0f));
}

TEST(NatureSway, TheHandsTrailKeepsItsLastSamplesApartAndTheSameStepsGiveTheSameTrail)
{
	const auto run = [] {
		HandTrail trail;
		for (int frame = 0; frame < 120; ++frame)
		{
			const HandSample hand {
			    .point = {1000.0f + (0.1f * static_cast<float>(frame)), 1000.0f}, .above = 1.0f, .velocity = {3.0f, 0.0f}};
			trail = NextHandTrail(trail, hand, 1.0f / 30.0f);
		}
		return trail;
	};
	const auto trail = run();
	// at most k_HandTrail, the newest the hand now, the others at least the spacing apart
	ASSERT_EQ(trail.count, k_HandTrail);
	EXPECT_FLOAT_EQ(trail.samples.at(0).age, 0.0f);
	EXPECT_FLOAT_EQ(trail.samples.at(0).point.x, 1011.9f);
	for (size_t i = 1; i < trail.count; ++i)
	{
		EXPECT_GE(trail.samples.at(i).age - trail.samples.at(i - 1).age, k_HandTrailSpacing - 0.04f);
	}
	// the same steps, the same trail
	const auto again = run();
	for (size_t i = 0; i < trail.count; ++i)
	{
		EXPECT_EQ(trail.samples.at(i).point, again.samples.at(i).point);
		EXPECT_EQ(trail.samples.at(i).age, again.samples.at(i).age);
	}
	EXPECT_FLOAT_EQ(TrailWeight(0.0f), 1.0f);
	EXPECT_NEAR(TrailWeight(0.25f), std::exp(-1.0f), 1e-6f);
}

TEST(NatureSway, NoWindOrNoStrengthSwaysNothing)
{
	EXPECT_EQ(WindSway({10.0f, 20.0f}, 1.0f, {}, 1.0f), glm::vec2(0.0f));
	EXPECT_EQ(WindSway({10.0f, 20.0f}, 1.0f, {.velocity = {6.0f, 0.0f}}, 0.0f), glm::vec2(0.0f));
}

TEST(NatureSway, ThePlantsLeanDownwindByTheWindsSpeedWithGustsComingAndGoing)
{
	// Land 1's wind, 6 m/s along x: a lean of 0.18 of the height, from 60% of it in a lull to all of it in a gust
	const Wind wind {.velocity = {6.0f, 0.0f}, .phase = 0.0f};
	const float lean = k_WindLeanPerSpeed * 6.0f;
	// at the place a quarter of a gust's length downwind the sine is 1: the gust's top
	const auto gust = WindSway({k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 1.0f);
	EXPECT_NEAR(gust.x, lean * 2.0f, 1e-5f);
	EXPECT_FLOAT_EQ(gust.y, 0.0f);
	const auto lull = WindSway({3.0f * k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 1.0f);
	EXPECT_NEAR(lull.x, lean * (1.0f - k_WindGust) * 2.0f, 1e-5f);
	// half the strength, half the lean; a storm's wind leans them no further than the most
	EXPECT_NEAR(WindSway({k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 0.5f).x, lean, 1e-5f);
	const auto storm = WindSway({0.0f, k_WindGustLength / 4.0f}, 1.0f, {.velocity = {0.0f, 15.0f}}, 1.0f);
	EXPECT_NEAR(storm.y, k_MostWindLean, 1e-5f);
}

TEST(NatureSway, TheWindEasesTowardsTheGamesAndItsGustsMoveDownwindAtItsSpeed)
{
	Wind wind;
	// a quarter of the ease's time: a quarter of the way
	wind = NextWind(wind, {8.0f, 0.0f}, k_WindEase / 4.0f);
	EXPECT_FLOAT_EQ(wind.velocity.x, 2.0f);
	EXPECT_NEAR(wind.phase, 2.0f * (k_WindEase / 4.0f) / k_WindGustLength, 1e-6f);
	// a frame of no time changes nothing; a long one reaches the game's wind
	EXPECT_EQ(NextWind(wind, {8.0f, 0.0f}, 0.0f).velocity, wind.velocity);
	wind = NextWind(wind, {8.0f, 0.0f}, k_WindEase * 2.0f);
	EXPECT_FLOAT_EQ(wind.velocity.x, 8.0f);
	// the gusts' place stays within a gust's length
	for (int i = 0; i < 100; ++i)
	{
		wind = NextWind(wind, {8.0f, 0.0f}, 0.25f);
		EXPECT_GE(wind.phase, 0.0f);
		EXPECT_LT(wind.phase, 1.0f);
	}
	// still air: the gusts still move, at the least speed, so a wind rising again does not start from a standstill
	const auto calm = NextWind({.velocity = {0.0f, 0.0f}, .phase = 0.0f}, {0.0f, 0.0f}, 1.0f);
	EXPECT_NEAR(calm.phase, k_LeastGustSpeed / k_WindGustLength, 1e-6f);
}

TEST(NatureSway, ThePlantsMoveOnTheGamesFrameStepsSoTheSameStepsGiveTheSameWind)
{
	// the frame step: the game's whole milliseconds, none while paused, at most a quarter of a second
	EXPECT_FLOAT_EQ(StepSeconds(33), 0.033f);
	EXPECT_FLOAT_EQ(StepSeconds(0), 0.0f);
	EXPECT_FLOAT_EQ(StepSeconds(1000), k_LongestPlantStep);
	// two runs of the same steps: the same wind, step for step
	const std::array<uint32_t, 6> steps = {33, 33, 0, 16, 250, 33};
	const auto run = [&steps] {
		Wind wind;
		std::vector<Wind> states;
		for (const auto ms : steps)
		{
			wind = NextWind(wind, {6.0f, 0.0f}, StepSeconds(ms));
			states.push_back(wind);
		}
		return states;
	};
	const auto first = run();
	const auto second = run();
	ASSERT_EQ(first.size(), second.size());
	for (size_t i = 0; i < first.size(); ++i)
	{
		EXPECT_EQ(first[i].velocity, second[i].velocity);
		EXPECT_EQ(first[i].phase, second[i].phase);
	}
	// a paused frame moves nothing
	EXPECT_EQ(first[2].phase, first[1].phase);
}

// The Mods tab's preview of a mesh kind: each plant's row as its cell would keep it, at its foot and turned by its turn,
// scaled to its height, with a pick of 0 (every one kept)
