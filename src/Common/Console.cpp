/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Console.h"

#include <cstdio>

#include <string_view>

#ifdef _WIN32
#include <windows.h>
#endif

namespace openblack::console
{

bool WantsConsole(std::span<char* const> arguments) noexcept
{
	for (const auto* argument : arguments)
	{
		if (argument == nullptr)
		{
			continue;
		}
		const std::string_view text(argument);
		if (text == "--debug" || text == "--help" || text == "-h")
		{
			return true;
		}
	}
	return false;
}

void Prepare(std::span<char* const> arguments) noexcept
{
#ifdef _WIN32
	// a handle the game was started with: a pipe, a file or a console
	const auto given = [](DWORD which) {
		const HANDLE handle = GetStdHandle(which);
		return handle != nullptr && handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_UNKNOWN;
	};
	const bool hasOutput = given(STD_OUTPUT_HANDLE) || given(STD_ERROR_HANDLE);
	if (!NeedsOwn(hasOutput, WantsConsole(arguments)))
	{
		return;
	}
	if (AttachConsole(ATTACH_PARENT_PROCESS) == 0 && AllocConsole() == 0)
	{
		return;
	}
	FILE* stream = nullptr;
	static_cast<void>(freopen_s(&stream, "CONOUT$", "w", stdout));
	static_cast<void>(freopen_s(&stream, "CONOUT$", "w", stderr));
	static_cast<void>(freopen_s(&stream, "CONIN$", "r", stdin));
#else
	static_cast<void>(arguments);
#endif
}

} // namespace openblack::console
