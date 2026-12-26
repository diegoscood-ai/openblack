/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A player's game opens no console; a run given output keeps writing there; debug mode and the help get one when they
// have none. docs/wiki/engine/loop.md#the-programs-window-and-console

#include <array>

#include <gtest/gtest.h>

#include "Common/Console.h"

using namespace openblack;

TEST(Console, DebugModeAndTheHelpWantOneAndAPlayersGameDoesNot)
{
	std::array<char, 16> program {"openblack.exe"};
	std::array<char, 16> debug {"--debug"};
	std::array<char, 16> help {"--help"};
	std::array<char, 16> shortHelp {"-h"};
	std::array<char, 16> land {"-g"};
	const std::array<char*, 2> player {program.data(), land.data()};
	const std::array<char*, 3> debugRun {program.data(), land.data(), debug.data()};
	const std::array<char*, 2> helpRun {program.data(), help.data()};
	const std::array<char*, 2> shortHelpRun {program.data(), shortHelp.data()};
	EXPECT_FALSE(console::WantsConsole(player));
	EXPECT_TRUE(console::WantsConsole(debugRun));
	EXPECT_TRUE(console::WantsConsole(helpRun));
	EXPECT_TRUE(console::WantsConsole(shortHelpRun));
}

TEST(Console, OutputTheGameWasGivenIsKeptAndOnlyARunWithNoneOpensItsOwn)
{
	// a run of the checks, piped or written to a file, keeps its output in debug mode as without it
	EXPECT_FALSE(console::NeedsOwn(true, true));
	EXPECT_FALSE(console::NeedsOwn(true, false));
	// a double-clicked game in debug mode gets a console; a player's gets none
	EXPECT_TRUE(console::NeedsOwn(false, true));
	EXPECT_FALSE(console::NeedsOwn(false, false));
}
