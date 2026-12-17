/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <gtest/gtest.h>

#include "ECS/FireFlies.h"
#include "Graphics/ModCrittersPass.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;
namespace pass = openblack::graphics::mod_critters_pass;
using mod_critters::Kind;

namespace
{
uint32_t Ground(std::string_view name)
{
	return static_cast<uint32_t>(std::ranges::find(k_ModSdkGrounds, name) - k_ModSdkGrounds.begin());
}

mod_critters::CritterKind KindOf(Kind kind, float density, mod_critters::When when = mod_critters::When::Day)
{
	return {.mod = "critters",
	        .name = "test",
	        .animation = "assets/Test",
	        .kind = kind,
	        .density = density,
	        .sizeLeast = 0.5f,
	        .sizeMost = 0.5f,
	        .loop = 1.0f,
	        .when = when,
	        .frames = {.texture = "critters:assets/Test",
	                   .frameWidth = 128,
	                   .frameHeight = 128,
	                   .columns = 2,
	                   .rows = 1,
	                   .delays = {40, 40}}};
}

/// A flat land at 10 m, all of it of one ground
pass::Land FlatLand(uint32_t material)
{
	return {.heightAt = [](glm::vec2) { return std::optional(10.0f); },
	        .materialAt = [material](glm::ivec2) { return std::optional(material); }};
}
} // namespace

TEST(ModCrittersPass, EachKindReachesCoreNaturesDrawDistanceTimesItsSectionsShare)
{
	auto bees = KindOf(Kind::Bees, 10.0f);
	EXPECT_FLOAT_EQ(pass::ReachOf(bees, 200.0f), 200.0f);
	bees.distanceShare = 0.3f;
	EXPECT_FLOAT_EQ(pass::ReachOf(bees, 200.0f), 60.0f);
}

TEST(ModCrittersPass, EachKindFacesAndHoversAsItLives)
{
	EXPECT_EQ(pass::FacingOf(Kind::Bees), pass::Facing::Camera);
	EXPECT_EQ(pass::FacingOf(Kind::Firefly), pass::Facing::Wings);
	EXPECT_EQ(pass::FacingOf(Kind::Grasshopper), pass::Facing::Upright);
	EXPECT_EQ(pass::FacingOf(Kind::Ants), pass::Facing::Lying);
	EXPECT_EQ(pass::FacingOf(Kind::Butterflies), pass::Facing::Wings);
	EXPECT_GT(pass::HoverOf(Kind::Flies), 0.0f);
	EXPECT_EQ(pass::HoverOf(Kind::Ants), 0.0f);
	EXPECT_TRUE(pass::LivesOn(Kind::Flies, Ground("grass")));
	EXPECT_FALSE(pass::LivesOn(Kind::Flies, Ground("snow")));
	EXPECT_TRUE(pass::LivesOn(Kind::Ants, Ground("sand")));
	EXPECT_FALSE(pass::LivesOn(Kind::Ants, Ground("deep_water")));
}

TEST(ModCrittersPass, TheHashIsTheSameEveryTimeAndSpreadsBetweenZeroAndOne)
{
	EXPECT_EQ(pass::Hash01(12, -4, 3, 7), pass::Hash01(12, -4, 3, 7));
	EXPECT_NE(pass::Hash01(12, -4, 3, 7), pass::Hash01(12, -4, 3, 8));
	float least = 1.0f;
	float most = 0.0f;
	for (int32_t x = 0; x < 200; ++x)
	{
		const float h = pass::Hash01(x, 5, 1, 0);
		least = std::min(least, h);
		most = std::max(most, h);
	}
	EXPECT_GE(least, 0.0f);
	EXPECT_LT(most, 1.0f);
	EXPECT_LT(least, 0.05f);
	EXPECT_GT(most, 0.95f);
}

TEST(ModCrittersPass, SwarmsAreMadeOnTheirGroundNearTheCameraByDayOnly)
{
	const auto flies = KindOf(Kind::Flies, 100.0f);
	const pass::Inputs day {.eye = {1000.0f, 30.0f, 1000.0f}};
	const auto onGrass = pass::SpotsOf(flies, 0, day, FlatLand(Ground("grass")));
	EXPECT_FALSE(onGrass.empty());
	for (const auto& spot : onGrass)
	{
		EXPECT_LE(glm::distance(glm::vec2(spot.place.x, spot.place.z), glm::vec2(1000.0f, 1000.0f)),
		          pass::ReachOf(flies, day.drawDistance));
		EXPECT_FLOAT_EQ(spot.place.y, 10.0f + pass::HoverOf(Kind::Flies));
		EXPECT_FLOAT_EQ(spot.size, 0.5f);
	}
	// the same spots every time
	const auto again = pass::SpotsOf(flies, 0, day, FlatLand(Ground("grass")));
	ASSERT_EQ(again.size(), onGrass.size());
	EXPECT_EQ(again.front().place, onGrass.front().place);
	// none on snow, none at night, none of no density
	EXPECT_TRUE(pass::SpotsOf(flies, 0, day, FlatLand(Ground("snow"))).empty());
	const pass::Inputs night {.eye = day.eye, .dayShare = 0.0f, .nightShare = 1.0f};
	EXPECT_TRUE(pass::SpotsOf(flies, 0, night, FlatLand(Ground("grass"))).empty());
	EXPECT_TRUE(pass::SpotsOf(KindOf(Kind::Flies, 0.0f), 0, day, FlatLand(Ground("grass"))).empty());
}

TEST(ModCrittersPass, AFireflysInsectShowsWhereTheGameDrewItsFireflyWholeWithinFortyMetres)
{
	const auto blue = KindOf(Kind::Firefly, 0.0f, mod_critters::When::Night);
	const std::vector<glm::vec3> fireflies {{0.0f, 0.0f, 10.0f}, {0.0f, 0.0f, 60.0f}, {0.0f, 0.0f, 90.0f}};
	const pass::Inputs night {.drawDistance = 80.0f, .dayShare = 0.0f, .nightShare = 1.0f, .fireflies = fireflies};
	const auto spots = pass::SpotsOf(blue, 0, night, {});
	ASSERT_EQ(spots.size(), 2u);
	EXPECT_EQ(spots[0].place, fireflies[0]);
	EXPECT_FLOAT_EQ(spots[0].share, 1.0f);
	EXPECT_FLOAT_EQ(spots[1].share, 0.5f);
	// whatever the hour: the game decides when its fireflies are drawn, and none without them
	const pass::Inputs dusk {.drawDistance = 80.0f, .dayShare = 0.0f, .nightShare = 0.0f, .fireflies = fireflies};
	EXPECT_EQ(pass::SpotsOf(blue, 0, dusk, {}).size(), 2u);
	EXPECT_TRUE(pass::SpotsOf(blue, 0, pass::Inputs {}, {}).empty());
}

TEST(ModCrittersPass, ASwarmFliesTheFirefliesLoopsAndAGrasshopperRestsOnItsFirstFrame)
{
	const auto flies = KindOf(Kind::Flies, 100.0f);
	pass::Spot spot {.place = {5.0f, 11.0f, 5.0f}, .size = 0.5f, .speedA = 1.2f, .speedB = 0.8f};
	spot.phases = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
	const pass::Inputs at {.seconds = 3.0f};
	const auto row = pass::RowOf(flies, spot, at);
	const auto loops = ecs::fire_flies::DriftOffset(3.0f, 1.2f, 0.8f, spot.phases, 1.0f);
	EXPECT_EQ(glm::vec3(row[0]), spot.place + loops);
	EXPECT_FLOAT_EQ(row[0].w, 0.5f);
	EXPECT_FLOAT_EQ(row[2].x, 0.0f);
	// 3 s is 3000 ms: frame 1 of two of 40 ms (3000 % 80 = 40)
	EXPECT_FLOAT_EQ(row[1].x, 0.5f);
	const auto grasshopper = KindOf(Kind::Grasshopper, 10.0f);
	const auto resting = pass::RowOf(grasshopper, spot, at);
	EXPECT_EQ(glm::vec3(resting[0]), spot.place);
	EXPECT_FLOAT_EQ(resting[1].x, 0.0f);
	EXPECT_FLOAT_EQ(resting[2].x, 1.0f);
}

TEST(ModCrittersPass, AGrasshopperRestsUntilSomethingComesNearThenJumpsAwayAtTwiceItsSpeed)
{
	auto grasshoppers = KindOf(Kind::Grasshopper, 100.0f);
	// four frames of 100 ms: a jump of 400 ms played in 200
	grasshoppers.frames.delays = {100, 100, 100, 100};
	grasshoppers.movement = {.routine = mod_critters::Routine::Walk, .speedLeast = 0.0f, .speedMost = 0.0f, .reach = 0.2f};
	EXPECT_FLOAT_EQ(pass::JumpSeconds(grasshoppers.frames), 0.2f);
	const auto flat = [](glm::vec2) { return std::optional(0.0f); };
	const pass::Spot home {.place = {10.0f, 0.0f, 10.0f}, .size = 1.0f, .key = 5};
	const auto key = pass::StreamKeyOf(grasshoppers, 1, home.key, 0);
	const glm::vec2 right(1.0f, 0.0f);
	pass::Mover hopper;
	// nothing near: at rest on its first frame
	auto spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 0.01f, {}, right, flat, nullptr, key);
	EXPECT_EQ(spot.frame, std::optional<uint32_t>(0));
	EXPECT_FALSE(hopper.running);
	// a villager 2 m to its right: it jumps to the left, drawn mirrored
	const glm::vec2 at = hopper.walker.at;
	const pass::NearGrid villager(std::vector<glm::vec3> {{at.x + 2.0f, 0.0f, at.y}});
	spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 0.075f, villager, right, flat, nullptr, key);
	ASSERT_TRUE(hopper.running);
	EXPECT_TRUE(spot.mirrored);
	// 75 ms on: 150 ms of the GIF, its second frame
	EXPECT_EQ(spot.frame, std::optional<uint32_t>(1));
	// past its 200 ms: landed 0.82 of its size to the left, resting on its first frame
	spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 0.2f, villager, right, flat, nullptr, key);
	EXPECT_FALSE(hopper.running);
	EXPECT_NEAR(hopper.walker.at.x, at.x - pass::k_JumpReach, 1.0e-4f);
	EXPECT_EQ(spot.frame, std::optional<uint32_t>(0));
	// still near, but it rests 2 s before another jump (steps shorter than a jump, so one is seen under way)
	spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 1.0f, villager, right, flat, nullptr, key);
	EXPECT_FALSE(hopper.running);
	spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 0.95f, villager, right, flat, nullptr, key);
	EXPECT_FALSE(hopper.running);
	spot = home;
	pass::StepWalker(hopper, grasshoppers, spot, 0.06f, villager, right, flat, nullptr, key);
	EXPECT_TRUE(hopper.running);
}

TEST(ModCrittersPass, TheBeesGatherAtTheFlowersAndTheMothsAlsoAtTheLights)
{
	const pass::Land grass = FlatLand(Ground("grass"));
	const std::vector<glm::vec3> flowers {{5.0f, 10.0f, 5.0f}, {300.0f, 10.0f, 300.0f}};
	// every flower near enough has its swarm at a density of a hundred; none in the cells while there are flowers
	const pass::Inputs day {.flowers = flowers};
	const auto bees = pass::SpotsOf(KindOf(Kind::Bees, 100.0f), 0, day, grass);
	ASSERT_EQ(bees.size(), 1u);
	EXPECT_EQ(bees[0].place, flowers[0] + glm::vec3(0.0f, pass::HoverOf(Kind::Bees), 0.0f));
	// with no flowers drawn, over the meadows' cells as the flies
	EXPECT_GT(pass::SpotsOf(KindOf(Kind::Bees, 100.0f), 0, pass::Inputs {}, grass).size(), 1u);
	// the moths at night: a swarm at the light, with tighter loops, besides those in the fields
	const std::vector<glm::vec3> lights {{20.0f, 14.0f, 0.0f}};
	const pass::Inputs night {.dayShare = 0.0f, .nightShare = 1.0f, .lights = lights};
	const auto moths = pass::SpotsOf(KindOf(Kind::Moths, 0.0f, mod_critters::When::Night), 0, night, FlatLand(Ground("snow")));
	ASSERT_EQ(moths.size(), 1u);
	EXPECT_EQ(moths[0].place, lights[0]);
	EXPECT_FLOAT_EQ(moths[0].loopShare, pass::k_LightLoopShare);
}

// A crab walks sideways on the walk routine, runs from the hand along the ground, buries itself where its run ends and
// comes up nearby, never off its ground
TEST(ModCrittersPass, ACrabWalksSidewaysRunsFromTheHandBuriesItselfAndComesUpNearby)
{
	EXPECT_TRUE(pass::LivesOn(Kind::Crabs, Ground("wet_sand")));
	EXPECT_FALSE(pass::LivesOn(Kind::Crabs, Ground("grass")));
	auto crabs = KindOf(Kind::Crabs, 100.0f);
	crabs.movement = {.routine = mod_critters::Routine::Walk, .sideways = true};
	const auto flat = [](glm::vec2) { return std::optional(0.5f); };
	// it may walk only on x of at least 5
	const auto allowed = [](glm::vec2 place) { return place.x >= 5.0f; };
	const pass::Spot home {.place = {10.0f, 0.5f, 10.0f}, .size = 1.0f, .key = 0x77};
	const auto key = pass::StreamKeyOf(crabs, 3, home.key, 2);
	const pass::NearGrid none;
	pass::Mover crab;
	for (int frame = 0; frame < 2000; ++frame)
	{
		auto spot = home;
		pass::StepWalker(crab, crabs, spot, 1.0f / 60.0f, none, {1.0f, 0.0f}, flat, allowed, key);
		ASSERT_GE(spot.place.x, 5.0f) << frame;
		EXPECT_FLOAT_EQ(spot.place.y, 0.5f);
	}
	// sideways: it faces across its way
	auto facing = home;
	pass::StepWalker(crab, crabs, facing, 0.0f, none, {1.0f, 0.0f}, flat, allowed, key);
	EXPECT_NEAR(facing.turn * glm::two_pi<float>(), crab.walker.heading + glm::half_pi<float>(), 1.0e-4f);
	// the hand by it: it runs off, away from it, then buries itself and is hidden
	const glm::vec2 at = crab.walker.at;
	const pass::NearGrid hand(std::vector<glm::vec3> {{at.x - 1.0f, 0.0f, at.y}});
	auto running = home;
	pass::StepWalker(crab, crabs, running, 1.0f / 60.0f, hand, {1.0f, 0.0f}, flat, allowed, key);
	EXPECT_TRUE(crab.running);
	EXPECT_GT(crab.walker.at.x, at.x);
	for (int frame = 0; frame < 120 && crab.hidden <= 0.0f; ++frame)
	{
		auto spot = home;
		pass::StepWalker(crab, crabs, spot, 1.0f / 60.0f, none, {1.0f, 0.0f}, flat, allowed, key);
	}
	ASSERT_GT(crab.hidden, 0.0f);
	auto hidden = home;
	pass::StepWalker(crab, crabs, hidden, 1.0f / 60.0f, none, {1.0f, 0.0f}, flat, allowed, key);
	EXPECT_EQ(hidden.share, 0.0f);
	// up again after its time, within reach of where it hid
	const glm::vec2 hid = crab.walker.at;
	auto up = home;
	pass::StepWalker(crab, crabs, up, pass::k_CrabBuried, none, {1.0f, 0.0f}, flat, allowed, key);
	EXPECT_EQ(crab.hidden, 0.0f);
	EXPECT_LE(glm::distance(crab.walker.at, hid), pass::k_CrabComeUp);
}

// A butterfly lies flat as it flies, its picture's top along where its loops take it (user, 2026-12-15)
TEST(ModCrittersPass, AButterflyLiesFlatOnItsHingedWingsWithItsTopAlongItsFlight)
{
	auto butterfly = KindOf(Kind::Butterflies, 30.0f);
	butterfly.loop = 0.4f;
	pass::Spot spot {.place = {0.0f, 11.0f, 0.0f}, .size = 1.0f, .speedA = 1.1f, .speedB = 0.9f};
	spot.phases = {0.3f, 1.2f, 0.0f, 2.0f, 0.7f, 0.0f};
	const pass::Inputs at {.seconds = 4.0f};
	const auto row = pass::RowOf(butterfly, spot, at);
	EXPECT_FLOAT_EQ(row[2].x, static_cast<float>(pass::Facing::Wings));
	const auto drift = [&](float seconds) {
		return openblack::ecs::fire_flies::DriftOffset(seconds, 1.1f, 0.9f, spot.phases, 0.4f);
	};
	const glm::vec3 going = drift(4.05f) - drift(4.0f);
	const glm::vec2 top(-row[3].y, row[3].x);
	EXPECT_NEAR(glm::dot(glm::normalize(top), glm::normalize(glm::vec2(going.x, going.z))), 1.0f, 1.0e-4f);
	// in the air, at its place plus its loops, on no slope
	EXPECT_EQ(glm::vec3(row[0]), spot.place + drift(4.0f));
	EXPECT_FLOAT_EQ(row[3].z, 0.0f);
}

// The butterflies kept: the nearest first, at most 2 a plant cell and 150 in all (user, 2026-12-16)
TEST(ModCrittersPass, AtMostTwoButterfliesACellAndTheHundredAndFiftyNearestAreKept)
{
	std::vector<pass::Spot> spots;
	for (int x = 0; x < 40; ++x)
	{
		for (int z = 0; z < 10; ++z)
		{
			// three in each 10 m cell
			for (int n = 0; n < 3; ++n)
			{
				spots.push_back({.place = {(static_cast<float>(x) * 10.0f) + 1.0f + static_cast<float>(n), 1.0f,
				                           (static_cast<float>(z) * 10.0f) + 5.0f}});
			}
		}
	}
	pass::KeepNearestButterflies(spots, {0.0f, 0.0f, 0.0f});
	ASSERT_EQ(spots.size(), pass::k_MostButterflies);
	std::map<std::pair<int, int>, int> inCell;
	float farthest = 0.0f;
	for (const auto& spot : spots)
	{
		const float away = glm::length(glm::vec2(spot.place.x, spot.place.z));
		EXPECT_GE(away, farthest);
		farthest = away;
		const auto cell = std::pair {static_cast<int>(spot.place.x / 10.0f), static_cast<int>(spot.place.z / 10.0f)};
		EXPECT_LE(++inCell[cell], 2);
	}
}

// A butterfly's flowers: 2 or 3 others within 15 m of its own, the same whatever the flowers' order
TEST(ModCrittersPass, AButterflysFlowersAreTwoOrThreeNearItsOwn)
{
	std::vector<glm::vec3> flowers {{0.0f, 10.0f, 0.0f},   {6.0f, 10.0f, 2.0f},  {-4.0f, 11.0f, 9.0f},
	                                {10.0f, 10.0f, -8.0f}, {40.0f, 10.0f, 0.0f}, {0.0f, 10.0f, 14.5f}};
	const float hover = pass::HoverOf(Kind::Butterflies);
	std::vector<pass::Spot> spots {{.place = flowers[0] + glm::vec3(0.0f, hover, 0.0f)}};
	pass::PickStops(spots, flowers, 3);
	auto& spot = spots[0];
	ASSERT_GE(spot.stopCount, 2u);
	ASSERT_LE(spot.stopCount, 3u);
	for (size_t i = 0; i < spot.stopCount; ++i)
	{
		const auto stop = spot.place + spot.stops.at(i) - glm::vec3(0.0f, hover, 0.0f);
		EXPECT_TRUE(
		    std::ranges::any_of(flowers, [&stop](const glm::vec3& flower) { return glm::distance(flower, stop) < 1.0e-4f; }));
		EXPECT_LE(glm::length(glm::vec2(spot.stops.at(i).x, spot.stops.at(i).z)), pass::k_WanderReach);
	}
	// the same stops whatever the flowers' order
	std::vector<glm::vec3> reversed(flowers.rbegin(), flowers.rend());
	std::vector<pass::Spot> again {{.place = spot.place}};
	pass::PickStops(again, reversed, 3);
	EXPECT_EQ(again[0].stopCount, spot.stopCount);
	EXPECT_EQ(again[0].stops, spot.stops);
}

// A butterfly's routine (user, 2026-12-16): resting on a flower, flying to the next, fleeing the hand and coming home;
// its heading never turns faster than its turn rate and its place never jumps from one frame to the next
TEST(ModCrittersPass, AButterflysFlightTurnsSmoothlyAndNeverJumps)
{
	pass::Spot spot {.place = {100.0f, 11.0f, 100.0f}, .phase = 0.3f};
	spot.stops = {glm::vec3(6.0f, 0.0f, 2.0f), glm::vec3(-4.0f, 1.0f, 9.0f), glm::vec3(10.0f, 0.0f, -8.0f)};
	spot.stopCount = 3;
	pass::Butterfly butterfly;
	constexpr float k_Frame = 1.0f / 60.0f;
	const pass::NearGrid none;
	pass::NearGrid hand;
	std::optional<glm::vec3> place;
	std::optional<float> heading;
	size_t rested = 0;
	bool flew = false;
	bool fled = false;
	for (int frame = 0; frame < 60 * 120; ++frame)
	{
		auto drawn = spot;
		// the hand comes to it once, a minute in
		const bool handNear = frame >= 3600 && frame < 3603;
		hand.File(std::vector<glm::vec3> {butterfly.place + glm::vec3(1.0f, 0.0f, 0.0f)});
		pass::StepButterfly(butterfly, drawn, k_Frame, handNear ? hand : none, 2);
		ASSERT_TRUE(drawn.heading.has_value());
		if (place.has_value())
		{
			EXPECT_LT(glm::distance(*place, drawn.place), 0.2f) << frame;
			const float turned = std::abs(std::remainder(*drawn.heading - *heading, glm::two_pi<float>()));
			EXPECT_LE(turned, (pass::k_ButterflyTurn * k_Frame) + 1.0e-4f) << frame;
		}
		place = drawn.place;
		heading = drawn.heading;
		rested += drawn.resting ? 1U : 0U;
		flew = flew || butterfly.phase == pass::Butterfly::Phase::Fly;
		fled = fled || butterfly.phase == pass::Butterfly::Phase::Flee;
	}
	EXPECT_TRUE(flew);
	EXPECT_TRUE(fled);
	EXPECT_GT(rested, 60u * 10u);
	// the same flight again from the same start: by the game's time and the hash alone
	pass::Butterfly again;
	auto first = spot;
	auto second = spot;
	pass::Butterfly once;
	for (int frame = 0; frame < 600; ++frame)
	{
		pass::StepButterfly(once, first, k_Frame, none, 2);
		pass::StepButterfly(again, second, k_Frame, none, 2);
	}
	EXPECT_EQ(first.place, second.place);
}

// The hinged wings follow the GIF: its widest frame drawn, each frame's angle on the GIF's own delays
TEST(ModCrittersPass, AButterflysWingsTakeTheAngleOfTheFrameItsGifWouldShow)
{
	auto butterfly = KindOf(Kind::Butterflies, 30.0f);
	butterfly.frames.delays = {50, 20, 50};
	butterfly.frames.widest = 0;
	butterfly.frames.wingAngles = {0.0f, 0.6f, 0.86f};
	const pass::Spot spot {.place = {0.0f, 11.0f, 0.0f}, .size = 1.0f};
	// 60 ms in: the second frame's angle, the widest frame's picture
	const auto row = pass::RowOf(butterfly, spot, pass::Inputs {.seconds = 0.06f});
	EXPECT_FLOAT_EQ(row[2].w, 0.6f);
	EXPECT_FLOAT_EQ(row[1].x, 0.0f);
	EXPECT_FLOAT_EQ(pass::RowOf(butterfly, spot, pass::Inputs {.seconds = 0.1f}).at(2).w, 0.86f);
}

// The ants' columns live on their ground's cells and creep a little on the walk routine, never off it
TEST(ModCrittersPass, TheAntsColumnsCreepOnTheirGround)
{
	EXPECT_TRUE(pass::LivesOn(Kind::Ants, Ground("jungle_floor")));
	EXPECT_TRUE(pass::LivesOn(Kind::Ants, Ground("forest_undergrowth")));
	auto ants = KindOf(Kind::Ants, 30.0f);
	EXPECT_TRUE(pass::SpotsOf(ants, 0, pass::Inputs {}, FlatLand(Ground("snow"))).empty());
	const auto spots = pass::SpotsOf(ants, 0, pass::Inputs {}, FlatLand(Ground("jungle_floor")));
	ASSERT_FALSE(spots.empty());
	ants.movement = {.routine = mod_critters::Routine::Walk, .speedLeast = 0.05f, .speedMost = 0.15f, .reach = 1.0f};
	const auto flat = [](glm::vec2) { return std::optional(10.0f); };
	// its ground ends on the line through its home: it may creep along it and away on one side only
	const float edge = spots[0].place.z;
	const auto allowed = [edge](glm::vec2 place) { return place.y >= edge; };
	const auto key = pass::StreamKeyOf(ants, 3, spots[0].key, 0);
	pass::Mover column;
	float moved = 0.0f;
	glm::vec3 last = spots[0].place;
	for (int frame = 0; frame < 3000; ++frame)
	{
		auto spot = spots[0];
		pass::StepWalker(column, ants, spot, 1.0f / 60.0f, {}, {1.0f, 0.0f}, flat, allowed, key);
		ASSERT_GE(spot.place.z, edge);
		EXPECT_FLOAT_EQ(spot.place.y, 10.0f);
		moved += glm::distance(spot.place, last);
		last = spot.place;
	}
	// slow: a creep of a few metres in 50 s
	EXPECT_GT(moved, 0.5f);
	EXPECT_LT(moved, 50.0f * 0.15f + 0.01f);
}

// No ants' column on a house's footprint, and the others kept; the crabs keep off the footprints but not the banks
TEST(ModCrittersPass, NoCritterOnTheGroundIsPlacedOnAHousesFootprint)
{
	const auto ants = KindOf(Kind::Ants, 300.0f);
	const pass::Inputs day {};
	auto land = FlatLand(Ground("jungle_floor"));
	const auto all = pass::SpotsOf(ants, 0, day, land);
	ASSERT_GT(all.size(), 10u);
	// a house from 0 to 20 m along both
	const auto inHouse = [](glm::vec2 place) {
		return place.x >= 0.0f && place.x <= 20.0f && place.y >= 0.0f && place.y <= 20.0f;
	};
	land.onFootprint = [&inHouse](glm::vec2 place, bool) { return inHouse(place); };
	const auto kept = pass::SpotsOf(ants, 0, day, land);
	const auto housed = std::ranges::count_if(all, [&inHouse](const pass::Spot& spot) {
		return inHouse({spot.place.x, spot.place.z});
	});
	ASSERT_GT(housed, 0);
	EXPECT_EQ(kept.size(), all.size() - static_cast<size_t>(housed));
	EXPECT_TRUE(std::ranges::none_of(kept, [&inHouse](const pass::Spot& spot) {
		return inHouse({spot.place.x, spot.place.z});
	}));
	// the crabs are asked for the footprints alone, the ants for the banks too
	std::vector<bool> asked;
	land.onFootprint = [&asked](glm::vec2, bool banks) {
		asked.push_back(banks);
		return false;
	};
	(void)pass::SpotsOf(ants, 0, day, land);
	ASSERT_FALSE(asked.empty());
	EXPECT_TRUE(std::ranges::all_of(asked, [](bool banks) { return banks; }));
	asked.clear();
	auto beach = FlatLand(Ground("sand"));
	beach.seaNear = [](glm::ivec2) { return true; };
	beach.onFootprint = land.onFootprint;
	(void)pass::SpotsOf(KindOf(Kind::Crabs, 300.0f), 1, day, beach);
	ASSERT_FALSE(asked.empty());
	EXPECT_TRUE(std::ranges::none_of(asked, [](bool banks) { return banks; }));
}

// The spots on the ground kept by their cell: the same spots as made each frame, the land and its footprints read only
// as a cell first comes, again only where a footprint changed, and the frame rate's share still takes their first
TEST(ModCrittersPass, TheSpotsOnTheGroundAreMadeOnceACellAndTheSameAsMadeEachFrame)
{
	const auto ants = KindOf(Kind::Ants, 300.0f);
	const pass::Inputs day {};
	size_t reads = 0;
	auto land = FlatLand(Ground("jungle_floor"));
	land.onFootprint = [&reads](glm::vec2, bool) {
		++reads;
		return false;
	};
	const auto made = pass::SpotsOf(ants, 0, day, land);
	const auto readsEachFrame = reads;
	ASSERT_GT(readsEachFrame, 10u);
	pass::SpotCache cache;
	cache.Begin(1);
	land.cache = &cache;
	reads = 0;
	const auto first = pass::SpotsOf(ants, 0, day, land);
	EXPECT_EQ(reads, readsEachFrame);
	const auto second = pass::SpotsOf(ants, 0, day, land);
	EXPECT_EQ(reads, readsEachFrame);
	ASSERT_EQ(second.size(), made.size());
	for (size_t i = 0; i < made.size(); ++i)
	{
		EXPECT_EQ(second[i].key, made[i].key);
		EXPECT_EQ(second[i].place, made[i].place);
		EXPECT_FLOAT_EQ(second[i].size, made[i].size);
	}
	// half the frame rate's share: the first of each cell's, from the cells kept
	const auto thinned = pass::SpotsOf(ants, 0, pass::Inputs {.thin = 0.5f}, land);
	EXPECT_EQ(reads, readsEachFrame);
	land.cache = nullptr;
	EXPECT_EQ(thinned.size(), pass::SpotsOf(ants, 0, pass::Inputs {.thin = 0.5f}, land).size());
	land.cache = &cache;
	// a footprint changed: only the cells it meets read again
	reads = 0;
	cache.DropIn({0.0f, 0.0f}, {12.0f, 12.0f});
	(void)pass::SpotsOf(ants, 0, day, land);
	EXPECT_GT(reads, 0u);
	EXPECT_LT(reads, readsEachFrame / 4);
	// another land or kinds: every cell again
	reads = 0;
	cache.Begin(2);
	(void)pass::SpotsOf(ants, 0, day, land);
	EXPECT_EQ(reads, readsEachFrame);
}

// The frame rate's share thins the critters as the plants: none of the cells' with nothing kept
TEST(ModCrittersPass, TheFrameRatesShareThinsTheCrittersOfTheCells)
{
	const auto ants = KindOf(Kind::Ants, 300.0f);
	const auto floor = FlatLand(Ground("jungle_floor"));
	EXPECT_FALSE(pass::SpotsOf(ants, 0, pass::Inputs {}, floor).empty());
	EXPECT_TRUE(pass::SpotsOf(ants, 0, pass::Inputs {.thin = 0.0f}, floor).empty());
}

// A kind with words lives by the land's words at a cell, its kind's grounds left aside; one without, by its grounds
TEST(ModCrittersPass, AKindWithWordsLivesByTheLandsWordsAtACell)
{
	auto butterflies = KindOf(Kind::Butterflies, 30.0f);
	EXPECT_TRUE(pass::LivesOnCell(butterflies, Ground("grass"), {}));
	EXPECT_FALSE(pass::LivesOnCell(butterflies, std::nullopt, {}));
	butterflies.wordBiomes.set(0);  // meadow
	butterflies.wordGrounds.set(0); // grass
	EXPECT_TRUE(pass::LivesOnCell(butterflies, std::nullopt, {.biome = 0, .ground = 0}));
	EXPECT_FALSE(pass::LivesOnCell(butterflies, Ground("grass"), {.biome = 3, .ground = 0})); // the savanna's grass
	EXPECT_FALSE(pass::LivesOnCell(butterflies, Ground("grass"), {}));
	// the spots of a land by words: on a meadow's grass, none on the desert's sand
	const pass::Inputs day {.eye = {1000.0f, 30.0f, 1000.0f}};
	auto words = FlatLand(Ground("sand"));
	words.wordsAt = [](glm::ivec2) { return openblack::mod_plants::MaterialWord {.biome = 0, .ground = 0}; };
	auto flies = KindOf(Kind::Flies, 100.0f);
	flies.wordGrounds.set(0);
	EXPECT_FALSE(pass::SpotsOf(flies, 0, day, words).empty());
	words.wordsAt = [](glm::ivec2) { return openblack::mod_plants::MaterialWord {.biome = 4, .ground = 1}; };
	EXPECT_TRUE(pass::SpotsOf(flies, 0, day, words).empty());
}

// With no 3D flowers drawn (the plants off), the butterflies still live on their ground, each other's places their flowers
TEST(ModCrittersPass, WithNoFlowersTheButterfliesFlyBetweenEachOthersPlaces)
{
	const auto butterflies = KindOf(Kind::Butterflies, 100.0f);
	const pass::Inputs day {.eye = {1000.0f, 30.0f, 1000.0f}};
	const auto spots = pass::SpotsOf(butterflies, 0, day, FlatLand(Ground("grass")));
	ASSERT_FALSE(spots.empty());
	size_t withStops = 0;
	for (const auto& spot : spots)
	{
		withStops += spot.stopCount > 0 ? 1U : 0U;
		for (uint8_t i = 0; i < spot.stopCount; ++i)
		{
			// each stop another's place, within its reach, at the same height above the land
			const auto stop = spot.place + spot.stops.at(i);
			EXPECT_LE(glm::distance(glm::vec2(stop.x, stop.z), glm::vec2(spot.place.x, spot.place.z)), pass::k_WanderReach);
			EXPECT_NEAR(stop.y, spot.place.y, 1.0e-4f);
		}
	}
	EXPECT_GT(withStops, 0U);
}

// A butterfly kind's movement sets its routine's speed and rest; none given keeps the routine's own
TEST(ModCrittersPass, AButterflyKindsMovementSetsItsSpeedAndRest)
{
	const auto own = pass::ButterflyNumbersOf({});
	EXPECT_FLOAT_EQ(own.speed, pass::k_ButterflySpeed);
	EXPECT_FLOAT_EQ(own.restLeast, pass::k_ButterflyRestLeast);
	EXPECT_FLOAT_EQ(own.restSpread, pass::k_ButterflyRestSpread);
	mod_critters::Movement movement {.speedLeast = 1.0f, .speedMost = 3.0f, .restLeast = 1.0f, .restMost = 4.0f};
	const auto set = pass::ButterflyNumbersOf(movement);
	EXPECT_FLOAT_EQ(set.speed, 2.0f);
	EXPECT_FLOAT_EQ(set.restLeast, 1.0f);
	EXPECT_FLOAT_EQ(set.restSpread, 3.0f);
}

// A swimming kind's critter weaves about its place as a fish about its shoal's point, the same from the same stream,
// still while paused, and flees what comes near
TEST(ModCrittersPass, ASwimmingCritterWeavesAboutItsPlaceAndFleesWhatComesNear)
{
	auto flies = KindOf(Kind::Flies, 100.0f);
	flies.movement = {.routine = mod_critters::Routine::Swim, .speedLeast = 0.5f, .speedMost = 1.5f, .reach = 3.0f};
	const pass::Spot home {.place = {100.0f, 11.5f, 100.0f}, .key = 0x1234};
	const auto key = pass::StreamKeyOf(flies, 7, home.key, 1);
	const pass::NearGrid none;
	pass::Mover a;
	pass::Mover b;
	float farthest = 0.0f;
	for (int frame = 0; frame < 3000; ++frame)
	{
		auto spotA = home;
		auto spotB = home;
		pass::StepSwimmer(a, flies, spotA, 1.0f / 60.0f, none, key);
		pass::StepSwimmer(b, flies, spotB, 1.0f / 60.0f, none, key);
		ASSERT_EQ(spotA.place, spotB.place) << frame;
		farthest = std::max(farthest, glm::distance(glm::vec2(spotA.place.x, spotA.place.z), glm::vec2(100.0f, 100.0f)));
		// bobbing 0.3 m about its height
		EXPECT_NEAR(spotA.place.y, 11.5f, 0.3001f);
	}
	// about its place, never far off
	EXPECT_GT(farthest, 0.5f);
	EXPECT_LT(farthest, 10.0f);
	// paused, nothing moves
	auto paused = home;
	pass::Mover kept = a;
	pass::StepSwimmer(kept, flies, paused, 0.0f, none, key);
	EXPECT_EQ(kept.swimmer.position, a.swimmer.position);
	// something right by it: it flees
	const pass::NearGrid hand(std::vector<glm::vec3> {a.swimmer.position + glm::vec3(0.5f, 0.0f, 0.0f)});
	auto fleeing = home;
	pass::StepSwimmer(a, flies, fleeing, 1.0f / 60.0f, hand, key);
	EXPECT_GT(a.swimmer.fleeTime, 0.0f);
}

// What comes near, filed in squares, gives the same first thing a walk of the whole list gives, for any reach (one
// wider than the things are many walks the list), at squares' edges and below zero
TEST(ModCrittersPass, TheNearGridGivesTheFirstThingTheWholeListWould)
{
	std::vector<glm::vec3> things;
	uint32_t seed = 12345U;
	const auto next = [&seed]() {
		seed = seed * 1664525U + 1013904223U;
		return static_cast<float>(seed >> 8U) / static_cast<float>(1U << 24U);
	};
	for (int i = 0; i < 400; ++i)
	{
		things.emplace_back((next() * 80.0f) - 40.0f, next() * 4.0f, (next() * 80.0f) - 40.0f);
	}
	// some on a square's edge, and two at one place
	things.emplace_back(4.0f, 0.0f, -8.0f);
	things.emplace_back(4.0f, 0.0f, -8.0f);
	const pass::NearGrid grid(things);
	for (int q = 0; q < 300; ++q)
	{
		const glm::vec3 place((next() * 90.0f) - 45.0f, 0.0f, (next() * 90.0f) - 45.0f);
		for (const float reach : {0.5f, 3.0f, 4.0f, 7.5f, 500.0f})
		{
			const auto meets = [place, reach](const glm::vec3& thing) {
				return glm::length(glm::vec2(place.x - thing.x, place.z - thing.z)) < reach;
			};
			const auto walked = std::ranges::find_if(things, meets);
			const auto found = grid.FirstWithin(place, reach, meets);
			ASSERT_EQ(found.has_value(), walked != things.end()) << q << " " << reach;
			if (found.has_value())
			{
				EXPECT_EQ(*found, *walked);
			}
		}
	}
	EXPECT_FALSE(pass::NearGrid().FirstWithin({}, 4.0f, [](const glm::vec3&) { return true; }).has_value());
	// a thing or a place that is not a number meets nothing, the others found as before
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const pass::NearGrid odd(std::vector<glm::vec3> {{nan, 0.0f, nan}, {1.0f, 0.0f, 1.0f}});
	const auto any = [](const glm::vec3&) { return true; };
	EXPECT_EQ(odd.FirstWithin({1.0f, 0.0f, 1.5f}, 1.0f, any), std::optional(glm::vec3(1.0f, 0.0f, 1.0f)));
	EXPECT_FALSE(odd.FirstWithin({nan, 0.0f, 0.0f}, 1.0f, any).has_value());
	EXPECT_FALSE(odd.FirstWithin({1.0f, 0.0f, 1.0f}, nan, any).has_value());
}

// The kept states: a frame takes each critter's state in place, made the first time, and lets go those it did not draw
TEST(ModCrittersPass, TheKeptStatesStayInPlaceAndThoseNotDrawnGo)
{
	pass::KeptStates<int> states;
	states.Of(1, 1) = 10;
	states.Of(2, 1) = 20;
	states.DropUnseen(1);
	EXPECT_EQ(states.Size(), 2U);
	// the next frame draws the first alone: its state as the last frame left it, the other let go at the frame's end
	ASSERT_NE(states.Find(1), nullptr);
	EXPECT_EQ(*states.Find(1), 10);
	auto& first = states.Of(1, 2);
	EXPECT_EQ(first, 10);
	first = 11;
	states.DropUnseen(2);
	EXPECT_EQ(states.Size(), 1U);
	EXPECT_EQ(states.Find(2), nullptr);
	// one drawn again after a frame away starts anew
	EXPECT_EQ(states.Of(2, 3), 0);
	EXPECT_EQ(*states.Find(1), 11);
}
