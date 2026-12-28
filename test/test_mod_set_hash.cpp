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

/// The game's SDK the hashes are taken with
Sdk TheSdk()
{
	return {.version = "5f3a", .apiLevel = 1};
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
	const auto hash = Hash(mods, TheSdk());
	std::swap(mods[0], mods[1]);
	std::swap(mods[1].files[0], mods[1].files[1]);
	EXPECT_EQ(Hash(mods, TheSdk()), hash);
}

TEST(ModSetHash, AVersionAFileOrAModChangedChangesTheHash)
{
	const auto hash = Hash(TwoMods(), TheSdk());
	auto version = TwoMods();
	version[0].version = "1.1";
	EXPECT_NE(Hash(version, TheSdk()), hash);
	auto contents = TwoMods();
	contents[1].files[0].contents = ContentHash(Bytes("d"));
	EXPECT_NE(Hash(contents, TheSdk()), hash);
	auto renamed = TwoMods();
	renamed[1].files[0].path = "control2.lua";
	EXPECT_NE(Hash(renamed, TheSdk()), hash);
	auto fewer = TwoMods();
	fewer.pop_back();
	EXPECT_NE(Hash(fewer, TheSdk()), hash);
}

TEST(ModSetHash, OnlyTheModsEveryPlayerMustShareCount)
{
	const auto hash = Hash(TwoMods(), TheSdk());
	auto withLook = TwoMods();
	withLook.push_back({.id = "hd_meshes", .version = "1", .online = 1, .files = {{"Data/x", 7}}});
	withLook.push_back({.id = "cheats", .version = "1", .online = 2});
	EXPECT_EQ(Hash(withLook, TheSdk()), hash);
	EXPECT_EQ(Hash({}, TheSdk()), Hash(std::vector<Member> {{.id = "look", .online = 1}}, TheSdk()));
}

// Players whose games have different SDKs (another build of the SDK-facing headers, or another API level) never share
// a game with mods, even with the very same mods: the hash takes both
TEST(ModSetHash, TheSameModsUnderAnotherSdkVersionOrApiLevelGiveAnotherHash)
{
	const auto hash = Hash(TwoMods(), TheSdk());
	// the same mods, the SDK's headers built otherwise: its version "5f3a" becomes "5f3b"
	EXPECT_NE(Hash(TwoMods(), {.version = "5f3b", .apiLevel = 1}), hash);
	// the same mods and SDK version, the scripts run at API level 2 instead of 1
	EXPECT_NE(Hash(TwoMods(), {.version = "5f3a", .apiLevel = 2}), hash);
	// and the same SDK again gives the same hash
	EXPECT_EQ(Hash(TwoMods(), {.version = "5f3a", .apiLevel = 1}), hash);
}

// Only the mods every player must share count, whatever the SDK: with none of them (no mod, or only this machine's look
// and offline ones), two games of different SDKs give the same fixed hash, as two games without mods are alike
TEST(ModSetHash, WithNoModToShareTheSdkDoesNotCount)
{
	const std::vector<Member> lookOnly {{.id = "hd_meshes", .version = "1", .online = 1, .files = {{"Data/x", 7}}},
	                                    {.id = "cheats", .version = "1", .online = 2}};
	const Sdk other {.version = "77aa", .apiLevel = 2};
	// FoldNumber(0) over the offset alone: the same for every SDK
	EXPECT_EQ(Hash({}, TheSdk()), Hash({}, other));
	EXPECT_EQ(Hash(lookOnly, TheSdk()), Hash(lookOnly, other));
	EXPECT_EQ(Hash(lookOnly, other), Hash({}, TheSdk()));
	// a shared mod beside the look ones brings the SDK in again
	auto shared = lookOnly;
	shared.push_back({.id = "pigs", .version = "1.0"});
	EXPECT_NE(Hash(shared, TheSdk()), Hash(shared, other));
}

// A client mod that a shared mod requires is shared with it: the shared mod reads it (the habitat a placing mod reads),
// so every player must have the same one. Through any chain of requires; a client mod no shared mod requires stays this
// machine's look
TEST(ModSetHash, AClientModASharedModRequiresIsShared)
{
	const std::vector<Member> reader {{.id = "reeds", .version = "1", .files = {{"control.lua", 1}}, .required = {"habitat"}},
	                                  {.id = "habitat", .version = "1", .online = 1, .files = {{"mod.txt", 2}}}};
	auto otherHabitat = reader;
	otherHabitat[1].files[0].contents = 3;
	EXPECT_NE(Hash(otherHabitat, TheSdk()), Hash(reader, TheSdk()));
	// without the requires, the habitat's files are its own machine's
	auto notRequired = reader;
	notRequired[0].required.clear();
	auto notRequiredOther = otherHabitat;
	notRequiredOther[0].required.clear();
	EXPECT_EQ(Hash(notRequiredOther, TheSdk()), Hash(notRequired, TheSdk()));
	// a chain: reeds requires habitat, habitat requires the library, so the library is shared too
	auto chain = reader;
	chain[1].required = {"library"};
	chain.push_back({.id = "library", .version = "1", .online = 1, .files = {{"scripts/a.lua", 4}}});
	auto chainOther = chain;
	chainOther[2].files[0].contents = 5;
	EXPECT_NE(Hash(chainOther, TheSdk()), Hash(chain, TheSdk()));
	// only client mods requiring each other: none shared, the fixed hash
	const std::vector<Member> looks {{.id = "grass", .online = 1, .required = {"habitat"}}, {.id = "habitat", .online = 1}};
	EXPECT_EQ(Hash(looks, TheSdk()), Hash({}, TheSdk()));
	// a requires naming a mod that is not on adds nothing
	auto missing = reader;
	missing[0].required.push_back("absent");
	EXPECT_EQ(Hash(missing, TheSdk()), Hash(reader, TheSdk()));
}

// A requires entry's id is its first word, before a space or a comparison
TEST(ModSetHash, ARequiresEntrysIdIsItsFirstWord)
{
	EXPECT_EQ(RequiredIdOf("habitat"), "habitat");
	EXPECT_EQ(RequiredIdOf("serapeum_library >= 1.0"), "serapeum_library");
	EXPECT_EQ(RequiredIdOf("  grass>=1.0 <2"), "grass");
	EXPECT_EQ(RequiredIdOf(""), "");
	EXPECT_EQ(RequiredIdOf("   "), "");
}
