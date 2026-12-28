/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ModManifest.h"

using namespace mod_loader;

TEST(ModManifest, TheEnabledListIsOneFolderALineAndWritesBackTheSame)
{
	const auto enabled = ParseEnabled("# switched on\r\nzeta\r\n\r\n alpha \r\n../outside\r\na/b\r\n.\r\n");
	EXPECT_EQ(enabled, (std::set<std::string> {"alpha", "zeta"}));
	EXPECT_EQ(WriteEnabled(enabled), "alpha\nzeta\n");
	EXPECT_EQ(ParseEnabled(WriteEnabled(enabled)), enabled);
	EXPECT_TRUE(ParseEnabled("").empty());
}

TEST(ModManifest, ASwitchWritesTheListWithOneFolderChangedAndNeverOverAListThatCouldNotBeRead)
{
	// a list that could not be read (a file held by another program): nothing to write, on or off, so no switch ever
	// empties it
	EXPECT_EQ(SwitchedEnabled(std::nullopt, "beach", true), std::nullopt);
	EXPECT_EQ(SwitchedEnabled(std::nullopt, "beach", false), std::nullopt);
	// no file yet: the one switched on
	EXPECT_EQ(SwitchedEnabled(std::string {}, "beach", true), std::optional<std::string>("beach\n"));
	// one off, the others kept
	EXPECT_EQ(SwitchedEnabled(std::string("alpha\nbeach\nzeta\n"), "beach", false),
	          std::optional<std::string>("alpha\nzeta\n"));
	// nothing changes: nothing to write
	EXPECT_EQ(SwitchedEnabled(std::string("alpha\n"), "alpha", true), std::nullopt);
	EXPECT_EQ(SwitchedEnabled(std::string("alpha\n"), "beach", false), std::nullopt);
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

TEST(ModManifest, AModIsItsIdsFolderAndReplacesFilesFromItsReplaceFolder)
{
	const Manifest manifest {.id = "greener_grass", .name = "Greener Grass"};
	EXPECT_EQ(ReplaceRoot("greener_grass"), "greener_grass/replace");
	EXPECT_TRUE(BelongsToFolder(manifest, "greener_grass"));
	EXPECT_FALSE(BelongsToFolder(manifest, "GreenerGrass"));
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

TEST(ModManifest, AModsFolderReportsWhatItHasNoPlaceFor)
{
	const std::vector<std::string> entries {"scripts", "settings.lua", "data.lua",  "control.lua", "zeta",    "assets",
	                                        "replace", "Assets",       "README.md", "INSTALL.md",  "mod.lua", "tests",
	                                        "text",    "preview.png",  "meshes",    "auto"};
	EXPECT_EQ(LayoutProblems(entries, std::nullopt),
	          (std::vector<std::string> {"unknown Assets, ignored", "unknown INSTALL.md, ignored", "unknown auto, ignored",
	                                     "unknown meshes, ignored",
	                                     "mod.lua: code goes in scripts/ (only settings.lua, data.lua and control.lua at the "
	                                     "root), ignored",
	                                     "unknown zeta, ignored"}));
	EXPECT_TRUE(LayoutProblems({}, std::pair<uint32_t, uint32_t> {256, 256}).empty());
	EXPECT_EQ(LayoutProblems({}, std::pair<uint32_t, uint32_t> {512, 256}),
	          (std::vector<std::string> {"preview.png is 512 x 256, not 256 x 256: shown scaled"}));
}

TEST(ModManifest, AModsOnlineRoleIsRequiredUnlessItsManifestSaysOtherwise)
{
	std::string error;
	EXPECT_EQ(ReadModTxt("id: p\nname: Pack\n", error)->online, OnlineRole::Required);
	EXPECT_EQ(ReadModTxt("id: p\nname: Pack\nonline: client\n", error)->online, OnlineRole::Client);
	EXPECT_EQ(ReadModTxt("id: p\nname: Pack\nonline: offline\n", error)->online, OnlineRole::Offline);
	// whether it said so, for the Mods tab, which names the role only then
	EXPECT_FALSE(ReadModTxt("id: p\nname: Pack\n", error)->onlineGiven);
	EXPECT_TRUE(ReadModTxt("id: p\nname: Pack\nonline: required\n", error)->onlineGiven);
	EXPECT_EQ(OnlineRoleNamed("client"), OnlineRole::Client);
	EXPECT_FALSE(OnlineRoleNamed("Client").has_value());
	EXPECT_EQ(NameOf(OnlineRole::Offline), "offline");
}

TEST(ModManifest, OnlyAModThatCannotChangePlayMayBeClient)
{
	// pictures, sounds and a land's painted habitat only, whatever the case of their extension
	EXPECT_TRUE(CannotTouchPlay("Data/Textures/grass.PNG"));
	EXPECT_TRUE(CannotTouchPlay("Audio/Sfx/thud.wav"));
	EXPECT_TRUE(CannotTouchPlay("Data/Landscape/1Norsegodland.habitat"));
	EXPECT_FALSE(CannotTouchPlay("Data/AllMeshes.g3d"));
	EXPECT_FALSE(CannotTouchPlay("Scripts/Land1.txt"));
	EXPECT_FALSE(CannotTouchPlay("Data/info.dat"));
	EXPECT_FALSE(CannotTouchPlay("noextension"));
	const std::vector<std::string> looks {"Data/Textures/a.png", "Audio/b.wav"};
	const std::vector<std::string> meshes {"Data/Textures/a.png", "Data/AllMeshes.g3d"};
	EXPECT_FALSE(RoleRefusal(false, true, true, meshes).has_value());
	EXPECT_FALSE(RoleRefusal(true, true, false, looks).has_value());
	EXPECT_FALSE(RoleRefusal(true, false, true, looks).has_value());
	EXPECT_EQ(RoleRefusal(true, true, true, {}), (ModRefusal {.kind = ModRefusalKind::ClientChangesPlay}));
	EXPECT_EQ(ModRefusalText(*RoleRefusal(true, true, true, {})),
	          "it says online client, but it changes play (affects: play, or no affects line)");
	EXPECT_EQ(RoleRefusal(true, false, true, meshes),
	          (ModRefusal {.kind = ModRefusalKind::ClientReplaces, .detail = "Data/AllMeshes.g3d"}));
	EXPECT_EQ(ModRefusalText(*RoleRefusal(true, false, true, meshes)),
	          "it says online client, but it replaces Data/AllMeshes.g3d, which can change play (only pictures and sounds "
	          "can be client)");
}

TEST(ModManifest, AnSdkModTxtNamesItsModInKeyAndValueLines)
{
	std::string error;
	const auto manifest = ReadModTxt("# the mod's manifest\r\n"
	                                 "id: greener_grass\r\n"
	                                 "name:  Greener Grass \r\n"
	                                 "description: Grass on the green land,\r\n"
	                                 "  drawn by its ground.\r\n"
	                                 "\r\n"
	                                 "\tAnd thicker near water.\r\n"
	                                 "version: 1.2.0\r\n"
	                                 "author: Someone\r\n"
	                                 "api: 1\r\n"
	                                 "requires: grass >= 1.0, render_plus\r\n"
	                                 "load_after: other_trees\r\n"
	                                 "load_before:\r\n"
	                                 "affects: look\r\n"
	                                 "online: client\r\n"
	                                 "website: https://example.org/greener\r\n"
	                                 "license: GPL-3.0\r\n",
	                                 error);
	ASSERT_TRUE(manifest.has_value()) << error;
	EXPECT_EQ(manifest->id, "greener_grass");
	EXPECT_EQ(manifest->name, "Greener Grass");
	EXPECT_EQ(manifest->description, "Grass on the green land, drawn by its ground. And thicker near water.");
	EXPECT_EQ(manifest->version, "1.2.0");
	EXPECT_EQ(manifest->author, "Someone");
	EXPECT_EQ(manifest->api, 1);
	EXPECT_EQ(manifest->requiredMods, (std::vector<std::string> {"grass >= 1.0", "render_plus"}));
	EXPECT_EQ(manifest->loadAfter, (std::vector<std::string> {"other_trees"}));
	EXPECT_TRUE(manifest->loadBefore.empty());
	EXPECT_FALSE(manifest->affectsPlay);
	EXPECT_EQ(manifest->online, OnlineRole::Client);
	EXPECT_EQ(manifest->website, "https://example.org/greener");
	EXPECT_EQ(manifest->license, "GPL-3.0");
	EXPECT_TRUE(manifest->warnings.empty());
}

TEST(ModManifest, AnSdkModTxtLeftShortTakesTheDefaults)
{
	std::string error;
	const auto manifest = ReadModTxt("id: tiny\nname: Tiny\ncolour: blue\n", error);
	ASSERT_TRUE(manifest.has_value()) << error;
	EXPECT_EQ(manifest->api, 0);
	EXPECT_TRUE(manifest->affectsPlay);
	EXPECT_EQ(manifest->online, OnlineRole::Required);
	EXPECT_TRUE(manifest->requiredMods.empty());
	EXPECT_EQ(manifest->warnings, (std::vector<std::string> {"mod.txt line 3: unknown key colour, ignored"}));
	EXPECT_TRUE(ReadModTxt("id: a\nname: A\naffects: play\n", error)->affectsPlay);
	EXPECT_FALSE(ReadModTxt("id: a\nname: A\naffects: look\n", error)->affectsPlay);
}

TEST(ModManifest, AnSdkModTxtOfTheWrongFormIsRefusedWithWhy)
{
	const auto refusal = [](std::string_view text) {
		std::string error;
		EXPECT_FALSE(ReadModTxt(text, error).has_value()) << text;
		return error;
	};
	EXPECT_EQ(refusal("name: No id\n"), "mod.txt: no id line (id: lower case letters, digits and _, the folder's name)");
	EXPECT_EQ(refusal("id: Upper\nname: U\n"), "mod.txt: the id must be lower case letters, digits and _, not \"Upper\"");
	EXPECT_EQ(refusal("id: nameless\n"), "mod.txt: no name line (name: the mod's name as players see it)");
	EXPECT_EQ(refusal("id: a\nname: A\nid: b\n"), "mod.txt line 3: id is given twice");
	EXPECT_EQ(refusal("id: a\nname: A\napi: one\n"), "mod.txt line 3: api must be a whole number from 1, not \"one\"");
	EXPECT_EQ(refusal("id: a\nname: A\napi: 0\n"), "mod.txt line 3: api must be a whole number from 1, not \"0\"");
	EXPECT_EQ(refusal("id: a\nname: A\naffects: maybe\n"), "mod.txt line 3: affects must be look or play, not \"maybe\"");
	EXPECT_EQ(refusal("id: a\nname: A\nonline: sometimes\n"),
	          "mod.txt line 3: online must be required, client or offline, not \"sometimes\"");
	EXPECT_EQ(refusal("id: a\nname: A\njust words\n"),
	          "mod.txt line 3: must be \"key: value\" (a key of lower case letters and _, a colon, its value)");
	EXPECT_EQ(refusal("  indented first\nid: a\n"), "mod.txt line 1: indented, but no key comes before it");
}

TEST(ModManifest, AModsFolderHasAPlaceForEachOfItsParts)
{
	const std::vector<std::string> entries = {"mod.txt", "settings.lua", "data.lua", "control.lua", "scripts",  "assets",
	                                          "replace", "text",         "tests",    "preview.png", "README.md"};
	EXPECT_TRUE(LayoutProblems(entries, std::nullopt).empty());
	// the game's cache of a retexture mod's compressed pictures, and the Serapeum Library's shaders
	const std::vector<std::string> made = {"mod.txt", "cache", "shaders"};
	EXPECT_TRUE(LayoutProblems(made, std::nullopt).empty());
}

TEST(ModManifest, CodeHasOnePlaceAndEachFolderItsKindsOfFile)
{
	const std::vector<std::string> entries {"settings.lua", "data.lua", "control.lua", "helpers.lua", "scripts"};
	EXPECT_EQ(LayoutProblems(entries, std::nullopt),
	          (std::vector<std::string> {
	              "helpers.lua: code goes in scripts/ (only settings.lua, data.lua and control.lua at the root), ignored"}));
	const std::vector<std::string> files {"assets/leaf.PNG",           "scripts/kinds.lua",      "assets/fern.fbx",
	                                      "scripts/notes.txt",         "assets/deep/fern.glb",   "assets/leaf.jpg",
	                                      "assets/wind.mp3",           "assets/Moving_Bees.gif", "assets/cart/catalog.json",
	                                      "assets/land_1/Catalog.TSV", "tests/kinds.lua",        "tests/notes.md"};
	EXPECT_EQ(FolderFileProblems(files),
	          (std::vector<std::string> {
	              "assets/fern.fbx is not a .png, .gif, .glb, .json, .mp3 or .tsv file, which assets/ holds; ignored",
	              "assets/leaf.jpg is not a .png, .gif, .glb, .json, .mp3 or .tsv file, which assets/ holds; ignored",
	              "scripts/notes.txt is not a .lua file, which scripts/ holds; ignored",
	              "tests/notes.md is not a .lua file, which tests/ holds; ignored"}));
	EXPECT_TRUE(FolderFileProblems({}).empty());
}

TEST(ModManifest, AModSaysWhetherItIsALibrary)
{
	std::string error;
	const auto manifest = ReadModTxt("id: serapeum_library\nname: Serapeum Library\nlibrary: yes\n", error);
	ASSERT_TRUE(manifest.has_value()) << error;
	EXPECT_TRUE(manifest->library);
	EXPECT_FALSE(ReadModTxt("id: a\nname: A\n", error)->library);
	// a key the manifest doesn't know: a warning, the mod still read
	const auto unknown = ReadModTxt("id: a\nname: A\nflavour: grass\n", error);
	ASSERT_TRUE(unknown.has_value()) << error;
	EXPECT_NE(std::ranges::find(unknown->warnings, "mod.txt line 3: unknown key flavour, ignored"), unknown->warnings.end());
	EXPECT_FALSE(ReadModTxt("id: a\nname: A\nlibrary: maybe\n", error).has_value());
	EXPECT_EQ(error, "mod.txt line 3: library must be yes or no, not \"maybe\"");
}

