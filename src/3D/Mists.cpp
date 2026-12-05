/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Mists.h"

#include <cmath>

#include "Common/ModelInverseSquareRoot.h"

using namespace openblack;

float mists::EdgeOnSize(float size, float edgeShrink, const glm::vec3& toMist)
{
	// The engine's inverse square root of the squared length. Of a zero length it gives a large number, so the up part
	// is zero and the mist is at its level size.
	const float lengthSquared = ((toMist.x * toMist.x) + (toMist.y * toMist.y)) + (toMist.z * toMist.z);
	const float up = std::abs(toMist.y * game_math::ModelInverseSquareRoot(lengthSquared));
	return size / (((edgeShrink - 1.0f) * (1.0f - up)) + 1.0f);
}

void mists::Advance(int& counter, uint32_t milliseconds) noexcept
{
	// The product in float, as the game multiplies, then its whole part
	counter += static_cast<int>(static_cast<float>(milliseconds) * k_Rate);
	// Only once it passes the end
	if (counter > k_CounterWrap)
	{
		counter %= k_CounterWrap;
	}
}
