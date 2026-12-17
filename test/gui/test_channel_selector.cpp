/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <Gui/ChannelSelectorBox.h>
#include <Gui/ChannelSelectorRules.h>
#include <Gui/Controls.h>
#include <Gui/TextDatabase.h>
#include <gtest/gtest.h>

#include "FakeGameFont.h"

using namespace openblack::gui;
using namespace openblack::gui::test;

namespace
{
TextDatabase Texts()
{
	const std::vector<std::pair<std::u16string, std::u16string>> texts = {
	    {u"HELP_TEXT_DIALOG_ADDITION_55", u"ABA"}, {u"HELP_TEXT_DIALOG_ADDITION_12", u"W"},
	    {u"HELP_TEXT_DIALOG_ADDITION_47", u"A"},   {u"HELP_TEXT_DIALOG_ADDITION_112", u"B"},
	    {u"HELP_TEXT_DIALOG_BACK", u"AB"},         {u"HELP_TEXT_DIALOG_ADDITION_76", u"AW"},
	};
	std::u16string script;
	for (const auto& [name, text] : texts)
	{
		script.append(u"ADD_TEXT(1, N, \"").append(name).append(u"\", \"").append(text).append(u"\")\n");
	}
	TextDatabase database;
	database.AddScript(Utf16Script(script));
	return database;
}

struct BoxFixture
{
	/// Before the font, which makes its texture
	NoopRenderer renderer;
	TextDatabase texts = Texts();
	GameFont font = LoadFont();
	ChannelSelectorBox box {texts, font};

	std::vector<size_t> asked;

	void Show(std::vector<std::u16string> games)
	{
		box.Show(std::move(games), [this](size_t game) {
			asked.push_back(game);
			return std::vector<std::u16string> {u"A", u"B"};
		});
		// The box is now fully in view
		box.Update(1.0f);
	}

	bool Click(glm::ivec2 point)
	{
		box.MouseMove(point);
		box.MouseDown(point);
		return box.MouseUp(point);
	}
};

constexpr glm::ivec2 k_Back = ChannelSelectorBox::k_BackPosition + (ChannelSelectorBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Join = ChannelSelectorBox::k_NextPosition + (ChannelSelectorBox::k_ArrowSize / 2);
} // namespace

// A game's line: its name and players, then the texts of a started game, of another version and of a password
TEST(ChannelSelectorRules, AGamesLineAddsItsStateAfterItsPlayers)
{
	const channel_selector::LineTexts texts {.playing = u"-P", .otherVersion = u"-V", .needsPassword = u"-K"};
	EXPECT_EQ(channel_selector::Line({.name = u"HOST", .players = 2}, texts), u"HOST (2)");
	EXPECT_EQ(channel_selector::Line(
	              {.name = u"HOST", .players = 12, .started = true, .otherVersion = true, .hasPassword = true}, texts),
	          u"HOST (12)-P-V-K");
	EXPECT_FALSE(channel_selector::NextShows(std::nullopt, 2));
	EXPECT_TRUE(channel_selector::NextShows(1, 2));
	EXPECT_FALSE(channel_selector::NextShows(2, 2));
}

// The box opens with no game picked: the instructions show and Join does not; a pick lists the players of its game
// once and shows Join, which joins it
TEST(ChannelSelectorBox, APickListsItsPlayersAndJoinsIt)
{
	BoxFixture f;
	f.Show({u"AA", u"BB"});
	EXPECT_TRUE(f.box.InstructionsShow());
	EXPECT_FALSE(f.box.NextShows());
	f.Click(k_Join);
	EXPECT_EQ(f.box.TakeAnswer().choice, ChannelSelectorBox::Choice::None);
	f.box.Select(1);
	f.box.Update(0.1f);
	EXPECT_FALSE(f.box.InstructionsShow());
	EXPECT_EQ(f.asked, std::vector<size_t> {1});
	EXPECT_EQ(f.box.GetPlayers().GetItems().size(), 2U);
	EXPECT_TRUE(f.Click(k_Join));
	const auto answer = f.box.TakeAnswer();
	EXPECT_EQ(answer.choice, ChannelSelectorBox::Choice::Join);
	EXPECT_EQ(answer.game, std::optional<size_t>(1));
}

// Back goes back to where to find a game, with no game
TEST(ChannelSelectorBox, BackGoesBack)
{
	BoxFixture f;
	f.Show({});
	EXPECT_TRUE(f.Click(k_Back));
	const auto answer = f.box.TakeAnswer();
	EXPECT_EQ(answer.choice, ChannelSelectorBox::Choice::Back);
	EXPECT_EQ(answer.game, std::nullopt);
}
