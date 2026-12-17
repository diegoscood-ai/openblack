/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The mods' critters' movement (Mods/Nature/Movement.h): its stream, and its routines over the base's own fish and
// firefly steps, which it must leave the same bit for bit; nothing of the game's random streams is drawn

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <map>
#include <random>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <gtest/gtest.h>

#include "Common/GameRandom.h"
#include "Common/GameRandomTesting.h"
#include "ECS/FireFlies.h"
#include "ECS/FishShoals.h"
#include "Mods/Nature/Movement.h"

namespace movement = openblack::mod_critters::movement;
namespace ecs = openblack::ecs;
namespace game_random = openblack::game_random;

namespace
{
bool SameBits(float a, float b)
{
	return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}
bool SameBits(const glm::vec3& a, const glm::vec3& b)
{
	return SameBits(a.x, b.x) && SameBits(a.y, b.y) && SameBits(a.z, b.z);
}
movement::StreamKey KeyOf(int32_t x, int32_t z, uint32_t spot)
{
	return {.mod = movement::SeedOf("critters"),
	        .land = movement::SeedOf("Land1.lnd"),
	        .cellX = x,
	        .cellZ = z,
	        .kind = 3,
	        .spot = spot};
}
} // namespace

TEST(CritterStream, TheSameKeyGivesTheSameNumbersAndGoesOnFromItsCount)
{
	movement::Stream a(KeyOf(4, 7, 1));
	movement::Stream b(KeyOf(4, 7, 1));
	std::vector<float> first;
	for (int i = 0; i < 100; ++i)
	{
		first.push_back(a.Next01());
		EXPECT_TRUE(SameBits(first.back(), b.Next01())) << i;
		EXPECT_GE(first.back(), 0.0f);
		EXPECT_LT(first.back(), 1.0f);
	}
	// a stream made again from its count goes on where it was
	movement::Stream again(KeyOf(4, 7, 1), 50);
	EXPECT_TRUE(SameBits(again.Next01(), first.at(50)));
	EXPECT_EQ(a.Drawn(), 100u);
}

TEST(CritterStream, AnotherModLandCellOrSpotGivesOtherNumbers)
{
	const auto firstOf = [](movement::StreamKey key) { return movement::Stream(key).Next01(); };
	const float base = firstOf(KeyOf(4, 7, 1));
	auto otherMod = KeyOf(4, 7, 1);
	otherMod.mod = movement::SeedOf("plants");
	auto otherLand = KeyOf(4, 7, 1);
	otherLand.land = movement::SeedOf("Land2.lnd");
	EXPECT_NE(base, firstOf(otherMod));
	EXPECT_NE(base, firstOf(otherLand));
	EXPECT_NE(base, firstOf(KeyOf(7, 4, 1)));
	EXPECT_NE(base, firstOf(KeyOf(4, 7, 2)));
	EXPECT_NE(base, firstOf(KeyOf(-4, 7, 1)));
}

TEST(CritterStream, ItsNumbersSpreadEvenly)
{
	std::array<int, 10> buckets {};
	for (int cell = 0; cell < 1000; ++cell)
	{
		movement::Stream stream(KeyOf(cell, -cell, 0));
		for (int i = 0; i < 10; ++i)
		{
			++buckets.at(static_cast<size_t>(stream.Next01() * 10.0f));
		}
	}
	for (const int count : buckets)
	{
		EXPECT_GT(count, 850);
		EXPECT_LT(count, 1150);
	}
}

// The critters of a cell are the same whatever order the cells came into view in
TEST(CritterStream, CellsMadeInAnyOrderGiveTheSameCritters)
{
	const movement::SwimRoutine swim;
	const auto make = [&swim](const std::vector<std::pair<int32_t, int32_t>>& order) {
		std::map<std::pair<int32_t, int32_t>, std::vector<ecs::components::Fish>> made;
		for (const auto& [x, z] : order)
		{
			for (uint32_t spot = 0; spot < 3; ++spot)
			{
				movement::Stream stream(KeyOf(x, z, spot));
				made[{x, z}].push_back(movement::MakeSwimmer(swim, glm::vec3(x * 10.0f, 0.0f, z * 10.0f), stream));
			}
		}
		return made;
	};
	std::vector<std::pair<int32_t, int32_t>> order;
	for (int32_t x = -5; x <= 5; ++x)
	{
		for (int32_t z = -5; z <= 5; ++z)
		{
			order.emplace_back(x, z);
		}
	}
	const auto forwards = make(order);
	std::ranges::reverse(order);
	std::mt19937 engine(1217);
	std::ranges::shuffle(order, engine);
	const auto shuffled = make(order);
	for (const auto& [cell, swimmers] : forwards)
	{
		const auto& other = shuffled.at(cell);
		for (size_t i = 0; i < swimmers.size(); ++i)
		{
			EXPECT_TRUE(SameBits(swimmers[i].heading, other[i].heading));
			EXPECT_TRUE(SameBits(swimmers[i].speed, other[i].speed));
			EXPECT_TRUE(SameBits(swimmers[i].turnRate, other[i].turnRate));
		}
	}
}

// A swimmer steps exactly as the game's fish do
TEST(CritterMovement, ASwimmersStepIsTheFishsOwnBitForBit)
{
	std::mt19937 engine(42);
	std::uniform_real_distribution<float> place(-30.0f, 30.0f);
	std::uniform_real_distribution<float> unit(0.0f, 1.0f);
	const movement::SwimRoutine routine;
	for (int c = 0; c < 2000; ++c)
	{
		movement::Stream stream(KeyOf(c, 0, 0));
		auto swimmer = movement::MakeSwimmer(routine, glm::vec3(place(engine), 0.0f, place(engine)), stream);
		swimmer.fleeTime = unit(engine) < 0.2f ? unit(engine) * 2.0f : 0.0f;
		auto fish = swimmer;
		const glm::vec3 target(place(engine), 0.0f, place(engine));
		const float seconds = unit(engine) * 0.3f;
		movement::StepSwim(swimmer, target, seconds);
		ecs::StepFish(fish, target, seconds);
		ASSERT_TRUE(SameBits(swimmer.position, fish.position)) << c;
		ASSERT_TRUE(SameBits(swimmer.heading, fish.heading)) << c;
		ASSERT_TRUE(SameBits(swimmer.fleeTime, fish.fleeTime)) << c;
		ASSERT_EQ(swimmer.cell, fish.cell) << c;
	}
}

TEST(CritterMovement, ASwimmerWithNoBobIsDrawnWhereItIsAndOneWithABobRisesAndFalls)
{
	movement::Stream stream(KeyOf(0, 0, 0));
	movement::SwimRoutine routine;
	const auto swimmer = movement::MakeSwimmer(routine, glm::vec3(1.0f, 2.0f, 3.0f), stream);
	EXPECT_TRUE(SameBits(movement::SwimDrawnAt(swimmer, routine, 0.7f), swimmer.position));
	routine.bob = 0.3f;
	routine.bobSeconds = 2.0f;
	EXPECT_NEAR(movement::SwimDrawnAt(swimmer, routine, 0.5f).y, 2.3f, 1e-5f);
	EXPECT_NEAR(movement::SwimDrawnAt(swimmer, routine, 1.5f).y, 1.7f, 1e-5f);
}

// A hoverer's loops are a firefly's own, bit for bit, their size times its loop
TEST(CritterMovement, AHoverersLoopsAreTheFirefliesOwnBitForBit)
{
	std::mt19937 engine(7);
	std::uniform_real_distribution<float> unit(0.0f, 1.0f);
	for (int c = 0; c < 2000; ++c)
	{
		movement::Stream stream(KeyOf(0, c, 0));
		auto hoverer = movement::MakeHoverer(stream);
		hoverer.clock = unit(engine) * 500.0f;
		const float loop = unit(engine) * 2.0f;
		const float amplitude = ecs::fire_flies::DriftAmplitude(ecs::fire_flies::State::FlyingOut, unit(engine));
		const auto own =
		    ecs::fire_flies::DriftOffset(hoverer.clock, hoverer.speedA, hoverer.speedB, hoverer.phases, amplitude * loop);
		ASSERT_TRUE(SameBits(movement::HoverOffset(hoverer, loop, amplitude), own)) << c;
		EXPECT_GE(hoverer.speedA, 0.6f);
		EXPECT_LE(hoverer.speedA, 1.4f);
	}
}

TEST(CritterMovement, AFlightTakesTheFirefliesTimeAndEasesFromItsStartToItsEnd)
{
	const glm::vec3 from(0.0f, 1.0f, 0.0f);
	const glm::vec3 to(9.0f, 1.0f, 12.0f);
	auto flight = movement::MakeFlight(from, to, 2.0f);
	EXPECT_TRUE(SameBits(flight.seconds, ecs::fire_flies::FlightSeconds(15.0f, 2.0f)));
	EXPECT_TRUE(SameBits(movement::FlightAt(flight), from));
	EXPECT_FALSE(movement::StepFlight(flight, flight.seconds * 0.5f));
	const auto half = movement::FlightAt(flight);
	EXPECT_NEAR(glm::distance(half, from), 7.5f, 1e-4f);
	EXPECT_TRUE(movement::StepFlight(flight, flight.seconds));
	EXPECT_NEAR(glm::distance(movement::FlightAt(flight), to), 0.0f, 1e-5f);
}

TEST(CritterMovement, AWalkerPausesWalksWithinItsRangesAndNeverWhereItMayNotGo)
{
	movement::WalkRoutine routine;
	movement::Stream stream(KeyOf(2, 3, 4));
	auto walker = movement::MakeWalker(routine, glm::vec2(0.0f), stream);
	EXPECT_GE(walker.pauseLeft, routine.pauseLeast);
	EXPECT_LE(walker.pauseLeft, routine.pauseMost);
	// nothing moves in no time
	const auto before = walker;
	movement::StepWalk(walker, routine, 0.0f, stream, nullptr);
	EXPECT_EQ(walker.at, before.at);
	EXPECT_EQ(stream.Drawn(), 1u);
	// it may never go to x below 0: it stops there and pauses instead
	const auto allowed = [](glm::vec2 at) { return at.x >= 0.0f; };
	float walked = 0.0f;
	for (int frame = 0; frame < 20000; ++frame)
	{
		const auto at = walker.at;
		movement::StepWalk(walker, routine, 1.0f / 60.0f, stream, allowed);
		ASSERT_GE(walker.at.x, 0.0f) << frame;
		ASSERT_LE(walker.legLeft, routine.legMost) << frame;
		ASSERT_LE(walker.pauseLeft, routine.pauseMost) << frame;
		walked += glm::distance(at, walker.at);
		if (walker.legLeft > 0.0f)
		{
			ASSERT_GE(walker.speed, routine.speedLeast) << frame;
			ASSERT_LE(walker.speed, routine.speedMost) << frame;
		}
	}
	EXPECT_GT(walked, 10.0f);
}

TEST(CritterMovement, ASidewaysWalkerFacesAcrossItsWay)
{
	movement::WalkRoutine routine;
	const movement::Walker walker {.heading = 0.25f};
	EXPECT_FLOAT_EQ(movement::WalkerFacing(walker, routine), 0.25f);
	routine.sideways = true;
	EXPECT_FLOAT_EQ(movement::WalkerFacing(walker, routine), 0.25f + glm::half_pi<float>());
}

// Every routine draws from its own stream: none of the game's streams moves
TEST(CritterMovement, TheGamesRandomStreamsAreNeverDrawn)
{
	const game_random::testing::ScopedState state;
	const auto seeds = game_random::Current();
	const auto crt = game_random::crt::Seed();
	const movement::SwimRoutine swim;
	const movement::WalkRoutine walk;
	for (uint32_t spot = 0; spot < 10000; ++spot)
	{
		movement::Stream stream(KeyOf(static_cast<int32_t>(spot % 97), static_cast<int32_t>(spot / 97), spot));
		auto swimmer = movement::MakeSwimmer(swim, glm::vec3(0.0f), stream);
		auto hoverer = movement::MakeHoverer(stream);
		auto walker = movement::MakeWalker(walk, glm::vec2(0.0f), stream);
		auto flight = movement::MakeFlight(glm::vec3(0.0f), glm::vec3(3.0f, 0.0f, 4.0f), 2.0f);
		for (int frame = 0; frame < 6; ++frame)
		{
			movement::StepSwim(swimmer, glm::vec3(5.0f, 0.0f, 5.0f), 1.0f / 60.0f);
			hoverer.clock += 1.0f / 60.0f;
			static_cast<void>(movement::HoverOffset(hoverer, 1.0f, 1.0f));
			movement::StepFlight(flight, 1.0f / 60.0f);
			movement::StepWalk(walker, walk, 1.0f / 60.0f, stream, nullptr);
		}
	}
	EXPECT_EQ(game_random::Current().synced, seeds.synced);
	EXPECT_EQ(game_random::Current().local, seeds.local);
	EXPECT_EQ(game_random::crt::Seed(), crt);
}
