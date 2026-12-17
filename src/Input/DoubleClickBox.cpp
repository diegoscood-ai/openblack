/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "DoubleClickBox.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace openblack::input::double_click
{

Box SystemBox()
{
#ifdef _WIN32
	return {.width = GetSystemMetrics(SM_CXDOUBLECLK), .height = GetSystemMetrics(SM_CYDOUBLECLK)};
#else
	return {};
#endif
}

} // namespace openblack::input::double_click
