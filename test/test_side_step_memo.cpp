/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The route plans' circles of a thing step along its angle by the FPU's own sine and cosine; kept by the angle's bits
// they are the same bits as worked out afresh, for repeated angles, angles sharing a slot, and angles that are not
// numbers.

#include <cstdint>

#include <bit>
#include <limits>
#include <numbers>
#include <random>
#include <vector>

#include <gtest/gtest.h>

#include "Common/X87Precision.h"
#include "ECS/RoutePlanWorld.h"
#include "ECS/SideStepMemo.h"

using openblack::ecs::route_plan_world::SideStepMemo;
namespace x87 = openblack::game_math::x87;
namespace route_plan_world = openblack::ecs::route_plan_world;

namespace
{
bool SameBits(const x87::Extended& a, const x87::Extended& b)
{
	return std::bit_cast<uint64_t>(a.high) == std::bit_cast<uint64_t>(b.high) &&
	       std::bit_cast<uint64_t>(a.low) == std::bit_cast<uint64_t>(b.low);
}
} // namespace

TEST(SideStepMemo, EveryAngleKeptIsItsSineAndCosineWorkedOutAfresh)
{
	SideStepMemo memo;
	std::mt19937 random(1217);
	std::uniform_real_distribution<float> turn(-8.0f, 8.0f);
	std::vector<float> angles;
	for (int i = 0; i < 3000; ++i)
	{
		angles.push_back(turn(random));
	}
	// the same angles again, many sharing a slot with others: a slot taken over gives the new angle's pair
	for (int round = 0; round < 3; ++round)
	{
		for (const float angle : angles)
		{
			const auto& kept = memo.Of(angle);
			const auto fresh = x87::SinCos(static_cast<double>(angle));
			ASSERT_TRUE(SameBits(kept.sin, fresh.sin)) << angle;
			ASSERT_TRUE(SameBits(kept.cos, fresh.cos)) << angle;
		}
	}
	for (const float odd : {0.0f, -0.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
	                        std::numbers::pi_v<float> * 0.5f, 1.0e20f})
	{
		const auto& kept = memo.Of(odd);
		const auto fresh = x87::SinCos(static_cast<double>(odd));
		EXPECT_TRUE(SameBits(kept.sin, fresh.sin)) << odd;
		EXPECT_TRUE(SameBits(kept.cos, fresh.cos)) << odd;
	}
}

TEST(SideStepMemo, ASideStepWithTheMemoIsTheSideStepWithout)
{
	SideStepMemo memo;
	std::mt19937 random(7);
	std::uniform_real_distribution<float> turn(-7.0f, 7.0f);
	std::uniform_real_distribution<float> length(0.01f, 40.0f);
	for (int i = 0; i < 20000; ++i)
	{
		// a few angles over and over, as the land's things keep theirs
		const float angle = i % 3 == 0 ? turn(random) : static_cast<float>(i % 17) * 0.37f;
		const float step = length(random);
		const auto with = route_plan_world::SideStep(angle, step, memo);
		const auto without = route_plan_world::SideStep(angle, step);
		ASSERT_EQ(std::bit_cast<uint32_t>(with.x), std::bit_cast<uint32_t>(without.x)) << angle << " " << step;
		ASSERT_EQ(std::bit_cast<uint32_t>(with.z), std::bit_cast<uint32_t>(without.z)) << angle << " " << step;
	}
}
