/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader/ModText.h"

using namespace mod_loader;

using Texts = std::map<std::string, std::string, std::less<>>;

TEST(ModText, ATextFileIsKeyAndValueLines)
{
	std::vector<std::string> warnings;
	const auto texts = ParseModText("# Spanish\r\n"
	                                "name = Hierba mas verde\r\n"
	                                "description = La hierba de la tierra verde,\r\n"
	                                "  mas espesa junto al agua.\r\n"
	                                "\r\n"
	                                "setting.plants_distance  =  Distancia: 60 m \r\n"
	                                "help.two_lines = Una\\nDos\r\n"
	                                "empty =\r\n",
	                                warnings);
	EXPECT_TRUE(warnings.empty());
	EXPECT_EQ(texts, (Texts {{"name", "Hierba mas verde"},
	                         {"description", "La hierba de la tierra verde, mas espesa junto al agua."},
	                         {"setting.plants_distance", "Distancia: 60 m"},
	                         {"help.two_lines", "Una\nDos"},
	                         {"empty", ""}}));
}

TEST(ModText, AFileInAnotherEncodingIsSaidOnceAtItsFirstLine)
{
	std::vector<std::string> warnings;
	// "Hierba más verde" saved in a Windows code page (0xE1 for the accented a), then another such line
	const auto texts = ParseModText("# Spanish\n"
	                                "title = Hierba\n"
	                                "name = Hierba m\xE1s verde\n"
	                                "description = Peque\xF1"
	                                "a\n",
	                                warnings);
	EXPECT_EQ(texts.size(), 3U);
	EXPECT_EQ(texts.at("name"), "Hierba m\xE1s verde");
	EXPECT_EQ(warnings, (std::vector<std::string> {"line 3 is not UTF-8 text: save the file as UTF-8"}));
}

TEST(ModText, UTF8TextIsNoWarningAndBrokenSequencesAre)
{
	const auto warningsOf = [](std::string_view text) {
		std::vector<std::string> warnings;
		static_cast<void>(ParseModText(text, warnings));
		return warnings.size();
	};
	// two, three and four byte letters: á, € and an emoji
	EXPECT_EQ(warningsOf("name = m\xC3\xA1s \xE2\x82\xAC \xF0\x9F\x8C\xBF\n"), 0U);
	EXPECT_EQ(warningsOf("name = \xC3\n"), 1U);             // cut short
	EXPECT_EQ(warningsOf("name = \xC0\xAF\n"), 1U);         // an overlong form
	EXPECT_EQ(warningsOf("name = \xED\xA0\x80\n"), 1U);     // a surrogate
	EXPECT_EQ(warningsOf("name = \xF4\x90\x80\x80\n"), 1U); // past U+10FFFF
}

TEST(ModText, LinesOfAnotherFormAreWarningsAndTheRestIsRead)
{
	std::vector<std::string> warnings;
	const auto texts = ParseModText("  indented first\n"
	                                "name = Uno\n"
	                                "no equals sign\n"
	                                "  goes on nothing\n"
	                                "Name = Upper case\n"
	                                "name = Dos\n"
	                                "  and its line\n"
	                                "title = Tres\n",
	                                warnings);
	EXPECT_EQ(texts, (Texts {{"name", "Uno"}, {"title", "Tres"}}));
	EXPECT_EQ(warnings, (std::vector<std::string> {
	                        "line 1 is indented, but no key comes before it", "line 3 is not \"key = value\"",
	                        "line 4 is indented, but no key comes before it", "line 5 is not \"key = value\"",
	                        "line 6: name is given twice, the first kept", "line 7 is indented, but no key comes before it"}));
}

TEST(ModText, ALanguageFallsBackToEnglishKeyByKey)
{
	const Texts spanish = {{"name", "Hierba"}};
	const Texts english = {{"name", "Grass"}, {"description", "Plants by the ground."}};
	EXPECT_EQ(MergeTexts(spanish, english), (Texts {{"name", "Hierba"}, {"description", "Plants by the ground."}}));
	EXPECT_EQ(MergeTexts({}, english), english);
	EXPECT_EQ(MergeTexts(spanish, {}), spanish);
}

TEST(ModText, ALanguagesCodeNamesItsFile)
{
	EXPECT_TRUE(IsLanguageCode("en"));
	EXPECT_TRUE(IsLanguageCode("zh_cn"));
	EXPECT_FALSE(IsLanguageCode(""));
	EXPECT_FALSE(IsLanguageCode("EN"));
	EXPECT_FALSE(IsLanguageCode("../en"));
	EXPECT_FALSE(IsLanguageCode("zh_"));
	EXPECT_FALSE(IsLanguageCode("_cn"));
	EXPECT_FALSE(IsLanguageCode("zh_cn_x"));
}
