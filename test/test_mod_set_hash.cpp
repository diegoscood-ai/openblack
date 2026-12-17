/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModSetHash.h"

using namespace openblack::mod_set;

namespace
{
std::vector<uint8_t> Bytes(const std::string& text)
{
	return {text.begin(), text.end()};
}

std::vector<Member> TwoMods()
{
	return {{.id = "pigs",
	         .version = "1.0",
	         .files = {{"data.lua", ContentHash(Bytes("a"))}, {"mod.txt", ContentHash(Bytes("b"))}}},
	        {.id = "herds", .version = "2.1", .files = {{"control.lua", ContentHash(Bytes("c"))}}}};
}
} // namespace

TEST(ModSetHash, AFilesContentsHashIsFnv1aOfItsBytes)
{
	// FNV-1a 64's known values
	EXPECT_EQ(ContentHash({}), 0xcbf29ce484222325ULL);
	EXPECT_EQ(ContentHash(Bytes("a")), 0xaf63dc4c8601ec8cULL);
	EXPECT_EQ(HexOf(0xaf63dc4c8601ec8cULL), "af63dc4c8601ec8c");
	EXPECT_EQ(HexOf(0), "0000000000000000");
}

TEST(ModSetHash, TheSameModsGiveTheSameHashInAnyOrder)
{
	auto mods = TwoMods();
	const auto hash = Hash(mods);
	std::swap(mods[0], mods[1]);
	std::swap(mods[1].files[0], mods[1].files[1]);
	EXPECT_EQ(Hash(mods), hash);
}

TEST(ModSetHash, AVersionAFileOrAModChangedChangesTheHash)
{
	const auto hash = Hash(TwoMods());
	auto version = TwoMods();
	version[0].version = "1.1";
	EXPECT_NE(Hash(version), hash);
	auto contents = TwoMods();
	contents[1].files[0].contents = ContentHash(Bytes("d"));
	EXPECT_NE(Hash(contents), hash);
	auto renamed = TwoMods();
	renamed[1].files[0].path = "control2.lua";
	EXPECT_NE(Hash(renamed), hash);
	auto fewer = TwoMods();
	fewer.pop_back();
	EXPECT_NE(Hash(fewer), hash);
}

TEST(ModSetHash, OnlyTheModsEveryPlayerMustShareCount)
{
	const auto hash = Hash(TwoMods());
	auto withLook = TwoMods();
	withLook.push_back({.id = "hd_meshes", .version = "1", .online = 1, .files = {{"Data/x", 7}}});
	withLook.push_back({.id = "cheats", .version = "1", .online = 2});
	EXPECT_EQ(Hash(withLook), hash);
	EXPECT_EQ(Hash({}), Hash(std::vector<Member> {{.id = "look", .online = 1}}));
}
