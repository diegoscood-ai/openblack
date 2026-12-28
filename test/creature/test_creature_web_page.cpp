/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <bit>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "Creature/CreatureWebPage.h"
#include "support/GameInfoDat.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace openblack;
using namespace openblack::creature_web_page;

namespace
{

/// A creature with a value of its own in every field
Facts FakeCreature()
{
	Facts facts;
	facts.name = u"Blossom";
	facts.health = 0.875f;
	facts.alignment = -0.004f;
	facts.age = 12;
	facts.energy = 0.5f;
	facts.strength = 0.125f;
	facts.fatness = 0.3f;
	facts.exhaustion = 0.0f;
	facts.dehydration = 1.0f;
	facts.itchiness = 0.25f;
	facts.poo = 0.995f;
	facts.tallies = {3, 4, 5, 6, 7, 8, 9};
	facts.desires = {{.name = "impress", .level = 0.5f}, {.name = "be nice", .level = 0.0f}};
	facts.beliefs.at(0) = 2;
	facts.beliefs.at(23) = 1;
	facts.spellReceived = 7;
	facts.attitudeToPlayer = 1.0f;
	facts.turnsLookedAt = 300;
	facts.turnsLived = 600;
	return facts;
}

std::string ValueOf(const std::vector<Field>& fields, std::string_view key)
{
	for (const auto& field : fields)
	{
		if (field.key == key)
		{
			return field.value;
		}
	}
	return "(none)";
}

std::string ReadBytes(const std::filesystem::path& path)
{
	std::ifstream file(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

} // namespace

TEST(CreatureWebPage, TheValuesAreTheGamesKeysInItsOrder)
{
	const auto fields = FieldsOf(FakeCreature());
	ASSERT_EQ(fields.size(), 11u + 7u + 5u + 2u + 24u + 1u + 2u);
	EXPECT_EQ(fields.at(0).key, "name");
	EXPECT_EQ(fields.at(1).key, "health");
	EXPECT_EQ(fields.at(3).key, "age");
	EXPECT_EQ(fields.at(10).key, "amount-of-poo");
	EXPECT_EQ(fields.at(11).key, "num-people-killed");
	EXPECT_EQ(fields.at(17).key, "num-mushrooms");
	EXPECT_EQ(fields.at(18).key, "picture_dialog_0");
	EXPECT_EQ(fields.at(22).key, "picture_dialog_4");
	EXPECT_EQ(fields.at(23).key, "desire-impress");
	EXPECT_EQ(fields.at(25).key, "beliefs_0");
	EXPECT_EQ(fields.at(48).key, "beliefs_23");
	EXPECT_EQ(fields.at(49).key, "spell_received_1053");
	EXPECT_EQ(fields.at(50).key, "how_nice_player_has_been");
	EXPECT_EQ(fields.at(51).key, "how_much_attention_player_has_given_me");
}

TEST(CreatureWebPage, FractionsHaveTwoDigitsRoundedAsTheGamesLibraryRounds)
{
	const auto fields = FieldsOf(FakeCreature());
	EXPECT_EQ(ValueOf(fields, "name"), "Blossom");
	// an exact half goes up, and a negative value that rounds to nothing keeps its sign
	EXPECT_EQ(ValueOf(fields, "health"), "0.88");
	EXPECT_EQ(ValueOf(fields, "strength"), "0.13");
	EXPECT_EQ(ValueOf(fields, "alignment"), "-0.00");
	// 0.995f is held as 0.99500000476..., up to 1.00
	EXPECT_EQ(ValueOf(fields, "amount-of-poo"), "1.00");
	EXPECT_EQ(ValueOf(fields, "fatness"), "0.30");
	EXPECT_EQ(ValueOf(fields, "dehydration"), "1.00");
	EXPECT_EQ(ValueOf(fields, "exhaustion"), "0.00");
	EXPECT_EQ(ValueOf(fields, "age"), "12");
	EXPECT_EQ(ValueOf(fields, "num-battles-won"), "7");
	EXPECT_EQ(ValueOf(fields, "desire-impress"), "0.50");
	EXPECT_EQ(ValueOf(fields, "beliefs_0"), "2");
	EXPECT_EQ(ValueOf(fields, "beliefs_1"), "0");
	EXPECT_EQ(ValueOf(fields, "spell_received_1053"), "1");
}

TEST(CreatureWebPage, NiceAndAttentionAreTheNumbersOfTheGamesTexts)
{
	auto facts = FakeCreature();
	auto fields = FieldsOf(facts);
	// the most good of the seven words, and half the turns looked at: the third of the five words
	EXPECT_EQ(ValueOf(fields, "how_nice_player_has_been"), std::to_string(0x46A + 6));
	EXPECT_EQ(ValueOf(fields, "how_much_attention_player_has_given_me"), std::to_string(0x471 + 2));
	facts.attitudeToPlayer = -1.0f;
	facts.turnsLived = 0;
	facts.spellReceived.reset();
	fields = FieldsOf(facts);
	EXPECT_EQ(ValueOf(fields, "how_nice_player_has_been"), std::to_string(0x46A));
	EXPECT_EQ(ValueOf(fields, "how_much_attention_player_has_given_me"), std::to_string(0x471));
	EXPECT_EQ(ValueOf(fields, "spell_received_1053"), "(none)");
}

TEST(CreatureWebPage, ThePageIsTheTemplateWithItsKeysFilledIn)
{
	const auto fields = FieldsOf(FakeCreature());
	const std::string templ = "<html>\r\n<b>[$name$]</b> is [$age$], [$health$]\r\n[$unknown$] cut\r\nend";
	// the line with the key that has no value is cut before it, its line break too
	EXPECT_EQ(Fill(templ, fields), "<html>\r\n<b>Blossom</b> is 12, 0.88\r\nend");
}

TEST(CreatureWebPage, AKeyWithNoValueEndsItsLineThere)
{
	const std::vector<Field> fields {{"a", "x"}, {"empty", ""}};
	EXPECT_EQ(Fill("1[$a$]2[$b$]3[$a$]4\n5", fields), "1x25");
	// an empty value takes nothing away
	EXPECT_EQ(Fill(">[$empty$]<", fields), "><");
	// the last value given of a key is the one used
	const std::vector<Field> twice {{"a", "first"}, {"a", "second"}};
	EXPECT_EQ(Fill("[$a$]", twice), "second");
}

TEST(CreatureWebPage, TheClosingCharactersArePassedOverAsTheGameDoes)
{
	const std::vector<Field> fields {{"a", "x"}};
	// the character after the closing "$" goes with it, whatever it is
	EXPECT_EQ(Fill("[$a$]]", fields), "x]");
	EXPECT_EQ(Fill("[$a$!", fields), "x");
	// a "$" at the end of the line is passed over alone
	EXPECT_EQ(Fill("[$a$", fields), "x");
	// a key the line ends in is looked up as it is
	EXPECT_EQ(Fill("<[$a", fields), "<x");
	// a lone "[" or "$" is text
	EXPECT_EQ(Fill("[a] $5", fields), "[a] $5");
}

TEST(CreatureWebPage, TheTemplateIsReadAndWrittenAsATextFile)
{
	const std::vector<Field> fields;
	// a carriage return before a line feed is dropped as the line is read, and every line feed is written with one
	EXPECT_EQ(Fill("a\r\nb\nc\r", fields), "a\r\nb\r\nc\r");
	EXPECT_EQ(Fill("a\r\r\nb", fields), "a\r\r\nb");
	// the text ends at a Ctrl+Z
	EXPECT_EQ(Fill(std::string("ab\x1A"
	                           "cd"),
	               fields),
	          "ab");
	// a zero byte ends its piece of a line
	EXPECT_EQ(Fill(std::string("ab\0cd\nef", 8), fields), "abef");
}

TEST(CreatureWebPage, LongLinesAreReadInPiecesOf2047Characters)
{
	const std::vector<Field> fields {{"a", "x"}};
	// a key split across two pieces is not a key in either
	const std::string line = std::string(2046, '.') + "[$a$]";
	const auto page = Fill(line, fields);
	EXPECT_EQ(page, line);
}

TEST(CreatureWebPage, AnAsciiNameStaysAsItIs)
{
	EXPECT_EQ(Narrow(u"Abc"), "Abc");
	EXPECT_EQ(Narrow(u""), "");
	// the name ends at its first zero, as the game's conversion reads it
	EXPECT_EQ(Narrow(std::u16string(u"Ab\0c", 4)), "Ab");
	// a name of 0x3FF bytes or more does not fit the game's buffer and gives nothing
	EXPECT_EQ(Narrow(std::u16string(0x3FE, u'a')), std::string(0x3FE, 'a'));
	EXPECT_EQ(Narrow(std::u16string(0x3FF, u'a')), "");
	EXPECT_EQ(PagePath(u"Blossom"), std::filesystem::path("html") / "Blossom.html");
}

// The machine's own code page with Windows' best fit, as the game converts the name: on a machine of the Western code
// page (1252) a letter it lacks is given as the letter it comes from, and a character with none as "?". Elsewhere the
// Western code page without best fit
TEST(CreatureWebPage, TheNameIsConvertedAsTheGameConvertsIt)
{
#ifdef _WIN32
	if (GetACP() != 1252)
	{
		GTEST_SKIP() << "the machine's code page is " << GetACP() << ", not the Western one these values are for";
	}
	EXPECT_EQ(Narrow(u"\u00E9t\u00E9"), "\xE9t\xE9");
	EXPECT_EQ(Narrow(u"\u20AC\u0160"), "\x80\x8A");
	EXPECT_EQ(Narrow(u"\u0100"), "A");
	EXPECT_EQ(Narrow(u"\u3042"), "?");
#else
	EXPECT_EQ(Narrow(u"\u00E9t\u00E9"), "\xE9t\xE9");
	EXPECT_EQ(Narrow(u"\u20AC\u0160"), "\x80\x8A");
	EXPECT_EQ(Narrow(u"\u0100"), "?");
	EXPECT_EQ(Narrow(u"\U0001F600"), "?");
#endif
}

TEST(CreatureWebPage, TheMindIsSavedEvery600TurnsFromTheFirst600)
{
	EXPECT_FALSE(IsSaveTurn(0));
	EXPECT_FALSE(IsSaveTurn(599));
	EXPECT_TRUE(IsSaveTurn(600));
	EXPECT_FALSE(IsSaveTurn(601));
	EXPECT_TRUE(IsSaveTurn(1200));
}

// The game's own page in the game's data, written by the original for a creature called sisi: the shipped template
// with these values gives it byte for byte. Skipped without the game's data
TEST(CreatureWebPage, TheShippedTemplateGivesTheOriginalsPage)
{
	const auto game = openblack::test::GamePath();
	if (!game.has_value() || !std::filesystem::exists(*game / "Profiles" / "_s_i_s_i" / "html" / "sisi.html"))
	{
		GTEST_SKIP() << "no game data with the original's page";
	}
	const auto templ = ReadBytes(*game / "Scripts" / "creature_html.tmpl");
	const auto original = ReadBytes(*game / "Profiles" / "_s_i_s_i" / "html" / "sisi.html");
	const std::vector<Field> fields {
	    {"name", "sisi"},   {"age", "0"},       {"alignment", "-0.01"},     {"strength", "0.54"},
	    {"health", "1.00"}, {"energy", "0.68"}, {"num-people-killed", "1"}, {"num-battles-won", "0"},
	};
	EXPECT_EQ(Fill(templ, fields), original);
}

// The desires are named on the page by a name of their row in info.dat: the first one's is "impress"
TEST(CreatureWebPage, TheDesiresAreNamedByTheirRowsInTheTables)
{
	const auto game = openblack::test::GamePath();
	const auto info = game.has_value() ? openblack::test::ReadInfoDat(*game) : nullptr;
	if (info == nullptr)
	{
		GTEST_SKIP() << "no info.dat";
	}
	const auto& name = info->creatureInitialDesire.at(0).field0xf0;
	EXPECT_EQ(std::string(name.data()), "impress");
}

namespace
{

/// A screen of BGRA pixels whose red is the column and whose green is the row, each cut to a byte
struct FakeScreen
{
	uint32_t width;
	uint32_t height;
	std::vector<uint8_t> bgra;

	FakeScreen(uint32_t w, uint32_t h)
	    : width(w)
	    , height(h)
	    , bgra(static_cast<size_t>(w) * h * 4)
	{
		for (uint32_t y = 0; y < h; ++y)
		{
			for (uint32_t x = 0; x < w; ++x)
			{
				const auto at = (static_cast<size_t>(y) * w + x) * 4;
				bgra[at + 0] = 7;
				bgra[at + 1] = static_cast<uint8_t>(y);
				bgra[at + 2] = static_cast<uint8_t>(x);
				bgra[at + 3] = 255;
			}
		}
	}

	[[nodiscard]] graphics::ScreenView View(bool yflip = false) const
	{
		return {.width = width, .height = height, .pitch = width * 4, .yflip = yflip, .bgra = bgra};
	}
};

std::vector<creature_web_page::Picture> FivePictures()
{
	return {{.score = 0.5f, .action = 1},
	        {.score = 0.2f, .action = 2},
	        {.score = 0.7f, .action = 3},
	        {.score = 0.2f, .action = 4},
	        {.score = 0.9f, .action = 5}};
}

} // namespace

TEST(CreatureWebPage, TakesAPictureOnlyWhenAllAgree)
{
	const std::vector<creature_web_page::Picture> pictures {{.score = 0.5f, .age = 1, .action = 7}};
	const creature_web_page::Chance chance {.lookedAt = true, .seconds = 11, .actionMoment = true, .action = 8};
	EXPECT_TRUE(creature_web_page::TakesPicture(pictures, chance));
	auto other = chance;
	other.seconds = 10;
	EXPECT_FALSE(creature_web_page::TakesPicture(pictures, other));
	other = chance;
	other.lookedAt = false;
	EXPECT_FALSE(creature_web_page::TakesPicture(pictures, other));
	other = chance;
	other.actionMoment = false;
	EXPECT_FALSE(creature_web_page::TakesPicture(pictures, other));
	other = chance;
	other.action = 7;
	EXPECT_FALSE(creature_web_page::TakesPicture(pictures, other));
}

TEST(CreatureWebPage, ScoresByWorthPriorityAndAge)
{
	EXPECT_FLOAT_EQ(creature_web_page::Score(0.5f, 0.5f, 29), 0.25f);
	EXPECT_FLOAT_EQ(creature_web_page::Score(1.0f, 1.0f, 30), 0.9f);
	EXPECT_FLOAT_EQ(creature_web_page::Score(1.0f, 1.0f, 99), 0.9f);
	EXPECT_FLOAT_EQ(creature_web_page::Score(1.0f, 1.0f, 100), 0.8f);
	EXPECT_FLOAT_EQ(creature_web_page::Score(2.0f, -1.0f, 0), 0.0f);
	EXPECT_FLOAT_EQ(creature_web_page::Score(2.0f, 3.0f, 0), 1.0f);
}

TEST(CreatureWebPage, TheScoreMultipliesTheAgeShareByThePriorityFirst)
{
	// The game multiplies the age share by the plan's priority, then by the action's worth; the other order gives the
	// next float up for these two
	const auto priority = std::bit_cast<float>(uint32_t {0x3E0996C8});
	const auto worth = std::bit_cast<float>(uint32_t {0x3F58F16B});
	EXPECT_EQ(std::bit_cast<uint32_t>(creature_web_page::Score(worth, priority, 50)), 0x3DD1E026U);
}

TEST(CreatureWebPage, KeepsTheFirstFivePicturesInTheirFiles)
{
	std::vector<creature_web_page::Picture> pictures;
	for (uint32_t i = 0; i < creature_web_page::k_Pictures; ++i)
	{
		EXPECT_EQ(creature_web_page::Keep(pictures, {.score = 0.1f, .action = i}), i);
	}
	EXPECT_EQ(pictures.size(), creature_web_page::k_Pictures);
}

TEST(CreatureWebPage, ABetterPictureReplacesTheFirstLowestAndGoesToTheLastFile)
{
	auto pictures = FivePictures();
	EXPECT_EQ(creature_web_page::Keep(pictures, {.score = 0.3f, .action = 9}), 4U);
	ASSERT_EQ(pictures.size(), 5U);
	EXPECT_EQ(pictures[1].action, 3U);
	EXPECT_EQ(pictures[2].action, 4U);
	EXPECT_EQ(pictures[4].action, 9U);
}

TEST(CreatureWebPage, AWorsePictureIsNotKept)
{
	auto pictures = FivePictures();
	EXPECT_FALSE(creature_web_page::Keep(pictures, {.score = 0.2f, .action = 9}).has_value());
	EXPECT_EQ(pictures[1].action, 2U);
}

TEST(CreatureWebPage, FivePicturesWithFullScoresKeepNoNewOne)
{
	std::vector<creature_web_page::Picture> pictures(creature_web_page::k_Pictures, {.score = 1.0f});
	EXPECT_FALSE(creature_web_page::Keep(pictures, {.score = 1.0f, .action = 9}).has_value());
	EXPECT_EQ(pictures.size(), creature_web_page::k_Pictures);
}

TEST(CreatureWebPage, CaptionsByTheDesireOfThePlan)
{
	EXPECT_EQ(creature_web_page::CaptionText(0), 624U);
	EXPECT_EQ(creature_web_page::CaptionText(39), 663U);
	EXPECT_EQ(creature_web_page::CaptionText(std::nullopt), 664U);
	EXPECT_EQ(creature_web_page::Caption(u"Wants food."), u" Wants food.");
	EXPECT_EQ(creature_web_page::PictureFile(3), "creatureshot_3.jpg");
}

TEST(CreatureWebPage, PicksAndBlendsPixelsAcrossTheScreen)
{
	const FakeScreen screen(800, 600);
	const auto picture = creature_web_page::TakePicture(screen.View());
	ASSERT_EQ(picture.size(), 400U * 300U * 3U);
	// The first pixel of a row is its first pixel with itself
	EXPECT_EQ(picture[0], 0);
	EXPECT_EQ(picture[1], 0);
	EXPECT_EQ(picture[2], 7);
	// Then each pixel is the mean of the pixel picked and the one picked before it: columns 2 apart
	const auto at = [](uint32_t x, uint32_t y) { return (static_cast<size_t>(y) * 400 + x) * 3; };
	EXPECT_EQ(picture[at(10, 0)], (20 + 18) / 2);
	EXPECT_EQ(picture[at(10, 5) + 1], 10);
	const auto flipped = creature_web_page::TakePicture(screen.View(true));
	EXPECT_EQ(flipped[at(0, 0) + 1], static_cast<uint8_t>(599));
}

TEST(CreatureWebPage, AWideScreenGivesThePictureOfItsMiddle)
{
	const FakeScreen screen(160, 60);
	const auto picture = creature_web_page::TakePicture(screen.View());
	ASSERT_FALSE(picture.empty());
	// The 4:3 middle of 160 by 60 is 80 by 60 from column 40
	EXPECT_EQ(picture[0], 40);
}

TEST(CreatureWebPage, MakesAJpegFile)
{
	const std::vector<uint8_t> rgb(400 * 300 * 3, 128);
	const auto jpeg = creature_web_page::EncodeJpeg(rgb, 400, 300);
	ASSERT_GT(jpeg.size(), 4U);
	EXPECT_EQ(jpeg[0], 0xFF);
	EXPECT_EQ(jpeg[1], 0xD8);
	EXPECT_TRUE(creature_web_page::EncodeJpeg({}, 400, 300).empty());
}

TEST(CreatureWebPage, TheCaptionsAreThePicturesInTheGames8BitText)
{
	auto facts = FakeCreature();
	facts.captions = {u" Wants food.", u"", u"Renée", u"x", u"y"};
	const auto fields = FieldsOf(facts);
	EXPECT_EQ(ValueOf(fields, "picture_dialog_0"), " Wants food.");
	EXPECT_EQ(ValueOf(fields, "picture_dialog_1"), "");
	EXPECT_EQ(ValueOf(fields, "picture_dialog_4"), "y");
}
