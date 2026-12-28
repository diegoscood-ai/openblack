/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The inline rounding to the nearest whole number answers as the library's std::lrint, for every kind of float: the
// real library function is the reference, not a model of it.

#include <cmath>
#include <cstdint>

#include <bit>
#include <limits>

#include <gtest/gtest.h>

#include "Common/NearestWhole.h"

namespace
{
int32_t Library(float value)
{
	return static_cast<int32_t>(std::lrint(value));
}
} // namespace

TEST(NearestWhole, AnswersAsTheLibraryAcrossEveryFloat)
{
	// every 211th bit pattern of all 2^32: both signs, every exponent, not-a-numbers and infinities among them
	uint64_t checked = 0;
	for (uint64_t bits = 0; bits <= 0xFFFFFFFFull; bits += 211)
	{
		const auto value = std::bit_cast<float>(static_cast<uint32_t>(bits));
		ASSERT_EQ(openblack::NearestWhole(value), Library(value)) << std::hex << bits;
		++checked;
	}
	EXPECT_GT(checked, 20000000u);
}

TEST(NearestWhole, AnswersAsTheLibraryAtHalvesAndTheRangesEdges)
{
	for (int32_t whole = -70000; whole <= 70000; ++whole)
	{
		for (const float part : {0.0f, 0.25f, 0.5f, 0.75f})
		{
			const float value = static_cast<float>(whole) + part;
			ASSERT_EQ(openblack::NearestWhole(value), Library(value)) << value;
			ASSERT_EQ(openblack::NearestWhole(-value), Library(-value)) << -value;
		}
	}
	for (const float value : {0.0f, -0.0f, 2147483520.0f, -2147483520.0f, 2147483648.0f, -2147483648.0f, 3.0e9f, -3.0e9f,
	                          std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
	                          std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::denorm_min(),
	                          std::nextafter(2147483520.0f, 0.0f), std::nextafter(2147483520.0f, 3.0e9f)})
	{
		EXPECT_EQ(openblack::NearestWhole(value), Library(value)) << value;
	}
}
