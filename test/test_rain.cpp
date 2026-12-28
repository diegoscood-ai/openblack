/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <algorithm>
#include <array>
#include <limits>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/BlocksInReach.h"
#include "3D/LandBlock.h"
#include "3D/LandIslandInterface.h"
#include "3D/Rain.h"
#include "Graphics/Mesh.h"

using namespace openblack;

namespace
{
/// Hands out its numbers in turn and keeps the ranges it was asked for
struct FakeRandom
{
	std::vector<float> values;
	std::vector<std::pair<float, float>> asked;
	size_t next {0};

	rain::Random Get()
	{
		return [this](float a, float b) {
			asked.emplace_back(a, b);
			return values.at(next++ % values.size());
		};
	}
};
} // namespace

TEST(Rain, PlacedInTheGamesOrder)
{
	FakeRandom random {.values = {10.0f, -20.0f, 3.0f, -4.0f, 0.25f, 0.15f, 0.5f}};
	const auto streak = rain::Place(random.Get());
	EXPECT_FLOAT_EQ(streak.x, 5.0f);
	EXPECT_FLOAT_EQ(streak.z, -10.0f);
	EXPECT_FLOAT_EQ(streak.dx, 3.0f);
	EXPECT_FLOAT_EQ(streak.dz, -4.0f);
	EXPECT_FLOAT_EQ(streak.scroll, 0.25f);
	EXPECT_FLOAT_EQ(streak.speed, 0.15f);
	EXPECT_FLOAT_EQ(streak.phase, 0.5f);
	ASSERT_EQ(random.asked.size(), 7u);
	EXPECT_EQ(random.asked[0], std::make_pair(-160.0f, 160.0f));
	EXPECT_EQ(random.asked[2], std::make_pair(-15.0f, 15.0f));
	EXPECT_EQ(random.asked[5], std::make_pair(0.1f, 0.2f));
}

TEST(Rain, StepsAndStartsAgain)
{
	FakeRandom random {.values = {1.0f, 2.0f, 30.0f, 40.0f}};
	std::array<rain::Streak, 2> streaks {};
	streaks[0] = {.phase = 0.5f, .x = 7.0f, .scroll = 0.9f, .speed = 0.2f};
	streaks[1] = {.phase = 0.9f, .x = 7.0f, .scroll = 0.1f, .speed = 0.1f};
	rain::Step(streaks, 0.1f, 10.0f, random.Get());
	// 0.9 + 10 x 0.2 x 0.1 wraps to 0.1; its life moves on by 0.24
	EXPECT_NEAR(streaks[0].scroll, 0.1f, 1e-5f);
	EXPECT_NEAR(streaks[0].phase, 0.74f, 1e-5f);
	EXPECT_FLOAT_EQ(streaks[0].x, 7.0f);
	// The second's life ends: it starts again with a new slant and place
	EXPECT_NEAR(streaks[1].phase, 0.14f, 1e-5f);
	EXPECT_FLOAT_EQ(streaks[1].dx, 1.0f);
	EXPECT_FLOAT_EQ(streaks[1].dz, 2.0f);
	EXPECT_FLOAT_EQ(streaks[1].x, 15.0f);
	EXPECT_FLOAT_EQ(streaks[1].z, 20.0f);
	EXPECT_EQ(random.asked.size(), 4u);
}

TEST(Rain, FollowsTheNearestStorm)
{
	const auto step = rain::Follow({}, rain::Fall {.height = 500.0f, .speed = 2.0f});
	EXPECT_FLOAT_EQ(step.height, 160.0f + (340.0f * 0.3f));
	EXPECT_FLOAT_EQ(step.speed, 1.3f);
	// Back towards the calm air without one, within bounds
	EXPECT_EQ(rain::Follow({.height = 10.0f, .speed = 0.0f}, std::nullopt), (rain::Fall {.height = 55.0f, .speed = 0.3f}));
	EXPECT_EQ(rain::Follow({.height = 10.0f, .speed = 0.0f}, rain::Fall {.height = 0.0f, .speed = 0.0f}),
	          (rain::Fall {.height = 40.0f, .speed = 0.3f}));
	EXPECT_EQ(rain::Follow({.height = 2000.0f, .speed = 20.0f}, rain::Fall {.height = 2000.0f, .speed = 20.0f}),
	          (rain::Fall {.height = 640.0f, .speed = 5.0f}));
}

TEST(Rain, StreaksFadeInAndOut)
{
	EXPECT_FLOAT_EQ(rain::PhaseFade(0.025f), 0.5f);
	EXPECT_FLOAT_EQ(rain::PhaseFade(0.5f), 1.0f);
	EXPECT_NEAR(rain::PhaseFade(0.975f), 0.5f, 1e-5f);
	const auto ends = rain::Ends({.x = 1.0f, .z = 2.0f, .dx = 3.0f, .dz = -4.0f}, 160.0f);
	EXPECT_EQ(ends[0], glm::vec3(1.0f, -50.0f, 2.0f));
	EXPECT_EQ(ends[1], glm::vec3(4.0f, 160.0f, -2.0f));
}

TEST(Rain, NoFrameInsideTheTempleTakesTheRain)
{
	// Inside the temple the game draws the temple alone: its atmosphere update runs, but the rain is not drawn, so its
	// streaks do not move on. Outside, a frame that draws the world's things takes the tiles
	EXPECT_TRUE(rain::FrameTakesTiles(true, false));
	EXPECT_FALSE(rain::FrameTakesTiles(true, true));
	EXPECT_FALSE(rain::FrameTakesTiles(false, false));
	EXPECT_FALSE(rain::FrameTakesTiles(false, true));
}

TEST(Rain, StrengthIsEightyEightOfAHundredInWholeSteps)
{
	EXPECT_EQ(rain::Strength(6), 5);
	EXPECT_EQ(rain::Strength(50), 44);
	EXPECT_EQ(rain::Strength(52), 45);
	EXPECT_EQ(rain::Strength(100), 88);
	EXPECT_EQ(rain::Strength(127), 111);
}

// A block's rain is read at four points, 40 either side of its centre in x and in z, in the game's order
TEST(Rain, ABlocksRainIsReadAtFourPointsAroundItsCentre)
{
	const auto points = rain::SamplePoints({2000.0f, 2800.0f});
	EXPECT_EQ(points.at(0), glm::vec2(1960.0f, 2760.0f));
	EXPECT_EQ(points.at(1), glm::vec2(1960.0f, 2840.0f));
	EXPECT_EQ(points.at(2), glm::vec2(2040.0f, 2760.0f));
	EXPECT_EQ(points.at(3), glm::vec2(2040.0f, 2840.0f));
}

TEST(Rain, OnlyStrongRainSplashes)
{
	EXPECT_FALSE(rain::SplashAlpha(0).has_value());
	EXPECT_FALSE(rain::SplashAlpha(44).has_value());
	// 255 for each 88 of strength, in whole steps, at most 255
	EXPECT_EQ(rain::SplashAlpha(45), 130);
	EXPECT_EQ(rain::SplashAlpha(87), 252);
	EXPECT_EQ(rain::SplashAlpha(88), 255);
	EXPECT_EQ(rain::SplashAlpha(255), 255);
}

TEST(Rain, SplashFallsOnItsBlockInTheGamesOrder)
{
	FakeRandom random {.values = {10.0f, 150.0f, 0.25f}};
	std::vector<glm::vec2> askedHeights;
	const rain::HeightAt heightAt = [&askedHeights](glm::vec2 at) {
		askedHeights.push_back(at);
		return 3.5f;
	};
	const auto ring = rain::Splash({1040.0f, 2000.0f}, 0x82C0C0C0u, random.Get(), heightAt);
	// z first, then x, each anywhere on the 160 wide block about its centre, then the size
	ASSERT_EQ(random.asked.size(), 3u);
	EXPECT_EQ(random.asked[0], std::make_pair(0.0f, 160.0f));
	EXPECT_EQ(random.asked[1], std::make_pair(0.0f, 160.0f));
	EXPECT_EQ(random.asked[2], std::make_pair(0.0f, 0.3f));
	EXPECT_FLOAT_EQ(ring.position.z, 1930.0f);
	EXPECT_FLOAT_EQ(ring.position.x, 1110.0f);
	ASSERT_EQ(askedHeights.size(), 1u);
	EXPECT_EQ(askedHeights[0], glm::vec2(1110.0f, 1930.0f));
	// one unit above the ground, on land or sea alike
	EXPECT_FLOAT_EQ(ring.position.y, 4.5f);
	EXPECT_FLOAT_EQ(ring.growth, 0.75f);
	EXPECT_EQ(ring.age, 0u);
	EXPECT_FLOAT_EQ(ring.angle, 0.0f);
	EXPECT_FLOAT_EQ(ring.aspect, 1.0f);
	EXPECT_FLOAT_EQ(ring.rate, 1.0f);
	EXPECT_EQ(ring.cell, 0x30);
	EXPECT_EQ(ring.argb, 0x82C0C0C0u);
	EXPECT_FALSE(ring.seaLight);
}

TEST(Rain, StreaksShowByTheStrengthNotTheMostRain)
{
	// 6 % of rain is a block's least that is looked at, but its strength of 5 shows no streaks
	EXPECT_FALSE(rain::ShowsStreaks(rain::Strength(6)));
	EXPECT_TRUE(rain::ShowsStreaks(rain::Strength(7)));
	EXPECT_FALSE(rain::ShowsStreaks(5));
	EXPECT_TRUE(rain::ShowsStreaks(6));
}

TEST(Rain, AQueuedBlockCountsWhateverItShows)
{
	// 6 % of rain is queued, and counts the rain as drawn, though its strength of 5 shows no streaks and is far too
	// little to splash
	EXPECT_FALSE(rain::Queued(5));
	EXPECT_TRUE(rain::Queued(6));
	EXPECT_FALSE(rain::ShowsStreaks(rain::Strength(6)));
	EXPECT_FALSE(rain::SplashAlpha(rain::Strength(6)).has_value());
}

TEST(BlocksInReach, TheBlocksNearAPointAreTheFullWalksInItsOrder)
{
	// a 64 x 64 block land, its blocks in a shuffled order with one filed twice: the blocks near the camera, looked up in
	// the grid and kept by the same distance test, are those a walk over every block keeps, in the same order
	constexpr int k_Side = 64;
	// the reaches looked up: under a block, a block, the rain's and the snow's (400 + 160, the largest they use), and
	// far bigger than any, so "one square more each side" holds whatever the reach
	constexpr std::array k_Reaches {80.0f, 160.0f, 400.0f + 160.0f, 1000.0f, 3000.0f};
	std::vector<glm::vec2> positions;
	for (int x = 0; x < k_Side; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			positions.emplace_back(static_cast<float>(x) * 160.0f, static_cast<float>(z) * 160.0f);
		}
	}
	std::mt19937 random(20261219u);
	std::ranges::shuffle(positions, random);
	positions.push_back(positions[17]);
	openblack::blocks_in_reach::Grid grid;
	grid.Build(positions);
	const auto kept = [&positions](glm::vec2 eye, float reach, auto&& indices) {
		std::vector<size_t> out;
		for (const size_t i : indices)
		{
			const glm::vec2 centre = positions[i] + glm::vec2(80.0f);
			if (reach > std::hypot(centre.x - eye.x, centre.y - eye.y))
			{
				out.push_back(i);
			}
		}
		return out;
	};
	std::vector<size_t> every(positions.size());
	for (size_t i = 0; i < every.size(); ++i)
	{
		every[i] = i;
	}
	constexpr float k_End = k_Side * 160.0f;
	std::vector<glm::vec2> eyes {{0.0f, 0.0f},
	                             {k_End, 0.0f},
	                             {0.0f, k_End},
	                             {k_End, k_End},
	                             {k_End / 2, 0.0f},
	                             {0.0f, k_End / 2},
	                             {k_End, k_End / 2},
	                             {k_End / 2, k_End},
	                             {k_End / 2, k_End / 2},
	                             {-700.0f, -700.0f},
	                             {k_End + 900.0f, 40.0f},
	                             {80.0f, 80.0f},
	                             {559.99f, 80.0f},
	                             {160.0f * 7 + 0.001f, 160.0f * 9 - 0.001f}};
	for (int i = 0; i < 200; ++i)
	{
		eyes.emplace_back(std::uniform_real_distribution<float>(-1000.0f, k_End + 1000.0f)(random),
		                  std::uniform_real_distribution<float>(-1000.0f, k_End + 1000.0f)(random));
	}
	std::vector<size_t> near;
	for (const float reach : k_Reaches)
	{
		for (const auto& eye : eyes)
		{
			grid.Candidates(eye, reach, near);
			EXPECT_TRUE(std::ranges::is_sorted(near));
			EXPECT_EQ(kept(eye, reach, near), kept(eye, reach, every))
			    << "camera at " << eye.x << ", " << eye.y << ", reach " << reach;
		}
	}
	// a camera that is not a number, or is infinitely far, takes every block, as the walk does (and keeps none of them)
	for (const float odd : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
	                        -std::numeric_limits<float>::infinity()})
	{
		grid.Candidates({odd, 0.0f}, k_Reaches[2], near);
		EXPECT_EQ(near, every) << "camera at " << odd;
		EXPECT_EQ(kept({odd, 0.0f}, k_Reaches[2], near), kept({odd, 0.0f}, k_Reaches[2], every));
	}
	// a block whose position is not a number is filed and dropped by the distance test, as the walk drops it
	auto withOdd = positions;
	withOdd.emplace_back(std::numeric_limits<float>::quiet_NaN(), 0.0f);
	openblack::blocks_in_reach::Grid oddGrid;
	oddGrid.Build(withOdd);
	oddGrid.Candidates({80.0f, 80.0f}, k_Reaches[2], near);
	EXPECT_TRUE(std::ranges::is_sorted(near));
}

namespace
{
/// A land of `count` empty blocks, with the interface's own BlocksNear
class BlocksOnlyIsland final: public openblack::LandIslandInterface
{
public:
	explicit BlocksOnlyIsland(size_t count)
	    : _blocks(count)
	{
	}
	[[nodiscard]] float GetHeightAt(glm::vec2) const final { return 0.0f; }
	[[nodiscard]] float GetUnflattenedHeightAt(glm::vec2) const final { return 0.0f; }
	[[nodiscard]] glm::vec3 GetNormalAt(glm::vec2) const final { return {0.0f, 1.0f, 0.0f}; }
	[[nodiscard]] const openblack::lnd::LNDCell& GetCell(const glm::u16vec2&) const final { return _cell; }
	void DumpTextures() const final {}
	void DumpMaps() const final {}
	[[nodiscard]] std::vector<openblack::LandBlock>& GetBlocks() final { return _blocks; }
	[[nodiscard]] const std::vector<openblack::LandBlock>& GetBlocks() const final { return _blocks; }
	[[nodiscard]] const std::vector<openblack::lnd::LNDCountry>& GetCountries() const final { return _countries; }
	[[nodiscard]] const openblack::graphics::Texture2D& GetAlbedoArray() const final { throw std::logic_error("none"); }
	[[nodiscard]] const openblack::graphics::Texture2D& GetBump() const final { throw std::logic_error("none"); }
	[[nodiscard]] const openblack::graphics::Texture2D& GetSmallBump() const final { throw std::logic_error("none"); }
	[[nodiscard]] const openblack::graphics::Texture2D& GetHeightMap() const final { throw std::logic_error("none"); }
	[[nodiscard]] const openblack::graphics::Texture2D& GetCellMap() const final { throw std::logic_error("none"); }
	[[nodiscard]] openblack::U16Extent2 GetIndexExtent() const final { return {}; }
	[[nodiscard]] openblack::Extent2 GetExtent() const final { return {}; }
	uint8_t GetNoise(glm::u8vec2) final { return 0; }

private:
	std::vector<openblack::LandBlock> _blocks;
	openblack::lnd::LNDCell _cell {};
	std::vector<openblack::lnd::LNDCountry> _countries;
};
} // namespace

TEST(BlocksInReach, ALandWithoutTheGridGivesEveryBlock)
{
	// the interface's own BlocksNear (a land that files no grid, the tests' fakes): every block, in order
	const BlocksOnlyIsland island(7);
	std::vector<size_t> near {42};
	island.BlocksNear({0.0f, 0.0f}, 560.0f, near);
	EXPECT_EQ(near, (std::vector<size_t> {0, 1, 2, 3, 4, 5, 6}));
}
