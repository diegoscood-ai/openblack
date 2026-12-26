/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MeshTextures.h"

#include <algorithm>
#include <array>
#include <string>

#include <bimg/bimg.h>
#include <bx/allocator.h>

#include "Sha1.h"

using namespace openblack;

std::string mesh_textures::FileNameOf(uint32_t id)
{
	return "Texture_" + std::to_string(id) + ".png";
}

std::string mesh_textures::KeyOfRgba(std::span<const uint8_t> rgba)
{
	return sha1::HexOf(sha1::Of(rgba));
}

std::optional<std::vector<uint8_t>> mesh_textures::RgbaOfDds(std::string_view fourCC, uint32_t width, uint32_t height,
                                                             std::span<const uint8_t> texels)
{
	bimg::TextureFormat::Enum format = bimg::TextureFormat::BC1;
	size_t blockBytes = 16;
	if (fourCC == "DXT1")
	{
		format = bimg::TextureFormat::BC1;
		blockBytes = 8;
	}
	else if (fourCC == "DXT3")
	{
		format = bimg::TextureFormat::BC2;
	}
	else if (fourCC == "DXT5")
	{
		format = bimg::TextureFormat::BC3;
	}
	else
	{
		return std::nullopt;
	}
	const size_t blocks = static_cast<size_t>((width + 3) / 4) * ((height + 3) / 4);
	if (width == 0 || height == 0 || texels.size() < blocks * blockBytes)
	{
		return std::nullopt;
	}
	std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4);
	bx::DefaultAllocator allocator;
	bimg::imageDecodeToRgba8(&allocator, rgba.data(), texels.data(), width, height, width * 4, format);
	return rgba;
}

std::vector<uint8_t> mesh_textures::KeepOriginalAlpha(std::vector<uint8_t> replacement, uint32_t width, uint32_t height,
                                                      std::span<const uint8_t> original, uint32_t originalWidth,
                                                      uint32_t originalHeight)
{
	const size_t texels = static_cast<size_t>(width) * height;
	const size_t originalTexels = static_cast<size_t>(originalWidth) * originalHeight;
	if (replacement.size() != texels * 4 || original.size() != originalTexels * 4 || originalTexels == 0)
	{
		return replacement;
	}
	const auto opaque = [](std::span<const uint8_t> rgba) {
		for (size_t i = 3; i < rgba.size(); i += 4)
		{
			if (rgba[i] != 0xFF)
			{
				return false;
			}
		}
		return true;
	};
	if (!opaque(replacement) || opaque(original))
	{
		return replacement;
	}
	for (uint32_t y = 0; y < height; ++y)
	{
		const auto oy = static_cast<size_t>(y) * originalHeight / height;
		for (uint32_t x = 0; x < width; ++x)
		{
			const auto ox = static_cast<size_t>(x) * originalWidth / width;
			replacement[(static_cast<size_t>(y) * width + x) * 4 + 3] = original[(oy * originalWidth + ox) * 4 + 3];
		}
	}
	return replacement;
}

bool openblack::mesh_textures::HasAlpha(std::span<const uint8_t> rgba)
{
	for (size_t i = 3; i < rgba.size(); i += 4)
	{
		if (rgba[i] != 255)
		{
			return true;
		}
	}
	return false;
}

size_t openblack::mesh_textures::CompressedBytes(uint32_t width, uint32_t height, bool alpha)
{
	return static_cast<size_t>((width + 3) / 4) * ((height + 3) / 4) * (alpha ? 16 : 8);
}

std::string openblack::mesh_textures::CacheNameOf(std::string_view key, uint32_t width, uint32_t height)
{
	return std::string(key) + "_" + std::to_string(width) + "x" + std::to_string(height) + ".bc";
}

namespace
{
constexpr std::array<uint8_t, 4> k_CacheMark = {'O', 'B', 'B', 'C'};
constexpr uint32_t k_CacheVersion = 1;

void PutWord(std::vector<uint8_t>& bytes, uint32_t word)
{
	for (int shift = 0; shift < 32; shift += 8)
	{
		bytes.push_back(static_cast<uint8_t>(word >> shift));
	}
}

uint32_t WordAt(std::span<const uint8_t> bytes, size_t at)
{
	return static_cast<uint32_t>(bytes[at]) | (static_cast<uint32_t>(bytes[at + 1]) << 8) |
	       (static_cast<uint32_t>(bytes[at + 2]) << 16) | (static_cast<uint32_t>(bytes[at + 3]) << 24);
}

// the levels a picture has: down to 1 by 1
uint32_t LevelCountOf(uint32_t width, uint32_t height)
{
	uint32_t count = 1;
	while (width > 1 || height > 1)
	{
		width = std::max<uint32_t>(1, width / 2);
		height = std::max<uint32_t>(1, height / 2);
		++count;
	}
	return count;
}
} // namespace

std::vector<uint8_t> openblack::mesh_textures::PackCompressed(const Compressed& picture)
{
	std::vector<uint8_t> bytes(k_CacheMark.begin(), k_CacheMark.end());
	PutWord(bytes, k_CacheVersion);
	PutWord(bytes, picture.width);
	PutWord(bytes, picture.height);
	PutWord(bytes, picture.alpha ? 3 : 1);
	PutWord(bytes, static_cast<uint32_t>(picture.levels.size()));
	for (const auto& level : picture.levels)
	{
		bytes.insert(bytes.end(), level.begin(), level.end());
	}
	return bytes;
}

std::optional<openblack::mesh_textures::Compressed> openblack::mesh_textures::UnpackCompressed(std::span<const uint8_t> bytes,
                                                                                               uint32_t width, uint32_t height)
{
	constexpr size_t k_Header = 24;
	if (bytes.size() < k_Header || !std::equal(k_CacheMark.begin(), k_CacheMark.end(), bytes.begin()) ||
	    WordAt(bytes, 4) != k_CacheVersion || WordAt(bytes, 8) != width || WordAt(bytes, 12) != height || width == 0 ||
	    height == 0)
	{
		return std::nullopt;
	}
	const uint32_t format = WordAt(bytes, 16);
	if ((format != 1 && format != 3) || WordAt(bytes, 20) != LevelCountOf(width, height))
	{
		return std::nullopt;
	}
	Compressed picture {.width = width, .height = height, .alpha = format == 3};
	size_t at = k_Header;
	uint32_t levelWidth = width;
	uint32_t levelHeight = height;
	for (uint32_t level = 0; level < LevelCountOf(width, height); ++level)
	{
		const size_t size = CompressedBytes(levelWidth, levelHeight, picture.alpha);
		if (bytes.size() - at < size)
		{
			return std::nullopt;
		}
		picture.levels.emplace_back(bytes.begin() + static_cast<std::ptrdiff_t>(at),
		                            bytes.begin() + static_cast<std::ptrdiff_t>(at + size));
		at += size;
		levelWidth = std::max<uint32_t>(1, levelWidth / 2);
		levelHeight = std::max<uint32_t>(1, levelHeight / 2);
	}
	if (at != bytes.size())
	{
		return std::nullopt;
	}
	return picture;
}
