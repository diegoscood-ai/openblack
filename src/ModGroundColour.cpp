/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGroundColour.h"

#include <cmath>

#include <algorithm>
#include <array>

using namespace openblack;
using namespace openblack::mod_ground_colour;

mod_ground_colour::ColourClass mod_ground_colour::ClassOf(float red, float green, float blue)
{
	// hue (degrees), saturation and value as the usual hexcone takes them: a grey has no hue (0)
	const float most = std::max({red, green, blue});
	const float least = std::min({red, green, blue});
	const float value = most;
	const float saturation = most > 0.0f ? (most - least) / most : 0.0f;
	float hue = 0.0f;
	if (most > least)
	{
		const float span = most - least;
		if (most == red)
		{
			hue = 60.0f * std::fmod(((green - blue) / span) + 6.0f, 6.0f);
		}
		else if (most == green)
		{
			hue = 60.0f * (((blue - red) / span) + 2.0f);
		}
		else
		{
			hue = 60.0f * (((red - green) / span) + 4.0f);
		}
	}
	if (hue >= k_GreenHueLeast && hue <= k_GreenHueMost && saturation >= k_GreenSaturationLeast && value >= k_GreenValueLeast)
	{
		return ColourClass::Green;
	}
	if (saturation < k_GreySaturationBelow)
	{
		return value >= k_PaleValueLeast ? ColourClass::Pale : ColourClass::Grey;
	}
	if (hue >= k_SandyHueLeast && hue <= k_SandyHueMost && value >= k_SandyValueLeast)
	{
		return ColourClass::Sandy;
	}
	return ColourClass::Brown;
}

mod_ground_colour::ColourShares mod_ground_colour::SharesOf(std::span<const uint8_t> rgba, uint32_t width, uint32_t height)
{
	if (width == 0 || height == 0 || rgba.size() < static_cast<size_t>(width) * height * 4)
	{
		return {.brown = 1.0f};
	}
	const uint32_t blockX = std::max(1U, width / k_CountedSide);
	const uint32_t blockZ = std::max(1U, height / k_CountedSide);
	ColourShares shares;
	float counted = 0.0f;
	for (uint32_t by = 0; by + blockZ <= height; by += blockZ)
	{
		for (uint32_t bx = 0; bx + blockX <= width; bx += blockX)
		{
			// the block's mean, rounded to a byte as a box resize keeps it
			std::array<float, 3> sum {};
			for (uint32_t y = by; y < by + blockZ; ++y)
			{
				for (uint32_t x = bx; x < bx + blockX; ++x)
				{
					const size_t at = ((static_cast<size_t>(y) * width) + x) * 4;
					sum[0] += rgba[at + 0];
					sum[1] += rgba[at + 1];
					sum[2] += rgba[at + 2];
				}
			}
			const float texels = static_cast<float>(blockX * blockZ);
			const auto mean = [&](size_t channel) { return std::round(sum.at(channel) / texels) / 255.0f; };
			switch (ClassOf(mean(0), mean(1), mean(2)))
			{
			case ColourClass::Green:
				shares.green += 1.0f;
				break;
			case ColourClass::Pale:
				shares.pale += 1.0f;
				break;
			case ColourClass::Grey:
				shares.grey += 1.0f;
				break;
			case ColourClass::Sandy:
				shares.sandy += 1.0f;
				break;
			case ColourClass::Brown:
				shares.brown += 1.0f;
				break;
			}
			counted += 1.0f;
		}
	}
	shares.green /= counted;
	shares.pale /= counted;
	shares.grey /= counted;
	shares.sandy /= counted;
	shares.brown /= counted;
	return shares;
}

float mod_ground_colour::FertilityOf(const ColourShares& shares)
{
	return std::clamp(shares.green + (k_BrownFertility * shares.brown), 0.0f, 1.0f);
}
