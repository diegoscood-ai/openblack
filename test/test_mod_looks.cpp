/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>

#include <gtest/gtest.h>

#include "ModLooks.h"

using namespace openblack::mod_looks;

TEST(ModLooks, ABuildingsRollIsItsPlacesAlwaysTheSame)
{
	const glm::vec2 place(1687.25f, 2489.5f);
	EXPECT_EQ(RollOf(place), RollOf(place));
	EXPECT_LT(RollOf(place), 100U);
	// the rolls of many places spread over the hundred
	std::array<int, 4> quarters {};
	for (int x = 0; x < 40; ++x)
	{
		for (int z = 0; z < 40; ++z)
		{
			++quarters.at(RollOf({static_cast<float>(x) * 10.0f, static_cast<float>(z) * 10.0f}) / 25U);
		}
	}
	for (const auto quarter : quarters)
	{
		EXPECT_GT(quarter, 300);
	}
}

TEST(ModLooks, EachLookTakesItsShareOfTheBuildingsTheRestKeepingTheBase)
{
	const std::array<uint8_t, 2> shares {30, 20};
	std::array<int, 3> taken {};
	for (int x = 0; x < 50; ++x)
	{
		for (int z = 0; z < 40; ++z)
		{
			const glm::vec2 place(static_cast<float>(x) * 7.5f, static_cast<float>(z) * 11.0f);
			const auto look = Chosen(shares, place);
			++taken.at(look.has_value() ? *look : 2);
			// the first look below 30, the second from 30 to 50, the base after
			const auto roll = RollOf(place);
			EXPECT_EQ(look, roll < 30 ? std::optional<size_t>(0) : roll < 50 ? std::optional<size_t>(1) : std::nullopt);
		}
	}
	// about 30, 20 and 50 in the hundred of 2000 buildings
	EXPECT_NEAR(taken[0], 600, 120);
	EXPECT_NEAR(taken[1], 400, 100);
	EXPECT_NEAR(taken[2], 1000, 150);
	EXPECT_FALSE(Chosen({}, {1.0f, 2.0f}).has_value());
}
