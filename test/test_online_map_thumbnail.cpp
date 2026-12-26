/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstddef>
#include <cstdint>

#include <string_view>
#include <vector>

#include <OnlineMapThumbnail.h>
#include <gtest/gtest.h>

using namespace openblack;

namespace
{
void PutU32(std::vector<std::byte>& bytes, uint32_t value)
{
	for (int i = 0; i < 4; ++i)
	{
		bytes.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xFF));
	}
}

void PutPlace(std::vector<std::byte>& bytes, int32_t x, int32_t y, int8_t owner)
{
	PutU32(bytes, static_cast<uint32_t>(x));
	PutU32(bytes, static_cast<uint32_t>(y));
	bytes.push_back(static_cast<std::byte>(owner));
}

/// A ".thm" file of two citadels, one town, a description and a picture of one pixel
std::vector<std::byte> ThumbnailBytes()
{
	std::vector<std::byte> bytes;
	for (const char c : onlinemap::k_ThumbnailMagic)
	{
		bytes.push_back(static_cast<std::byte>(c));
	}
	constexpr std::string_view k_Description = "Two gods";
	PutU32(bytes, 2); // the number of players, which the thumbnail does not keep
	PutU32(bytes, 2);
	PutU32(bytes, 1);
	PutU32(bytes, static_cast<uint32_t>(k_Description.size()));
	for (const char c : k_Description)
	{
		bytes.push_back(static_cast<std::byte>(c));
	}
	PutPlace(bytes, 10, 20, 0);
	PutPlace(bytes, 30, 40, 1);
	PutPlace(bytes, 5, 6, -1);
	PutU32(bytes, 3);
	for (const uint8_t b : {0xFF, 0x80, 0x00})
	{
		bytes.push_back(static_cast<std::byte>(b));
	}
	return bytes;
}
} // namespace

TEST(OnlineMapThumbnail, TheFileGivesItsDescriptionPlacesAndPicture)
{
	const auto bytes = ThumbnailBytes();
	const auto file = onlinemap::ParseThumbnail(bytes);
	ASSERT_TRUE(file.has_value());
	EXPECT_EQ(file->description, "Two gods");
	ASSERT_EQ(file->citadels.size(), 2u);
	EXPECT_EQ(file->citadels[1].x, 30);
	EXPECT_EQ(file->citadels[1].y, 40);
	EXPECT_EQ(file->citadels[1].owner, 1);
	ASSERT_EQ(file->towns.size(), 1u);
	EXPECT_EQ(file->towns[0].owner, -1);
	ASSERT_EQ(file->picture.size(), 3u);
	EXPECT_EQ(file->picture[1], std::byte {0x80});
}

TEST(OnlineMapThumbnail, AnotherStartOrAShortFileGivesNothing)
{
	auto bytes = ThumbnailBytes();
	bytes[0] = std::byte {'l'};
	EXPECT_FALSE(onlinemap::ParseThumbnail(bytes).has_value());
	const auto whole = ThumbnailBytes();
	for (const size_t size : {size_t {10}, size_t {30}, whole.size() - 1})
	{
		const std::vector<std::byte> shorter(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size));
		EXPECT_FALSE(onlinemap::ParseThumbnail(shorter).has_value()) << size;
	}
}

TEST(OnlineMapThumbnail, AThumbnailWithNoPlacesAndNoPicture)
{
	// The maps made by players keep only a description: no citadel, no town and an empty picture
	std::vector<std::byte> bytes;
	for (const char c : onlinemap::k_ThumbnailMagic)
	{
		bytes.push_back(static_cast<std::byte>(c));
	}
	PutU32(bytes, 0);
	PutU32(bytes, 0);
	PutU32(bytes, 0);
	PutU32(bytes, 1);
	bytes.push_back(std::byte {'x'});
	PutU32(bytes, 0);
	const auto file = onlinemap::ParseThumbnail(bytes);
	ASSERT_TRUE(file.has_value());
	EXPECT_EQ(file->description, "x");
	EXPECT_TRUE(file->citadels.empty());
	EXPECT_TRUE(file->towns.empty());
	EXPECT_TRUE(file->picture.empty());
}
