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
#include <span>
#include <utility>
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

// Which villager each fearful thing flees from, and in what order the flights go, by the handles alone: the same for any
// order the things and the villagers were found in, the nearest the lowest handle of equals
TEST(AnimalTraits, TheFlightsAreByTheHandlesWhateverOrderTheThingsCameIn)
{
	const auto e = [](uint32_t n) { return static_cast<entt::entity>(n); };
	std::vector<Fearful> fearful {{.thing = e(9), .place = {0.0f, 0.0f}, .distance = 20.0f},
	                              {.thing = e(2), .place = {100.0f, 0.0f}, .distance = 20.0f},
	                              {.thing = e(5), .place = {500.0f, 0.0f}, .distance = 20.0f}};
	// two villagers as near the first thing (10 m each way), one near the second, none near the third
	std::vector<Standing> villagers {{.villager = e(14), .place = {10.0f, 0.0f}},
	                                 {.villager = e(11), .place = {-10.0f, 0.0f}},
	                                 {.villager = e(30), .place = {105.0f, 0.0f}}};
	const auto pairs = FleePairs(fearful, villagers);
	std::ranges::reverse(fearful);
	std::ranges::reverse(villagers);
	EXPECT_EQ(FleePairs(fearful, villagers), pairs);
	using Pair = std::pair<entt::entity, entt::entity>;
	EXPECT_EQ(pairs, (std::vector<Pair> {{e(2), e(30)}, {e(9), e(11)}}));
	EXPECT_TRUE(FleePairs({}, villagers).empty());
	EXPECT_TRUE(FleePairs(fearful, {}).empty());
}

// A game saved and loaded hands the things new handles in its own order, their creation indices kept: the flights are
// the same, thing for thing, as the game played on
TEST(AnimalTraits, TheFlightsAreTheSameAfterALoadThatGaveTheThingsOtherHandles)
{
	const auto e = [](uint32_t n) { return static_cast<entt::entity>(n); };
	// played on: things 1 and 2 (created 10 and 20), villagers 3 and 4 (created 30 and 40), equally near each thing
	const std::vector<Fearful> played {{.thing = e(1), .created = 10, .place = {0.0f, 0.0f}, .distance = 20.0f},
	                                   {.thing = e(2), .created = 20, .place = {0.0f, 1.0f}, .distance = 20.0f}};
	const std::vector<Standing> playedVillagers {{.villager = e(3), .created = 30, .place = {5.0f, 0.5f}},
	                                             {.villager = e(4), .created = 40, .place = {-5.0f, 0.5f}}};
	// loaded: the same things, handed out the other way round
	const std::vector<Fearful> loaded {{.thing = e(8), .created = 10, .place = {0.0f, 0.0f}, .distance = 20.0f},
	                                   {.thing = e(7), .created = 20, .place = {0.0f, 1.0f}, .distance = 20.0f}};
	const std::vector<Standing> loadedVillagers {{.villager = e(6), .created = 30, .place = {5.0f, 0.5f}},
	                                             {.villager = e(5), .created = 40, .place = {-5.0f, 0.5f}}};
	const auto createdOf = [](const auto& pairs, std::span<const Fearful> things, std::span<const Standing> people) {
		std::vector<std::pair<int64_t, int64_t>> created;
		for (const auto& [thing, villager] : pairs)
		{
			created.emplace_back(std::ranges::find(things, thing, &Fearful::thing)->created,
			                     std::ranges::find(people, villager, &Standing::villager)->created);
		}
		return created;
	};
	const auto before = createdOf(FleePairs(played, playedVillagers), played, playedVillagers);
	const auto after = createdOf(FleePairs(loaded, loadedVillagers), loaded, loadedVillagers);
	EXPECT_EQ(before, after);
	// the first created of the equally near villagers
	EXPECT_EQ(before, (std::vector<std::pair<int64_t, int64_t>> {{10, 30}, {20, 30}}));
}
