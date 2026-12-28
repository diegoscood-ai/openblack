/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The meshes' textures of AllMeshes.g3d as a retexture mod sees them (the retexture mod's meshes source,
// docs/wiki/sdk/texture-map.md): each by its id in the pack, exported as Texture_<id>.png (the names a texture pack for
// the game already uses), known by the SHA-1 of its texels decoded to 8-bit RGBA. Pure, but for the decoding
namespace openblack::mesh_textures
{

/// A pack texture's file name: Texture_<id>.png
[[nodiscard]] std::string FileNameOf(uint32_t id);

/// The key of a picture's 8-bit RGBA texels: their SHA-1 in hexadecimal, as the catalog keeps it
[[nodiscard]] std::string KeyOfRgba(std::span<const uint8_t> rgba);

/// A pack texture's DDS texels (DXT1, DXT3 or DXT5, `fourCC`) decoded to 8-bit RGBA, row by row; none for another
/// format or texels too short for the size
[[nodiscard]] std::optional<std::vector<uint8_t>> RgbaOfDds(std::string_view fourCC, uint32_t width, uint32_t height,
                                                            std::span<const uint8_t> texels);

/// A replacement drawn where the original was cut out: one with no alpha of its own (every texel opaque) over an
/// original with some takes the original's alpha, by the nearest texel, so a leaf or a fence keeps its holes; any other
/// is as it is
[[nodiscard]] std::vector<uint8_t> KeepOriginalAlpha(std::vector<uint8_t> replacement, uint32_t width, uint32_t height,
                                                     std::span<const uint8_t> original, uint32_t originalWidth,
                                                     uint32_t originalHeight);

/// A replacement compressed for the GPU, as the cache keeps it: BC1 when every texel is opaque, else BC3, with every
/// mip level (each half the one before, at least 1), level 0 first
struct Compressed
{
	uint32_t width {0};
	uint32_t height {0};
	bool alpha {false};
	std::vector<std::vector<uint8_t>> levels;
};

/// Whether a picture has a texel that is not opaque, so that it is kept as BC3
[[nodiscard]] bool HasAlpha(std::span<const uint8_t> rgba);

/// The bytes of a level `width` by `height` texels in BC1 (`alpha` false) or BC3: 8 or 16 per block of 4 by 4
[[nodiscard]] size_t CompressedBytes(uint32_t width, uint32_t height, bool alpha);

/// A compressed replacement's cache file name: the key of its 8-bit RGBA texels (KeyOfRgba) and its size,
/// <key>_<width>x<height>.bc
[[nodiscard]] std::string CacheNameOf(std::string_view key, uint32_t width, uint32_t height);

/// The cache file of a compressed replacement: a header (its mark and version, its size and format, its level count)
/// then each level's bytes
[[nodiscard]] std::vector<uint8_t> PackCompressed(const Compressed& picture);

/// A cache file read back; none for one of another version, of another size than asked, or whose levels are not
/// whole (an old or broken file, made again)
[[nodiscard]] std::optional<Compressed> UnpackCompressed(std::span<const uint8_t> bytes, uint32_t width, uint32_t height);

} // namespace openblack::mesh_textures
