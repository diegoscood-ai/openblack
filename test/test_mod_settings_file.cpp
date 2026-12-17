/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ModSdk/ModSdkScripts.h"
#include "ModSettingsFile.h"

using namespace openblack::mod_settings;

TEST(ModSettingsFile, ThePlayersFileIsNameEqualsValueLines)
{
	const auto read = Parse("-- the grass mod\r\ngrass_distance = 200\n\n# kept by hand\ndensity = \"high\"\nnot a line\n"
	                        "Upper = 1\nempty =\n  wild_herds=true  \n");
	EXPECT_EQ(read.entries, (std::vector<Entry> {{.name = "grass_distance", .value = "200", .line = 2},
	                                             {.name = "density", .value = "\"high\"", .line = 5},
	                                             {.name = "wild_herds", .value = "true", .line = 9}}));
	EXPECT_EQ(read.errors, (std::vector<std::string> {"line 6 is no name = value", "line 7 is no name = value",
	                                                  "line 8 is no name = value"}));
}

TEST(ModSettingsFile, ItWritesItsValuesInTheOrderGiven)
{
	const std::vector<std::pair<std::string, std::string>> values {{"grass_distance", "200"}, {"density", "\"high\""}};
	const auto text = Write(values);
	EXPECT_EQ(text, "grass_distance = 200\ndensity = \"high\"\n");
	EXPECT_EQ(Parse(text).entries.size(), 2u);
}

TEST(ModSettingsFile, AValueIsReadAsItsSettingTakesIt)
{
	const std::vector<std::string> none;
	const std::vector<std::string> densities {"low", "normal", "high"};
	EXPECT_EQ(ValueOf("true", k_ModSdkToggle, 0, 1, 1, none), 1);
	EXPECT_EQ(ValueOf("false", k_ModSdkToggle, 0, 1, 1, none), 0);
	EXPECT_FALSE(ValueOf("1", k_ModSdkToggle, 0, 1, 1, none).has_value());
	EXPECT_EQ(ValueOf("210", k_ModSdkSlider, 50, 400, 10, none), 210);
	EXPECT_FALSE(ValueOf("215", k_ModSdkSlider, 50, 400, 10, none).has_value());
	EXPECT_FALSE(ValueOf("410", k_ModSdkSlider, 50, 400, 10, none).has_value());
	EXPECT_FALSE(ValueOf("2.5", k_ModSdkSlider, 0, 9, 1, none).has_value());
	EXPECT_EQ(ValueOf("\"high\"", k_ModSdkChoice, 0, 2, 1, densities), 2);
	EXPECT_EQ(ValueOf("low", k_ModSdkChoice, 0, 2, 1, densities), 0);
	EXPECT_FALSE(ValueOf("\"huge\"", k_ModSdkChoice, 0, 2, 1, densities).has_value());
	EXPECT_EQ(TextOf(1, k_ModSdkToggle, none), "true");
	EXPECT_EQ(TextOf(210, k_ModSdkSlider, none), "210");
	EXPECT_EQ(TextOf(1, k_ModSdkChoice, densities), "\"normal\"");
}

TEST(ModSettingsFile, ASetIsWrittenAsItsValuesNamesAndReadEitherWay)
{
	const std::vector<std::string> biomes = {"meadow", "forest", "jungle"};
	EXPECT_EQ(TextOf(5, k_ModSdkSet, biomes), "{ \"meadow\", \"jungle\" }");
	EXPECT_EQ(TextOf(0, k_ModSdkSet, biomes), "{}");
	EXPECT_EQ(ValueOf("{ \"meadow\", \"jungle\" }", k_ModSdkSet, 0, 7, 1, biomes), 5);
	EXPECT_EQ(ValueOf("{forest}", k_ModSdkSet, 0, 7, 1, biomes), 2);
	EXPECT_EQ(ValueOf("{}", k_ModSdkSet, 0, 7, 1, biomes), 0);
	EXPECT_EQ(ValueOf("6", k_ModSdkSet, 0, 7, 1, biomes), 6);
	EXPECT_EQ(ValueOf("8", k_ModSdkSet, 0, 7, 1, biomes), std::nullopt);
	EXPECT_EQ(ValueOf("{ \"desert\" }", k_ModSdkSet, 0, 7, 1, biomes), std::nullopt);
}

TEST(ModSettingsFile, AListsSettingsAreNamedByListItemAndField)
{
	const auto read = Parse("kinds.fern.density = 120\nkinds.fern.biomes = { \"forest\" }\n");
	EXPECT_TRUE(read.errors.empty());
	ASSERT_EQ(read.entries.size(), 2u);
	EXPECT_EQ(read.entries[0].name, "kinds.fern.density");
	EXPECT_EQ(read.entries[1].value, "{ \"forest\" }");
}

TEST(ModSettingsFile, AFileKeepsOnlyTheValuesThePlayerChanged)
{
	const std::vector<Kept> settings {
	    {.name = "plants_budget", .value = 100, .defaultValue = 100, .kind = k_ModSdkSlider},
	    {.name = "plants_distance", .value = 120, .defaultValue = 60, .kind = k_ModSdkSlider},
	    {.name = "wild_herds", .value = 0, .defaultValue = 1, .kind = k_ModSdkToggle},
	    {.name = "look", .value = 0, .defaultValue = 0, .kind = k_ModSdkChoice, .choices = {"plain", "fancy"}}};
	const auto values = ChangedValues(settings);
	EXPECT_EQ(values, (std::vector<std::pair<std::string, std::string>> {{"plants_distance", "120"}, {"wild_herds", "false"}}));
	// none changed: an empty file, every default the mod's own now
	EXPECT_TRUE(ChangedValues(std::span<const Kept>(settings.data(), 1)).empty());
}

