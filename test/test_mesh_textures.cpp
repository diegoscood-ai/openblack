/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The retexture mod's meshes source: the pack textures' file names, their keys, their decoding, and a replacement with no
// alpha of its own taking the original's

#include <cstdint>

#include <array>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "MeshTextures.h"

using namespace openblack;

TEST(MeshTextures, APackTextureIsNamedByItsIdAsTexturePacksNameThem)
{
	EXPECT_EQ(mesh_textures::FileNameOf(55), "Texture_55.png");
	EXPECT_EQ(mesh_textures::FileNameOf(0), "Texture_0.png");
	// the key: the SHA-1 of the texels, 40 hexadecimal digits, the same for the same texels
	const std::vector<uint8_t> a {1, 2, 3, 4};
	EXPECT_EQ(mesh_textures::KeyOfRgba(a).size(), 40u);
	EXPECT_EQ(mesh_textures::KeyOfRgba(a), mesh_textures::KeyOfRgba(std::vector<uint8_t> {1, 2, 3, 4}));
	EXPECT_NE(mesh_textures::KeyOfRgba(a), mesh_textures::KeyOfRgba(std::vector<uint8_t> {1, 2, 3, 5}));
}

TEST(MeshTextures, ADxt1BlockDecodesToItsTwoEndColours)
{
	// one 4 x 4 block: colour 0 pure red (0xF800), colour 1 pure blue (0x001F), every index 0 but the last texel's 1
	const std::array<uint8_t, 8> block {0x00, 0xF8, 0x1F, 0x00, 0x00, 0x00, 0x00, 0x40};
	const auto rgba = mesh_textures::RgbaOfDds("DXT1", 4, 4, block);
	ASSERT_TRUE(rgba.has_value());
	ASSERT_EQ(rgba->size(), 64u);
	EXPECT_EQ((*rgba)[0], 0xFF);
	EXPECT_EQ((*rgba)[1], 0x00);
	EXPECT_EQ((*rgba)[2], 0x00);
	EXPECT_EQ((*rgba)[3], 0xFF);
	EXPECT_EQ((*rgba)[15 * 4 + 2], 0xFF);
	// another format, or texels too short, give none
	EXPECT_FALSE(mesh_textures::RgbaOfDds("ATI2", 4, 4, block).has_value());
	EXPECT_FALSE(mesh_textures::RgbaOfDds("DXT5", 4, 4, block).has_value());
}

TEST(MeshTextures, AnOpaqueReplacementOverACutOutOriginalTakesItsAlpha)
{
	// the original 2 x 1: an opaque texel and a hole; the replacement 4 x 2, opaque everywhere
	const std::vector<uint8_t> original {10, 10, 10, 255, 20, 20, 20, 0};
	std::vector<uint8_t> replacement(4 * 2 * 4, 200);
	for (size_t i = 3; i < replacement.size(); i += 4)
	{
		replacement[i] = 255;
	}
	const auto kept = mesh_textures::KeepOriginalAlpha(replacement, 4, 2, original, 2, 1);
	for (size_t y = 0; y < 2; ++y)
	{
		for (size_t x = 0; x < 4; ++x)
		{
			EXPECT_EQ(kept[(y * 4 + x) * 4 + 3], x < 2 ? 255 : 0) << x << " " << y;
			EXPECT_EQ(kept[(y * 4 + x) * 4], 200);
		}
	}
	// a replacement with alpha of its own, and an opaque original, are as they are
	replacement[3] = 100;
	EXPECT_EQ(mesh_textures::KeepOriginalAlpha(replacement, 4, 2, original, 2, 1), replacement);
	const std::vector<uint8_t> opaque {10, 10, 10, 255, 20, 20, 20, 255};
	std::vector<uint8_t> full(4 * 2 * 4, 255);
	EXPECT_EQ(mesh_textures::KeepOriginalAlpha(full, 4, 2, opaque, 2, 1), full);
}

TEST(MeshTextures, APictureWithOneTexelNotOpaqueHasAlpha)
{
	std::vector<uint8_t> rgba(4 * 4 * 4, 255);
	EXPECT_FALSE(openblack::mesh_textures::HasAlpha(rgba));
	rgba[7] = 254;
	EXPECT_TRUE(openblack::mesh_textures::HasAlpha(rgba));
}

TEST(MeshTextures, ACompressedLevelIsWholeBlocksOfEightOrSixteenBytes)
{
	EXPECT_EQ(openblack::mesh_textures::CompressedBytes(1, 1, false), 8U);
	EXPECT_EQ(openblack::mesh_textures::CompressedBytes(5, 4, false), 16U);
	EXPECT_EQ(openblack::mesh_textures::CompressedBytes(256, 256, true), 64U * 64 * 16);
	EXPECT_EQ(openblack::mesh_textures::CacheNameOf("ab12", 256, 128), "ab12_256x128.bc");
}

namespace
{
// a 4 by 2 BC3 picture: its levels 4x2, 2x1 and 1x1, a block each
openblack::mesh_textures::Compressed SmallPicture()
{
	openblack::mesh_textures::Compressed picture {.width = 4, .height = 2, .alpha = true};
	for (uint8_t level = 0; level < 3; ++level)
	{
		picture.levels.emplace_back(16, static_cast<uint8_t>(level + 1));
	}
	return picture;
}
} // namespace

TEST(MeshTextures, ACompressedPictureComesBackFromItsCacheFile)
{
	const auto bytes = openblack::mesh_textures::PackCompressed(SmallPicture());
	ASSERT_EQ(bytes.size(), 24U + 3 * 16);
	const auto back = openblack::mesh_textures::UnpackCompressed(bytes, 4, 2);
	ASSERT_TRUE(back.has_value());
	EXPECT_TRUE(back->alpha);
	ASSERT_EQ(back->levels.size(), 3U);
	EXPECT_EQ(back->levels[2], std::vector<uint8_t>(16, 3));
}

TEST(MeshTextures, ACacheFileOfAnotherSizeOrCutShortIsNotRead)
{
	auto bytes = openblack::mesh_textures::PackCompressed(SmallPicture());
	EXPECT_FALSE(openblack::mesh_textures::UnpackCompressed(bytes, 4, 4).has_value());
	bytes.pop_back();
	EXPECT_FALSE(openblack::mesh_textures::UnpackCompressed(bytes, 4, 2).has_value());
	bytes.push_back(3);
	bytes[4] = 2; // another version
	EXPECT_FALSE(openblack::mesh_textures::UnpackCompressed(bytes, 4, 2).has_value());
}
