/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Animation.h"

#include <cstring>

#include <algorithm>
#include <array>

namespace mod_loader
{
namespace
{
constexpr size_t k_Rgba = 4;
constexpr uint32_t k_DefaultDelay = 100;
} // namespace

void KeyBackground(std::span<uint8_t> frames, uint32_t width, uint32_t height, uint32_t count)
{
	const size_t pixels = static_cast<size_t>(width) * height;
	if (pixels == 0 || count == 0 || frames.size() < pixels * k_Rgba * count)
	{
		return;
	}
	const auto first = frames.first(pixels * k_Rgba);
	for (size_t p = 0; p < pixels; ++p)
	{
		if (first[(p * k_Rgba) + 3] != 255)
		{
			return;
		}
	}
	const std::array<uint8_t, 3> key {first[0], first[1], first[2]};
	for (size_t p = 0; p < pixels * count; ++p)
	{
		auto* pixel = &frames[p * k_Rgba];
		if (pixel[0] == key[0] && pixel[1] == key[1] && pixel[2] == key[2])
		{
			pixel[3] = 0;
		}
	}
}

Animation PackFrames(std::span<const uint8_t> frames, uint32_t width, uint32_t height, std::span<const int> delays)
{
	Animation animation;
	const size_t frameBytes = static_cast<size_t>(width) * height * k_Rgba;
	const auto count = static_cast<uint32_t>(std::min(delays.size(), frameBytes == 0 ? 0 : frames.size() / frameBytes));
	if (count == 0)
	{
		return animation;
	}
	animation.frameWidth = width;
	animation.frameHeight = height;
	animation.frames = count;
	animation.columns = std::min(count, k_AnimationColumns);
	const uint32_t rows = (count + animation.columns - 1) / animation.columns;
	animation.atlas.width = animation.columns * width;
	animation.atlas.height = rows * height;
	animation.atlas.rgba.assign(static_cast<size_t>(animation.atlas.width) * animation.atlas.height * k_Rgba, 0);
	const size_t rowBytes = static_cast<size_t>(width) * k_Rgba;
	const size_t atlasRowBytes = static_cast<size_t>(animation.atlas.width) * k_Rgba;
	for (uint32_t f = 0; f < count; ++f)
	{
		const uint32_t column = f % animation.columns;
		const uint32_t row = f / animation.columns;
		for (uint32_t y = 0; y < height; ++y)
		{
			const auto* from = frames.data() + (f * frameBytes) + (y * rowBytes);
			auto* to = animation.atlas.rgba.data() + ((static_cast<size_t>(row) * height + y) * atlasRowBytes) +
			           (static_cast<size_t>(column) * rowBytes);
			std::memcpy(to, from, rowBytes);
		}
		animation.delays.push_back(delays[f] > 0 ? static_cast<uint32_t>(delays[f]) : k_DefaultDelay);
	}
	return animation;
}

} // namespace mod_loader
