/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// debug_env::Variable: an environment variable read once, when it is made, and kept as a copy.

#include <cstdlib>

#include <string>

#include <gtest/gtest.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"

namespace
{
constexpr const char* k_Name = "OPENBLACK_TEST_DEBUG_ENV_VARIABLE";

void Set(const char* value)
{
#if defined(_WIN32)
	_putenv_s(k_Name, value);
#else
	if (*value == '\0')
	{
		unsetenv(k_Name);
	}
	else
	{
		setenv(k_Name, value, 1);
	}
#endif
}
} // namespace

TEST(DebugEnvVariable, ReadsTheValueOnceAndKeepsACopy)
{
	Set("12,34");
	const openblack::debug_env::Variable variable(k_Name);
	ASSERT_NE(variable.Get(), nullptr);
	EXPECT_EQ(std::string(variable.Get()), "12,34");
	// a later change of the environment does not reach it
	Set("56");
	EXPECT_EQ(std::string(variable.Get()), "12,34");
	Set(""); // unset
	EXPECT_EQ(std::string(variable.Get()), "12,34");
}

TEST(DebugEnvVariable, AnUnsetVariableIsNull)
{
	Set(""); // unset
	ASSERT_EQ(std::getenv(k_Name), nullptr);
	const openblack::debug_env::Variable variable(k_Name);
	EXPECT_EQ(variable.Get(), nullptr);
}

TEST(TraceLogs, ATraceSwitchedOnLogsOnlyWhenItsLoggerExists)
{
	// a trace on with no logger logs nothing: the trace sites write through the logger, which is null without it
	constexpr const char* k_Logger = "test_trace_logs";
	spdlog::drop(k_Logger);
	EXPECT_FALSE(openblack::debug_env::TraceLogs(true, k_Logger));
	EXPECT_FALSE(openblack::debug_env::TraceLogs(false, k_Logger));
	const auto logger = spdlog::create<spdlog::sinks::null_sink_mt>(k_Logger);
	EXPECT_TRUE(openblack::debug_env::TraceLogs(true, k_Logger));
	EXPECT_FALSE(openblack::debug_env::TraceLogs(false, k_Logger));
	spdlog::drop(k_Logger);
}

TEST(SweepTrace, TheLineGivesTheFrameTheCursorAndTheObjectUnderTheHand)
{
	// the line a pointer sweep is read back from: the input frame, the cursor's pixel and the object id
	EXPECT_EQ(openblack::debug_env::SweepLine(1600, 510, 400, 2888), "Sweep: frame 1600 cursor (510, 400) under 2888");
	// nothing under the hand is the null entity's id, as the hand's tooltips log it
	EXPECT_EQ(openblack::debug_env::SweepLine(0, -3, 0, 4294967295u), "Sweep: frame 0 cursor (-3, 0) under 4294967295");
}
