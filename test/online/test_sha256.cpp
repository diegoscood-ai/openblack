/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "Online/Sha256.h"

using namespace openblack::online;

namespace
{
std::span<const uint8_t> BytesOf(std::string_view text)
{
	return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

std::string HexOf(const sha256::Digest& digest)
{
	constexpr std::string_view k_Digits = "0123456789abcdef";
	std::string hex;
	for (const auto byte : digest)
	{
		hex.push_back(k_Digits[byte >> 4]);
		hex.push_back(k_Digits[byte & 0xF]);
	}
	return hex;
}

std::string HashOf(std::string_view text)
{
	sha256::Hasher hasher;
	hasher.Add(BytesOf(text));
	return HexOf(hasher.Finish());
}
} // namespace

TEST(Sha256, TheStandardsExamplesGiveTheirHashes)
{
	// The examples of FIPS 180-4 (NIST's SHA-256 examples): no bytes, "abc" and the 448-bit message
	EXPECT_EQ(HashOf(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
	EXPECT_EQ(HashOf("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	EXPECT_EQ(HashOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
	          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST(Sha256, BytesInPartsGiveTheHashOfTheWhole)
{
	const std::string text(1000, 'a');
	for (const size_t split : {size_t {0}, size_t {1}, size_t {63}, size_t {64}, size_t {65}, size_t {999}})
	{
		sha256::Hasher hasher;
		hasher.Add(BytesOf(std::string_view(text).substr(0, split)));
		hasher.Add(BytesOf(std::string_view(text).substr(split)));
		EXPECT_EQ(HexOf(hasher.Finish()), HashOf(text)) << split;
	}
}

TEST(Sha256, FinishLeavesTheHasherAsItWas)
{
	sha256::Hasher hasher;
	hasher.Add(BytesOf("ab"));
	const auto first = hasher.Finish();
	EXPECT_EQ(hasher.Finish(), first);
	hasher.Add(BytesOf("c"));
	EXPECT_EQ(HexOf(hasher.Finish()), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}
