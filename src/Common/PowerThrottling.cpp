/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PowerThrottling.h"

#ifdef _WIN32
// clang-format off
// can't sort these includes
#include <windows.h>
#include <processthreadsapi.h>
// clang-format on
#endif

namespace openblack::power_throttling
{

bool KeepFullSpeed() noexcept
{
#ifdef _WIN32
	// each bit in the control mask with its bit clear in the state mask: that throttling never applies
	PROCESS_POWER_THROTTLING_STATE state {};
	state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
	state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
	state.StateMask = 0;
	return SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state)) != FALSE;
#else
	return false;
#endif
}

} // namespace openblack::power_throttling
