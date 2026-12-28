/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <span>

/// (openblack engine) The text window the game writes its output to. A player's game is a window program and opens none:
/// its log goes to its file. A run given output to write to (a pipe or a file, as every run of the checks is) writes
/// there as it always has; a run in debug mode, or asked for its help, with none gets a console
namespace openblack::console
{

/// Whether the command line asks for debug mode (--debug) or the options' help (--help, -h)
[[nodiscard]] bool WantsConsole(std::span<char* const> arguments) noexcept;

/// Whether the game opens a console of its own: only when it was given no output and the command line wants one
[[nodiscard]] constexpr bool NeedsOwn(bool hasOutput, bool wantsConsole) noexcept
{
	return !hasOutput && wantsConsole;
}

/// Once at start-up, before anything is written: when the game was given no output and the command line wants a
/// console, it takes the console of the program that started it, or a new one, and writes its output and errors there
void Prepare(std::span<char* const> arguments) noexcept;

} // namespace openblack::console
