/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Preview.h"

#include <climits>

#include <algorithm>
#include <memory>

#include "Animation.h"

// stb_image's decoder lives in the mod loader library only, for the mods' PNG and animated GIF files
// (docs/wiki/sdk/game-data.md)
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#include <stb_image.h>

namespace mod_loader
{

std::optional<Picture> DecodePng(std::span<const uint8_t> bytes)
{
	if (bytes.empty() || bytes.size() > static_cast<size_t>(INT_MAX))
	{
		return std::nullopt;
	}
	int width = 0;
	int height = 0;
	int channels = 0;
	constexpr int k_Rgba = 4;
	const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
	    stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height, &channels, k_Rgba),
	    &stbi_image_free);
	if (pixels == nullptr || width <= 0 || height <= 0 || static_cast<uint32_t>(width) > k_MostPreviewSide ||
	    static_cast<uint32_t>(height) > k_MostPreviewSide)
	{
		return std::nullopt;
	}
	const auto size = static_cast<size_t>(width) * static_cast<size_t>(height) * k_Rgba;
	return Picture {.width = static_cast<uint32_t>(width),
	                .height = static_cast<uint32_t>(height),
	                .rgba = std::vector<uint8_t>(pixels.get(), pixels.get() + size)};
}

std::optional<Animation> DecodeGif(std::span<const uint8_t> bytes)
{
	if (bytes.empty() || bytes.size() > static_cast<size_t>(INT_MAX))
	{
		return std::nullopt;
	}
	int* delays = nullptr;
	int width = 0;
	int height = 0;
	int frames = 0;
	int channels = 0;
	constexpr int k_Rgba = 4;
	const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
	    stbi_load_gif_from_memory(bytes.data(), static_cast<int>(bytes.size()), &delays, &width, &height, &frames, &channels,
	                              k_Rgba),
	    &stbi_image_free);
	const std::unique_ptr<int, decltype(&stbi_image_free)> ownDelays(delays, &stbi_image_free);
	if (pixels == nullptr || delays == nullptr || width <= 0 || height <= 0 || frames <= 0 ||
	    static_cast<uint32_t>(frames) > k_MostAnimationFrames)
	{
		return std::nullopt;
	}
	const auto count = static_cast<uint32_t>(frames);
	const uint32_t columns = std::min(count, k_AnimationColumns);
	const uint32_t rows = (count + columns - 1) / columns;
	if (static_cast<uint64_t>(width) * columns > k_MostPreviewSide || static_cast<uint64_t>(height) * rows > k_MostPreviewSide)
	{
		return std::nullopt;
	}
	const auto size = static_cast<size_t>(width) * static_cast<size_t>(height) * k_Rgba * count;
	std::vector<uint8_t> rgba(pixels.get(), pixels.get() + size);
	KeyBackground(rgba, static_cast<uint32_t>(width), static_cast<uint32_t>(height), count);
	return PackFrames(rgba, static_cast<uint32_t>(width), static_cast<uint32_t>(height), std::span<const int>(delays, count));
}

} // namespace mod_loader
