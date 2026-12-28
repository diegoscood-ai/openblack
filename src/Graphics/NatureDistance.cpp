/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "NatureDistance.h"

#include <algorithm>

namespace openblack::graphics::nature_distance
{
namespace
{
/// The smooth step from 0 at `from` to 1 at `to`, eased at both ends; a step at `from` when the two meet
float SmoothStep(float from, float to, float x) noexcept
{
	if (!(to > from))
	{
		return x < from ? 0.0f : 1.0f;
	}
	const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
	return t * t * (3.0f - (2.0f * t));
}
} // namespace

float Share(float along, float drawDistance) noexcept
{
	return 1.0f - SmoothStep(k_FullShare * drawDistance, drawDistance, along);
}

float DrawnScale(float pick, float share) noexcept
{
	return SmoothStep(pick, pick + k_GrowBand, share);
}

} // namespace openblack::graphics::nature_distance
