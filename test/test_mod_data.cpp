/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "InfoConstants.h"
#include "ModData.h"

using namespace openblack;
using namespace openblack::mod_data;

namespace
{
void Name(std::array<char, 0x30>& debugString, std::string_view name)
{
	debugString.fill('\0');
	std::ranges::copy(name, debugString.begin());
}

/// Tables made in the test, a few rows named as info.dat names them
std::unique_ptr<InfoConstants> Tables()
{
	auto info = std::make_unique<InfoConstants>();
	Name(info->animal[3].debugString, "Pig");
	info->animal[3].maxFlockSize = 10;
	info->animal[3].hunger = 7;
	Name(info->animal[5].debugString, "Cow");
	Name(info->tree[2].debugString, "Oak Tree");
	info->tree[2].maxSize = 1.0f;
	Name(info->abode[4].debugString, "ABODE_A");
	Name(static_cast<GObjectInfo&>(info->abode[4]).debugString, "Celtic Hut");
	info->abode[4].startFood = 100;
	return info;
}
} // namespace

TEST(ModData, ARowIsNamedByItsNameSpacesAsUnderscoresWithoutCase)
{
	const auto info = Tables();
	EXPECT_EQ(RowOf(*info, "animal", "base:Pig"), 3u);
	EXPECT_EQ(RowOf(*info, "animal", "base:pig"), 3u);
	EXPECT_EQ(RowOf(*info, "tree", "base:Oak_Tree"), 2u);
	// an abode is named by the object's name, not by its own
	EXPECT_EQ(RowOf(*info, "abode", "base:Celtic_Hut"), 4u);
	EXPECT_FALSE(RowOf(*info, "abode", "base:ABODE_A").has_value());
	EXPECT_FALSE(RowOf(*info, "animal", "Pig").has_value());
	EXPECT_FALSE(RowOf(*info, "animal", "base:Pi").has_value());
	EXPECT_FALSE(RowOf(*info, "animal", "base:").has_value());
	EXPECT_FALSE(RowOf(*info, "villager", "base:Pig").has_value());
}

TEST(ModData, EditsAreWrittenIntoTheRowsTheLaterModWinning)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "a", .table = "animal", .row = "base:Pig", .field = "max_flock_size", .value = 6},
	    {.mod = "b", .table = "animal", .row = "base:Pig", .field = "max_flock_size", .value = 8},
	    {.mod = "a", .table = "tree", .row = "base:Oak_Tree", .field = "max_size", .value = 1400},
	    {.mod = "a", .table = "abode", .row = "base:Celtic_Hut", .field = "start_food", .value = 250},
	};
	const auto applied = Apply(*info, entries);
	EXPECT_TRUE(applied.errors.empty());
	EXPECT_TRUE(applied.variants.empty());
	EXPECT_EQ(info->animal[3].maxFlockSize, 8u);
	EXPECT_EQ(info->animal[3].hunger, 7u);
	EXPECT_FLOAT_EQ(info->tree[2].maxSize, 1.4f);
	EXPECT_EQ(info->abode[4].startFood, 250u);
}

TEST(ModData, WhatDoesNotApplyIsSaidAndLeavesTheTablesAsTheyWere)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "a", .table = "animal", .row = "base:Unicorn", .field = "hunger", .value = 1},
	    {.mod = "a", .table = "animal", .row = "base:Pig", .field = "colour", .value = 1},
	    {.mod = "a", .table = "animal", .row = "base:Pig", .field = "hunger", .value = -1},
	    {.mod = "a", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "colour", .value = 1},
	};
	const auto applied = Apply(*info, entries);
	ASSERT_EQ(applied.errors.size(), 4u);
	EXPECT_EQ(applied.errors[0], "a: data.animal: no row base:Unicorn");
	EXPECT_EQ(info->animal[3].hunger, 7u);
	EXPECT_TRUE(applied.variants.empty());
}

TEST(ModData, AVariantIsKeptWithItsBaseRowAndItsFieldsAndTheTablesStayAsTheyWere)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "max_flock_size", .value = 6},
	    {.mod = "herds", .table = "tree", .row = "herds:sapling", .base = "base:Oak_Tree"},
	    {.mod = "later", .table = "tree", .row = "herds:sapling", .base = "base:Oak_Tree"},
	    {.mod = "later", .table = "tree", .row = "herds:sapling", .base = "base:Oak_Tree", .field = "min_size", .value = 200},
	};
	const auto applied = Apply(*info, entries);
	EXPECT_TRUE(applied.errors.empty());
	ASSERT_EQ(applied.variants.size(), 2u);
	EXPECT_EQ(applied.variants[0].id, "herds:boar");
	EXPECT_EQ(applied.variants[0].baseRow, 3u);
	EXPECT_EQ(applied.variants[0].fields, (std::vector<std::pair<std::string, int64_t>> {{"max_flock_size", 6}}));
	// the later mod's variant of the same id takes its place
	EXPECT_EQ(applied.variants[1].mod, "later");
	EXPECT_EQ(applied.variants[1].baseRow, 2u);
	EXPECT_EQ(applied.variants[1].fields, (std::vector<std::pair<std::string, int64_t>> {{"min_size", 200}}));
	EXPECT_EQ(info->animal[3].maxFlockSize, 10u);
}

TEST(ModData, EachTableHasItsListOfFields)
{
	EXPECT_EQ(FieldsOf("animal").size(), 6u);
	EXPECT_EQ(FieldsOf("abode").size(), 4u);
	EXPECT_EQ(FieldsOf("tree").size(), 3u);
	EXPECT_TRUE(FieldsOf("creature").empty());
}

TEST(ModData, AnAnimalVariantsRowIsItsBaseWithItsFieldsAndABadValueIsSaid)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "hunger", .value = 2},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "max_flock_size", .value = -3},
	};
	const auto applied = Apply(*info, entries);
	ASSERT_EQ(applied.errors.size(), 1u);
	ASSERT_EQ(applied.variants.size(), 1u);
	const auto row = AnimalRow(*info, applied.variants[0]);
	EXPECT_EQ(row.hunger, 2u);
	EXPECT_EQ(row.maxFlockSize, 10u);
	EXPECT_EQ(info->animal[3].hunger, 7u);
}

TEST(ModData, VariantsKeepTheirPlacesThroughADataStageAppliedAgain)
{
	const std::vector<Variant> previous = {{.mod = "a", .id = "a:boar", .table = "animal", .baseRow = 3},
	                                       {.mod = "a", .id = "a:calf", .table = "animal", .baseRow = 5}};
	const std::vector<Variant> made = {
	    {.mod = "b", .id = "b:lamb", .table = "animal", .baseRow = 4},
	    {.mod = "a", .id = "a:calf", .table = "animal", .baseRow = 5, .fields = {{"hunger", 2}}}};
	const auto kept = KeepPlaces(previous, made);
	ASSERT_EQ(kept.size(), 3u);
	EXPECT_EQ(kept[0].id, "a:boar");
	EXPECT_FALSE(kept[0].current);
	EXPECT_EQ(kept[1].id, "a:calf");
	EXPECT_TRUE(kept[1].current);
	EXPECT_EQ(kept[1].fields.size(), 1u);
	EXPECT_EQ(kept[2].id, "b:lamb");
	EXPECT_TRUE(kept[2].current);
	EXPECT_TRUE(KeepPlaces({}, {}).empty());
}

TEST(ModData, AnAnimalVariantGivesItsMeshOfItsOwnModAndItsName)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "mesh", .text = "assets/boar"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "name", .text = "Boar"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "mesh", .text = "../boar"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "mesh", .value = 3},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "hunger", .text = "lots"},
	    {.mod = "herds", .table = "animal", .row = "base:Pig", .field = "name", .text = "Hog"},
	};
	const auto applied = Apply(*info, entries);
	ASSERT_EQ(applied.variants.size(), 1u);
	EXPECT_EQ(applied.variants[0].mesh, "herds:assets/boar");
	EXPECT_EQ(applied.variants[0].name, "Boar");
	EXPECT_TRUE(applied.variants[0].fields.empty());
	// a mesh not of assets/, a mesh as a number, a number as a text, and an original row's name
	EXPECT_EQ(applied.errors.size(), 4u);
	EXPECT_EQ(TextFieldsOf("animal").size(), 2u);
	EXPECT_TRUE(TextFieldsOf("tree").empty());
}

TEST(ModData, ABuildingVariantGivesItsMeshOfItsOwnModAndItsName)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "huts", .table = "abode", .row = "huts:longhut", .base = "base:Celtic_Hut"},
	    {.mod = "huts",
	     .table = "abode",
	     .row = "huts:longhut",
	     .base = "base:Celtic_Hut",
	     .field = "mesh",
	     .text = "assets/longhut"},
	    {.mod = "huts",
	     .table = "abode",
	     .row = "huts:longhut",
	     .base = "base:Celtic_Hut",
	     .field = "name",
	     .text = "Long hut"},
	    {.mod = "huts",
	     .table = "abode",
	     .row = "huts:longhut",
	     .base = "base:Celtic_Hut",
	     .field = "mesh",
	     .text = "../longhut"},
	};
	const auto applied = Apply(*info, entries);
	ASSERT_EQ(applied.variants.size(), 1u);
	EXPECT_EQ(applied.variants[0].table, "abode");
	EXPECT_EQ(applied.variants[0].baseRow, 4u);
	EXPECT_EQ(applied.variants[0].mesh, "huts:assets/longhut");
	EXPECT_EQ(applied.variants[0].name, "Long hut");
	EXPECT_EQ(applied.errors.size(), 1u);
	EXPECT_EQ(TextFieldsOf("abode").size(), 2u);
}

TEST(ModData, AnAnimalVariantsTraitsAreKeptCheckedAndTheRowsAreWrittenIn)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "fears_humans", .value = 1},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "herd_size", .value = 4},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "flee_distance", .value = 0},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "herd", .value = 2},
	    {.mod = "herds", .table = "animal", .row = "base:Pig", .field = "fears_humans", .value = 1},
	    {.mod = "herds", .table = "animal", .row = "herds:lone", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:lone", .base = "base:Pig", .field = "herd", .value = 0},
	    {.mod = "herds", .table = "animal", .row = "herds:lone", .base = "base:Pig", .field = "flee_distance", .value = 40},
	};
	const auto applied = Apply(*info, entries);
	// a distance of none, a herd that is no true or false, and a trait on an original's row
	EXPECT_EQ(applied.errors.size(), 3u);
	ASSERT_EQ(applied.variants.size(), 2u);
	const auto& boar = applied.variants[0];
	EXPECT_EQ(FleeDistanceOf(boar), 25.0f);
	const auto row = AnimalRow(*info, boar);
	EXPECT_EQ(row.isReacting.isFleeingFromObject, 1u);
	EXPECT_EQ(row.maxFlockSize, 4u);
	// the pig's own row is as it was
	EXPECT_EQ(info->animal[3].isReacting.isFleeingFromObject, 0u);
	const auto& lone = applied.variants[1];
	// no fear without fears_humans, whatever its distance
	EXPECT_FALSE(FleeDistanceOf(lone).has_value());
	EXPECT_EQ(AnimalRow(*info, lone).maxFlockSize, 1u);
	EXPECT_EQ(TraitsOf("animal").size(), 6u);
	EXPECT_TRUE(TraitsOf("tree").empty());
}

TEST(ModData, AnAnimalVariantsSizeRangeGivesEachThingItsOwnSizeTheSameEveryTime)
{
	auto info = Tables();
	const std::vector<Entry> entries = {
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "size_from", .value = 800},
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "size_to", .value = 1300},
	    // outside 500 to 2000: refused
	    {.mod = "herds", .table = "animal", .row = "herds:boar", .base = "base:Pig", .field = "size_to", .value = 2500},
	    {.mod = "herds", .table = "animal", .row = "herds:runt", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:runt", .base = "base:Pig", .field = "size_from", .value = 499},
	    {.mod = "herds", .table = "animal", .row = "herds:giant", .base = "base:Pig"},
	    {.mod = "herds", .table = "animal", .row = "herds:giant", .base = "base:Pig", .field = "size_to", .value = 1500},
	};
	const auto applied = Apply(*info, entries);
	EXPECT_EQ(applied.errors.size(), 2u);
	ASSERT_EQ(applied.variants.size(), 3u);
	const auto& boar = applied.variants[0];
	// each thing between the range's ends, by its number and the land's, the same every time
	bool different = false;
	for (uint32_t thing = 100; thing < 200; ++thing)
	{
		const auto size = SizeOf(boar, thing, 1);
		EXPECT_GE(size, 800u);
		EXPECT_LE(size, 1300u);
		EXPECT_EQ(SizeOf(boar, thing, 1), size);
		different = different || size != SizeOf(boar, 100, 1);
	}
	EXPECT_TRUE(different);
	EXPECT_NE(SizeOf(boar, 100, 1), SizeOf(boar, 100, 2));
	// no range: its base's size; one end alone: that size
	EXPECT_EQ(SizeOf(applied.variants[1], 100, 1), 1000u);
	EXPECT_EQ(SizeOf(applied.variants[2], 100, 1), 1500u);
}
