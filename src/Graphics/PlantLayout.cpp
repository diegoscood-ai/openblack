/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PlantLayout.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <bit>
#include <map>

#include "Graphics/ModTextureMips.h"

namespace openblack::graphics::plant_layers
{
namespace
{
/// A class's height is a multiple of this many texels
constexpr uint16_t k_HeightStep = 4;
} // namespace

Layout LayoutOf(std::span<const Size> pictures, uint16_t maxLayers)
{
	const uint16_t most = std::max<uint16_t>(maxLayers, 1);
	// the classes by width, each its tallest picture and its pictures in their order
	struct Gathered
	{
		uint16_t height {0};
		std::vector<size_t> pictures;
	};
	std::map<uint16_t, Gathered> byWidth;
	for (size_t i = 0; i < pictures.size(); ++i)
	{
		const auto width = std::bit_ceil(std::max<uint16_t>(pictures[i].width, 1));
		auto& gathered = byWidth[width];
		gathered.height = std::max<uint16_t>(gathered.height, std::max<uint16_t>(pictures[i].height, 1));
		gathered.pictures.push_back(i);
	}
	Layout layout;
	layout.placed.resize(pictures.size());
	for (const auto& [width, gathered] : byWidth)
	{
		const auto height = static_cast<uint16_t>((gathered.height + k_HeightStep - 1) / k_HeightStep * k_HeightStep);
		for (size_t first = 0; first < gathered.pictures.size(); first += most)
		{
			const auto count = std::min<size_t>(most, gathered.pictures.size() - first);
			const auto array = static_cast<uint8_t>(layout.arrays.size());
			layout.arrays.push_back({.width = width, .height = height, .layers = static_cast<uint16_t>(count)});
			for (size_t layer = 0; layer < count; ++layer)
			{
				const auto& size = pictures[gathered.pictures[first + layer]];
				const auto shown = std::min<uint16_t>(std::max<uint16_t>(size.height, 1), height);
				layout.placed[gathered.pictures[first + layer]] = {
				    .array = array,
				    .layer = static_cast<uint16_t>(layer),
				    .topV = 1.0f - static_cast<float>(shown) / static_cast<float>(height),
				    .uRight = static_cast<float>(std::max<uint16_t>(size.width, 1)) / static_cast<float>(width)};
			}
		}
	}
	return layout;
}

void Pack(const uint8_t* rgba, Size size, const Class& cls, std::vector<uint8_t>& layer)
{
	layer.assign(static_cast<size_t>(cls.width) * cls.height * 4, 0);
	const uint16_t width = std::min(size.width, cls.width);
	const uint16_t height = std::min(size.height, cls.height);
	std::array<double, 3> sum {};
	double weight = 0.0;
	if (rgba != nullptr)
	{
		for (uint16_t y = 0; y < height; ++y)
		{
			// the picture's bottom rows on the layer's bottom rows
			const auto* from = rgba + static_cast<size_t>(size.height - height + y) * size.width * 4;
			auto* to = layer.data() + static_cast<size_t>(cls.height - height + y) * cls.width * 4;
			std::copy_n(from, static_cast<size_t>(width) * 4, to);
			for (uint16_t x = 0; x < width; ++x)
			{
				const double alpha = from[x * 4 + 3];
				for (size_t c = 0; c < 3; ++c)
				{
					sum[c] += from[x * 4 + c] * alpha;
				}
				weight += alpha;
			}
		}
	}
	if (weight <= 0.0)
	{
		return;
	}
	const std::array<uint8_t, 3> average = {static_cast<uint8_t>(sum[0] / weight), static_cast<uint8_t>(sum[1] / weight),
	                                        static_cast<uint8_t>(sum[2] / weight)};
	for (size_t i = 0; i < layer.size(); i += 4)
	{
		if (layer[i + 3] == 0)
		{
			std::copy(average.begin(), average.end(), layer.begin() + static_cast<std::ptrdiff_t>(i));
		}
	}
}

float CoverageOf(std::span<const uint8_t> rgba, float cutout)
{
	const size_t texels = rgba.size() / 4;
	if (texels == 0)
	{
		return 0.0f;
	}
	const float at = cutout * 255.0f;
	size_t kept = 0;
	for (size_t i = 0; i < texels; ++i)
	{
		kept += static_cast<float>(rgba[(i * 4) + 3]) >= at ? 1U : 0U;
	}
	return static_cast<float>(kept) / static_cast<float>(texels);
}

std::vector<std::vector<uint8_t>> CoverageChain(std::span<const uint8_t> rgba, uint16_t width, uint16_t height, float cutout)
{
	std::vector<std::vector<uint8_t>> chain;
	for (auto& level : mod_texture_mips::Chain(rgba, width, height))
	{
		chain.push_back(std::move(level.rgba));
	}
	if (chain.empty())
	{
		return chain;
	}
	const float wanted = CoverageOf(chain.front(), cutout);
	// each later level keeps exactly level 0's share of texels at or past the cut-out (to a texel): its texels ranked
	// by their alpha, ties broken by an 8 x 8 ordered pattern (so a run of equal alphas, a blade's blur, is kept evenly
	// spread, not from one side), the first share kept. A kept texel's alpha is its own scaled so the last kept one sits
	// on the cut-out, raised to it at least; the others' scaled the same, lowered below it at most. A uniform scale alone
	// cannot do it: a blurred blade's texels share one alpha, all kept or none (Castano's scale, refined by the rank)
	constexpr std::array<uint8_t, 64> k_Order = {0,  32, 8,  40, 2,  34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26,
	                                             12, 44, 4,  36, 14, 46, 6,  38, 60, 28, 52, 20, 62, 30, 54, 22,
	                                             3,  35, 11, 43, 1,  33, 9,  41, 51, 19, 59, 27, 49, 17, 57, 25,
	                                             15, 47, 7,  39, 13, 45, 5,  37, 63, 31, 55, 23, 61, 29, 53, 21};
	const float at = cutout * 255.0f;
	const auto lowest = static_cast<int>(std::ceil(at)); // the least alpha kept
	uint16_t levelWidth = width;
	uint16_t levelHeight = height;
	for (size_t mip = 1; mip < chain.size(); ++mip)
	{
		levelWidth = static_cast<uint16_t>(std::max(1, levelWidth / 2));
		levelHeight = static_cast<uint16_t>(std::max(1, levelHeight / 2));
		auto& level = chain[mip];
		const size_t texels = level.size() / 4;
		std::vector<uint32_t> ranked(texels);
		for (size_t t = 0; t < texels; ++t)
		{
			ranked[t] = static_cast<uint32_t>(t);
		}
		const auto order = [levelWidth](uint32_t t) { return k_Order[((t / levelWidth) % 8U) * 8U + ((t % levelWidth) % 8U)]; };
		std::ranges::sort(ranked, [&level, &order](uint32_t a, uint32_t b) {
			const auto alphaA = level[(static_cast<size_t>(a) * 4) + 3];
			const auto alphaB = level[(static_cast<size_t>(b) * 4) + 3];
			return alphaA != alphaB ? alphaA > alphaB : (order(a) != order(b) ? order(a) < order(b) : a < b);
		});
		// level 0's share, to a texel, but never a texel the picture does not reach (alpha 0): the closest share the
		// level can keep
		const auto seen = static_cast<size_t>(
		    std::ranges::count_if(ranked, [&level](uint32_t t) { return level[(static_cast<size_t>(t) * 4) + 3] > 0; }));
		const auto keep = std::min(seen, static_cast<size_t>(std::lround(wanted * static_cast<float>(texels))));
		// the scale that puts the last kept texel's alpha on the cut-out (none for a level keeping none or with none seen)
		const uint8_t last = keep > 0 ? level[(static_cast<size_t>(ranked[keep - 1]) * 4) + 3] : 0;
		const float scale = last > 0 ? static_cast<float>(lowest) / static_cast<float>(last) : 1.0f;
		for (size_t r = 0; r < texels; ++r)
		{
			auto& alpha = level[(static_cast<size_t>(ranked[r]) * 4) + 3];
			const int scaledAlpha = std::min(255, static_cast<int>(std::lround(static_cast<float>(alpha) * scale)));
			alpha = static_cast<uint8_t>(r < keep ? std::max(scaledAlpha, lowest) : std::min(scaledAlpha, lowest - 1));
		}
	}
	return chain;
}

} // namespace openblack::graphics::plant_layers
