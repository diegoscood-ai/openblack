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
