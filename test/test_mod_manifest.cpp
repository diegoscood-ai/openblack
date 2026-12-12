/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ModManifest.h"

using namespace mod_loader;

TEST(ModManifest, AManifestNamesItsModVersionAndAuthor)
{
	const auto manifest = ParseManifest("# a sample mod\r\nformat: 1\r\nname:  Greener Grass \r\nversion: 1.2\r\n"
	                                    "author: Someone\r\nhomepage: ignored for now\r\n");
	ASSERT_TRUE(manifest.has_value());
	EXPECT_EQ(manifest->name, "Greener Grass");
	EXPECT_EQ(manifest->version, "1.2");
	EXPECT_EQ(manifest->author, "Someone");
}

TEST(ModManifest, VersionAndAuthorMayBeMissingAndTheFirstValueOfAKeyStays)
{
	const auto manifest = ParseManifest("format: 1\nname: First\nname: Second\n");
	ASSERT_TRUE(manifest.has_value());
	EXPECT_EQ(manifest->name, "First");
	EXPECT_TRUE(manifest->version.empty());
	EXPECT_TRUE(manifest->author.empty());
}

TEST(ModManifest, WithoutTheFormatFirstOrANameItIsNoMod)
{
	EXPECT_FALSE(ParseManifest("").has_value());
	EXPECT_FALSE(ParseManifest("name: No format\n").has_value());
	EXPECT_FALSE(ParseManifest("name: Format second\nformat: 1\n").has_value());
	EXPECT_FALSE(ParseManifest("format: 2\nname: A later format\n").has_value());
	EXPECT_FALSE(ParseManifest("format: 1 beta\nname: Not a number\n").has_value());
	EXPECT_FALSE(ParseManifest("format: 1\nversion: 1.0\n").has_value());
	EXPECT_FALSE(ParseManifest("format: 1\nname:\n").has_value());
	EXPECT_FALSE(ParseManifest("not a key\nformat: 1\nname: Junk first\n").has_value());
}

TEST(ModManifest, TheEnabledListIsOneFolderALineAndWritesBackTheSame)
{
	const auto enabled = ParseEnabled("# switched on\r\nzeta\r\n\r\n alpha \r\n../outside\r\na/b\r\n.\r\n");
	EXPECT_EQ(enabled, (std::set<std::string> {"alpha", "zeta"}));
	EXPECT_EQ(WriteEnabled(enabled), "alpha\nzeta\n");
	EXPECT_EQ(ParseEnabled(WriteEnabled(enabled)), enabled);
	EXPECT_TRUE(ParseEnabled("").empty());
}

TEST(ModManifest, AModFolderNameIsOneFolderOfTheModsFolder)
{
	EXPECT_TRUE(IsModFolderName("GreenerGrass"));
	EXPECT_FALSE(IsModFolderName(""));
	EXPECT_FALSE(IsModFolderName("."));
	EXPECT_FALSE(IsModFolderName(".."));
	EXPECT_FALSE(IsModFolderName("a/b"));
	EXPECT_FALSE(IsModFolderName("a\\b"));
}

TEST(ModManifest, AModTxtOfAnotherFormatThanOneIsNoMod)
{
	EXPECT_FALSE(ParseManifest("format: 2\nid: greener_grass\nname: Greener Grass\n").has_value());
}

TEST(ModManifest, AModLuaModIsItsIdsFolderAndReplacesFilesFromItsOverrideFolder)
{
	const Manifest manifest {.format = k_ManifestFormat, .id = "greener_grass", .name = "Greener Grass"};
	EXPECT_EQ(OverrideRoot(manifest, "greener_grass"), "greener_grass/override");
	EXPECT_TRUE(BelongsToFolder(manifest, "greener_grass"));
	EXPECT_FALSE(BelongsToFolder(manifest, "GreenerGrass"));
}

TEST(ModManifest, AFormatOneManifestIsAFlatDataModOfItsFolder)
{
	const auto manifest = ParseManifest("format: 1\nname: Flat\n");
	ASSERT_TRUE(manifest.has_value());
	EXPECT_EQ(manifest->format, 1);
	EXPECT_TRUE(manifest->id.empty());
	EXPECT_TRUE(BelongsToFolder(*manifest, "AnyName"));
	EXPECT_EQ(OverrideRoot(*manifest, "AnyName"), "AnyName");
}

TEST(ModManifest, AModIdIsLowerCaseLettersDigitsAndUnderscores)
{
	EXPECT_TRUE(IsModId("a"));
	EXPECT_TRUE(IsModId("example_oak_mesh2"));
	EXPECT_FALSE(IsModId(""));
	EXPECT_FALSE(IsModId("Example"));
	EXPECT_FALSE(IsModId("a.b"));
	EXPECT_FALSE(IsModId("a b"));
	EXPECT_FALSE(IsModId("a:b"));
}

TEST(ModManifest, APngsSizeIsReadFromItsHeader)
{
	std::array<uint8_t, 24> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13,
	                               'I',  'H', 'D', 'R', 0,    1,    0,    0,    0, 0, 0, 128};
	const auto size = PngSize(png);
	ASSERT_TRUE(size.has_value());
	EXPECT_EQ(size->first, 65536u);
	EXPECT_EQ(size->second, 128u);
	EXPECT_FALSE(PngSize(std::span<const uint8_t>(png).first(20)).has_value());
	png[1] = 'J';
	EXPECT_FALSE(PngSize(png).has_value());
}

TEST(ModManifest, AFormatTwoFolderReportsWhatItHasNoPlaceFor)
{
	const std::optional<Manifest> modern = Manifest {.format = k_ManifestFormat, .id = "m", .name = "M"};
	const std::vector<std::string> entries {"scripts",  "mod.lua", "data.lua",  "control.lua", "zeta",
	                                        "override", "Assets",  "README.md", "INSTALL.md",  "preview.png"};
	EXPECT_EQ(LayoutProblems(*modern, entries, std::nullopt),
	          (std::vector<std::string> {"unknown Assets, ignored", "unknown zeta, ignored"}));
	EXPECT_TRUE(LayoutProblems(*modern, {}, std::pair<uint32_t, uint32_t> {256, 256}).empty());
	EXPECT_EQ(LayoutProblems(*modern, {}, std::pair<uint32_t, uint32_t> {512, 256}),
	          (std::vector<std::string> {"preview.png is 512 x 256, not 256 x 256: shown scaled"}));
	const auto flat = ParseManifest("format: 1\nname: F\n");
	ASSERT_TRUE(flat.has_value());
	EXPECT_TRUE(LayoutProblems(*flat, entries, std::pair<uint32_t, uint32_t> {1, 1}).empty());
}

TEST(ModManifest, AModsOnlineRoleIsRequiredUnlessItsManifestSaysOtherwise)
{
	EXPECT_EQ(ParseManifest("format: 1\nname: Pack\n")->online, OnlineRole::Required);
	EXPECT_EQ(ParseManifest("format: 1\nname: Pack\nonline: client\n")->online, OnlineRole::Client);
	EXPECT_EQ(ParseManifest("format: 1\nname: Pack\nonline: offline\n")->online, OnlineRole::Offline);
	const auto odd = ParseManifest("format: 1\nname: Pack\nonline: sometimes\n");
	ASSERT_TRUE(odd.has_value());
	EXPECT_EQ(odd->online, OnlineRole::Required);
	EXPECT_EQ(odd->warnings, (std::vector<std::string> {"mod.txt: online sometimes is not required, client or offline: "
	                                                    "taken as required"}));
	EXPECT_EQ(OnlineRoleNamed("client"), OnlineRole::Client);
	EXPECT_FALSE(OnlineRoleNamed("Client").has_value());
	EXPECT_EQ(NameOf(OnlineRole::Offline), "offline");
}

TEST(ModManifest, OnlyAModThatCannotChangePlayMayBeClient)
{
	// pictures and sounds only, whatever the case of their extension
	EXPECT_TRUE(CannotTouchPlay("Data/Textures/grass.PNG"));
	EXPECT_TRUE(CannotTouchPlay("Audio/Sfx/thud.wav"));
	EXPECT_FALSE(CannotTouchPlay("Data/AllMeshes.g3d"));
	EXPECT_FALSE(CannotTouchPlay("Scripts/Land1.txt"));
	EXPECT_FALSE(CannotTouchPlay("Data/info.dat"));
	EXPECT_FALSE(CannotTouchPlay("noextension"));
	const std::vector<std::string> looks {"Data/Textures/a.png", "Audio/b.wav"};
	const std::vector<std::string> meshes {"Data/Textures/a.png", "Data/AllMeshes.g3d"};
	EXPECT_FALSE(RoleRefusal(false, true, true, meshes).has_value());
	EXPECT_FALSE(RoleRefusal(true, true, false, looks).has_value());
	EXPECT_FALSE(RoleRefusal(true, false, true, looks).has_value());
	EXPECT_EQ(RoleRefusal(true, true, true, {}),
	          std::optional<std::string>("it says online client, but it changes play (changes_play is not false)"));
	EXPECT_EQ(RoleRefusal(true, false, true, meshes),
	          std::optional<std::string>("it says online client, but it overrides Data/AllMeshes.g3d, which can change play "
	                                     "(only pictures and sounds can be client)"));
}
