/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Common/PowerThrottling.h"

using namespace openblack;

TEST(PowerThrottling, TheReadoutNamesBothAnswers)
{
	static_assert(power_throttling::Describe(true) == "off");
	static_assert(power_throttling::Describe(false) == "not available");
	EXPECT_EQ(power_throttling::Describe(true), "off");
}

TEST(PowerThrottling, AskingAgainGivesTheSameAnswer)
{
	// the setting is the process's own: asking twice changes nothing (where there is none, both answers are false)
	const bool first = power_throttling::KeepFullSpeed();
	EXPECT_EQ(power_throttling::KeepFullSpeed(), first);
#ifndef _WIN32
	EXPECT_FALSE(first);
#endif
}
