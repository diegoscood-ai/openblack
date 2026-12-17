/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cmath>
#include <cstdint>

#if defined(_M_X64) || defined(__SSE__)
#include <xmmintrin.h>
#endif

namespace openblack
{

/// std::lrint's answer for a float, as a whole number of 32 bits: the nearest, halves to even, by the default rounding
/// (nothing in the game changes it). Inline by the processor's own conversion for every value well inside that range,
/// and by the library itself for the rest (not a number, infinite, too big), so every answer is the library's
[[nodiscard]] inline int32_t NearestWhole(float value) noexcept
{
#if defined(_M_X64) || defined(__SSE__)
	constexpr float k_InsideRange = 2147483520.0f; // the largest float below 2^31
	if (std::abs(value) < k_InsideRange)
	{
		return _mm_cvtss_si32(_mm_set_ss(value));
	}
#endif
	return static_cast<int32_t>(std::lrint(value));
}

} // namespace openblack
