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
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoaderStatus.h"
#include "ModSdk/ModSdkScripts.h"
#include "ModStateFile.h"

using namespace openblack::mod_state;

namespace
{
File Sample()
{
	return File {
	    .world = 0x1234abcdULL,
	    .mods = {{"econ_core", "1.2.0"}, {"econ_trade", "0.1 beta"}},
	    .records = {{.mod = "econ_trade", .key = "routes", .kind = k_ModSdkInteger, .number = 3},
	                {.mod = "econ_core", .key = "name", .kind = k_ModSdkText, .text = "a\\b\nc"},
	                {.mod = "econ_core", .key = "day", .kind = k_ModSdkInteger, .number = -42},
	                {.mod = "econ_core", .key = "on", .kind = k_ModSdkBoolean, .number = 1}},
	    .components = {{.id = "econ_core:house",
	                    .fields = {"level", "meals"},
	                    .values = {{.object = 9, .fields = {2, 5}}, {.object = 4, .fields = {1, 0}}}},
	                   {.id = "econ_core:clock", .fields = {"day"}, .values = {{.object = 1, .fields = {7}}}}},
	    .settings = {{.mod = "grass", .name = "wild_herds", .value = 1}, {.mod = "econ_core", .name = "level", .value = 3}},
	};
}
} // namespace

TEST(ModStateFile, AStateWritesInAFixedOrderAndReadsBackTheSame)
{
	const auto text = Write(Sample());
	EXPECT_EQ(text, "openblack mod state 1\n"
	                "world 1234abcd\n"
	                "mod econ_core 1.2.0\n"
	                "mod econ_trade 0.1 beta\n"
	                "record econ_core day integer -42\n"
	                "record econ_core name text a\\\\b\\nc\n"
	                "record econ_core on boolean 1\n"
	                "record econ_trade routes integer 3\n"
	                "setting econ_core level 3\n"
	                "setting grass wild_herds 1\n"
	                "component econ_core:clock day\n"
	                "value econ_core:clock 1 7\n"
	                "component econ_core:house level meals\n"
	                "value econ_core:house 4 1 0\n"
	                "value econ_core:house 9 2 5\n");
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(Write(*read), text);
	EXPECT_EQ(read->records.at(1).text, "a\\b\nc");
	EXPECT_EQ(read->mods.at(1).second, "0.1 beta");
}

TEST(ModStateFile, WhatIsNotASideFileDoesNotRead)
{
	EXPECT_FALSE(Read("").has_value());
	EXPECT_FALSE(Read("another file\n").has_value());
	EXPECT_FALSE(Read("openblack mod state 1\nworld xyz\n").has_value());
	EXPECT_FALSE(Read("openblack mod state 1\nrecord m k integer one\n").has_value());
	EXPECT_FALSE(Read("openblack mod state 1\nvalue m:c 1 2\n").has_value());
	EXPECT_FALSE(Read("openblack mod state 1\ncomponent m:c a b\nvalue m:c 1 2\n").has_value());
	EXPECT_FALSE(Read("openblack mod state 1\nsomething else\n").has_value());
	EXPECT_TRUE(Read("openblack mod state 1\r\nworld 0\r\n").has_value());
}

TEST(ModStateFile, TheWorldsHashLeavesOutItsLoadsCounter)
{
	const std::vector<uint8_t> saved {0, 0, 0, 0, 1, 2, 3};
	const std::vector<uint8_t> loading {1, 0, 0, 0, 1, 2, 3};
	const std::vector<uint8_t> other {0, 0, 0, 0, 1, 2, 4};
	EXPECT_EQ(WorldHash(saved), WorldHash(loading));
	EXPECT_NE(WorldHash(saved), WorldHash(other));
}

TEST(ModStateFile, TheThingsAttachedAreKeptWithTheirLivingsAndOffsets)
{
	const File file {.world = 7,
	                 .attached = {{.object = 9, .mod = "carts", .living = 4, .across = -1500, .ahead = 2000},
	                              {.object = 3, .mod = "carts", .living = 5, .across = 0, .ahead = -2500}}};
	const auto text = Write(file);
	EXPECT_NE(text.find("attached 3 carts 5 0 -2500\nattached 9 carts 4 -1500 2000\n"), std::string::npos);
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	ASSERT_EQ(read->attached.size(), 2u);
	EXPECT_EQ(read->attached[0], (Attached {.object = 3, .mod = "carts", .living = 5, .across = 0, .ahead = -2500}));
	EXPECT_EQ(read->attached[1], (Attached {.object = 9, .mod = "carts", .living = 4, .across = -1500, .ahead = 2000}));
	EXPECT_FALSE(Read(std::string("openblack mod state 1\nattached 3 carts 5 x 0\n")).has_value());
}

TEST(ModStateFile, TheThingsOfVariantsAreKeptByTheirNumbersInOrder)
{
	const File file {.world = 7, .variants = {{.object = 12, .id = "herds:boar"}, {.object = 3, .id = "herds:boar"}}};
	const auto text = Write(file);
	EXPECT_NE(text.find("variant 3 herds:boar\nvariant 12 herds:boar\n"), std::string::npos);
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	ASSERT_EQ(read->variants.size(), 2u);
	EXPECT_EQ(read->variants[0], (Variant {.object = 3, .id = "herds:boar"}));
	EXPECT_EQ(read->variants[1], (Variant {.object = 12, .id = "herds:boar"}));
	EXPECT_FALSE(Read(std::string("openblack mod state 1\nvariant x herds:boar\n")).has_value());
	EXPECT_FALSE(Read(std::string("openblack mod state 1\nvariant 3\n")).has_value());
	// a variant's thing of its own size keeps it, written only when it is not its base's
	const File sized {.world = 7,
	                  .variants = {{.object = 5, .id = "herds:boar", .size = 1240}, {.object = 6, .id = "herds:boar"}}};
	const auto sizedText = Write(sized);
	EXPECT_NE(sizedText.find("variant 5 herds:boar 1240\nvariant 6 herds:boar\n"), std::string::npos);
	const auto again = Read(sizedText);
	ASSERT_TRUE(again.has_value());
	ASSERT_EQ(again->variants.size(), 2u);
	EXPECT_EQ(again->variants[0], (Variant {.object = 5, .id = "herds:boar", .size = 1240}));
	EXPECT_EQ(again->variants[1].size, 1000u);
	EXPECT_FALSE(Read(std::string("openblack mod state 1\nvariant 3 herds:boar big\n")).has_value());
}

TEST(ModStateFile, AThingsChoicesOfItsModelAreKeptByItsNumber)
{
	const File file {.world = 7,
	                 .choices = {{.object = 5, .slot = false, .part = "Roof_Fabric", .choice = "Roof_Celtic"},
	                             {.object = 5, .slot = true, .part = "Place_1", .choice = ""},
	                             {.object = 2, .slot = true, .part = "Place_1", .choice = "Chest_A_P1"}}};
	const auto text = Write(file);
	EXPECT_NE(text.find("slot 2 Place_1 Chest_A_P1\nslot 5 Place_1 -\nmaterial 5 Roof_Fabric Roof_Celtic\n"),
	          std::string::npos);
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	ASSERT_EQ(read->choices.size(), 3u);
	EXPECT_EQ(read->choices[1], (ModelChoice {.object = 5, .slot = true, .part = "Place_1", .choice = ""}));
	EXPECT_EQ(read->choices[2], (ModelChoice {.object = 5, .slot = false, .part = "Roof_Fabric", .choice = "Roof_Celtic"}));
}

TEST(ModStateFile, TheThingsTheModsSentAreKeptByTheirNumbersWithTheirArrival)
{
	const File file {.world = 7,
	                 .sent = {{.object = 9, .mod = "trade", .arrived = true}, {.object = 4, .mod = "trade", .arrived = false}}};
	const auto text = Write(file);
	EXPECT_NE(text.find("sent 4 trade 0\nsent 9 trade 1\n"), std::string::npos);
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(read->sent, (std::vector<Sent> {{.object = 4, .mod = "trade", .arrived = false},
	                                          {.object = 9, .mod = "trade", .arrived = true}}));
	EXPECT_FALSE(Read("openblack mod state 1\nworld 7\nsent 4 trade 2\n").has_value());
}

TEST(ModStateFile, TheThingsOwnersAreKeptByBothTheirNumbers)
{
	const File file {.world = 7,
	                 .owners = {{.object = 9, .mod = "herds", .owner = 3}, {.object = 4, .mod = "herds", .owner = 3}}};
	const auto text = Write(file);
	EXPECT_NE(text.find("owner 4 herds 3\nowner 9 herds 3\n"), std::string::npos);
	const auto read = Read(text);
	ASSERT_TRUE(read.has_value());
	EXPECT_EQ(read->owners,
	          (std::vector<Owner> {{.object = 4, .mod = "herds", .owner = 3}, {.object = 9, .mod = "herds", .owner = 3}}));
	EXPECT_FALSE(Read("openblack mod state 1\nworld 7\nowner 4 herds\n").has_value());
}

TEST(ModStateFile, ASavesModsAreItsSideFilesWhenItBelongsToTheWorldFile)
{
	const auto text = Write(Sample());
	EXPECT_EQ(SavedMods(text, 0x1234abcdULL), (std::vector<ModEntry> {{"econ_core", "1.2.0"}, {"econ_trade", "0.1 beta"}}));
	EXPECT_TRUE(SavedMods(text, 0x99ULL).empty());
	EXPECT_TRUE(SavedMods(std::nullopt, 0x1234abcdULL).empty());
	EXPECT_TRUE(SavedMods("not a side file", 0x1234abcdULL).empty());
}

TEST(ModStateFile, TheModsOfASaveAndTheGameDifferByWhatIsMissingAddedOrChanged)
{
	EXPECT_TRUE(ModListDifferences({}, {}).empty());
	EXPECT_TRUE(ModListDifferences({{"grass", "1.0"}, {"boar", "2"}}, {{"boar", "2"}, {"grass", "1.0"}}).empty());
	EXPECT_EQ(
	    ModListDifferences({{"grass", "1.0"}, {"boar", "2"}, {"old", "0.1"}}, {{"grass", "1.1"}, {"boar", "2"}, {"new", "3"}}),
	    (std::vector<std::string> {"changed: grass 1.0 -> 1.1", "added: new 3", "missing: old 0.1"}));
	EXPECT_EQ(ModListDifferences({}, {{"grass", "1.0"}}), (std::vector<std::string> {"added: grass 1.0"}));
	EXPECT_EQ(ModListDifferences({{"grass", "1.0"}}, {}), (std::vector<std::string> {"missing: grass 1.0"}));
}

