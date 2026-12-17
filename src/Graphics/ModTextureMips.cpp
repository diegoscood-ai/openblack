/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModTextureMips.h"

#include <algorithm>
#include <array>

using namespace openblack::graphics;
using namespace openblack::graphics::mod_texture_mips;

namespace
{
/// The share of a level's texels at or above the cut-out, when its alpha is scaled by `scale`
float Coverage(const Level& level, float scale)
{
	const size_t texels = static_cast<size_t>(level.width) * level.height;
	if (texels == 0)
	{
		return 0.0f;
	}
	size_t covered = 0;
	for (size_t t = 0; t < texels; ++t)
	{
		if (static_cast<float>(level.rgba[(t * 4) + 3]) * scale >= static_cast<float>(k_Cutout))
		{
			++covered;
		}
	}
	return static_cast<float>(covered) / static_cast<float>(texels);
}

/// The next level down: half the size (at least 1), each texel the alpha-weighted average of those under it
Level HalfOf(const Level& level)
{
	Level half {.width = static_cast<uint16_t>(std::max(1, level.width / 2)),
	            .height = static_cast<uint16_t>(std::max(1, level.height / 2))};
	half.rgba.resize(static_cast<size_t>(half.width) * half.height * 4);
	for (int y = 0; y < half.height; ++y)
	{
		for (int x = 0; x < half.width; ++x)
		{
			std::array<float, 3> colour {};
			float alpha = 0.0f;
			float weight = 0.0f;
			int count = 0;
			for (int dy = 0; dy < 2; ++dy)
			{
				for (int dx = 0; dx < 2; ++dx)
				{
					const int sx = std::min((x * 2) + dx, level.width - 1);
					const int sy = std::min((y * 2) + dy, level.height - 1);
					const auto* texel = &level.rgba[((static_cast<size_t>(sy) * level.width) + sx) * 4];
					const float a = static_cast<float>(texel[3]);
					for (size_t c = 0; c < 3; ++c)
					{
						colour.at(c) += static_cast<float>(texel[c]) * (a + 1.0f);
					}
					weight += a + 1.0f;
					alpha += a;
					++count;
				}
			}
			auto* out = &half.rgba[((static_cast<size_t>(y) * half.width) + x) * 4];
			for (size_t c = 0; c < 3; ++c)
			{
				out[c] = static_cast<uint8_t>(std::clamp(colour.at(c) / weight + 0.5f, 0.0f, 255.0f));
			}
			out[3] = static_cast<uint8_t>(std::clamp(alpha / static_cast<float>(count) + 0.5f, 0.0f, 255.0f));
		}
	}
	return half;
}
} // namespace

void mod_texture_mips::Dilate(Level& level, int passes)
{
	const int width = level.width;
	const int height = level.height;
	const size_t texels = static_cast<size_t>(width) * height;
	if (level.rgba.size() != texels * 4)
	{
		return;
	}
	// the texels with a colour of their own: those with some alpha
	std::vector<bool> filled(texels);
	for (size_t t = 0; t < texels; ++t)
	{
		filled[t] = level.rgba[(t * 4) + 3] != 0;
	}
	for (int pass = 0; pass < passes; ++pass)
	{
		std::vector<size_t> given;
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				const size_t at = (static_cast<size_t>(y) * width) + x;
				if (filled[at])
				{
					continue;
				}
				std::array<int, 3> sum {};
				int count = 0;
				for (int dy = -1; dy <= 1; ++dy)
				{
					for (int dx = -1; dx <= 1; ++dx)
					{
						const int nx = x + dx;
						const int ny = y + dy;
						if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= width || ny >= height)
						{
							continue;
						}
						const size_t n = (static_cast<size_t>(ny) * width) + nx;
						if (filled[n])
						{
							for (size_t c = 0; c < 3; ++c)
							{
								sum.at(c) += level.rgba[(n * 4) + c];
							}
							++count;
						}
					}
				}
				if (count > 0)
				{
					for (size_t c = 0; c < 3; ++c)
					{
						level.rgba[(at * 4) + c] = static_cast<uint8_t>(sum.at(c) / count);
					}
					given.push_back(at);
				}
			}
		}
		if (given.empty())
		{
			return;
		}
		// marked after the pass, so that a pass reaches one ring further
		for (const auto at : given)
		{
			filled[at] = true;
		}
	}
}

std::vector<Level> mod_texture_mips::Chain(std::span<const uint8_t> rgba, uint16_t width, uint16_t height)
{
	std::vector<Level> levels;
	if (width == 0 || height == 0 || rgba.size() != static_cast<size_t>(width) * height * 4)
	{
		return levels;
	}
	levels.push_back({.width = width, .height = height, .rgba = {rgba.begin(), rgba.end()}});
	Dilate(levels.front());
	const float wanted = Coverage(levels.front(), 1.0f);
	while (levels.back().width > 1 || levels.back().height > 1)
	{
		auto next = HalfOf(levels.back());
		// the alpha scale that keeps the cut-out's coverage, found by halving the range
		// (raised only: a level that already covers as much keeps its alpha)
		if (wanted > 0.0f && Coverage(next, 1.0f) < wanted)
		{
			float low = 1.0f;
			float high = 8.0f;
			for (int step = 0; step < 12; ++step)
			{
				const float middle = (low + high) / 2.0f;
				(Coverage(next, middle) < wanted ? low : high) = middle;
			}
			for (size_t t = 3; t < next.rgba.size(); t += 4)
			{
				next.rgba[t] = static_cast<uint8_t>(std::min(static_cast<float>(next.rgba[t]) * high + 0.5f, 255.0f));
			}
		}
		levels.push_back(std::move(next));
	}
	return levels;
}
