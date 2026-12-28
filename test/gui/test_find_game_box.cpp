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

#include <Gui/Controls.h>
#include <Gui/FindGameBox.h>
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
	    {u"HELP_TEXT_DIALOG_ADDITION_56", u"ABA"}, {u"HELP_TEXT_DIALOG_BACK", u"AB"},
	    {u"HELP_TEXT_DIALOG_ADDITION_96", u"AW"},  {u"HELP_TEXT_DIALOG_ADDITION_105", u"A"},
	    {u"HELP_TEXT_DIALOG_ADDITION_104", u"B"},  {u"HELP_TEXT_DIALOG_ADDITION_125", u"W"},
	    {u"HELP_TEXT_REQUESTER_BOXES_04", u"AA"},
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
	FindGameBox box {texts, font};

	void Show()
	{
		box.Show();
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

constexpr glm::ivec2 k_Back = FindGameBox::k_BackPosition + (FindGameBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Next = FindGameBox::k_NextPosition + (FindGameBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Lan = FindGameBox::k_LanPosition + (FindGameBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Internet = FindGameBox::k_InternetPosition + (FindGameBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Ok = (FindGameBox::k_MessageOk.min + FindGameBox::k_MessageOk.max) / 2;
} // namespace

// The local network is ticked at first and Next goes on to its games; a click on the internet ticks it and clears the
// local network, a click on the ticked box keeps it ticked, and the box keeps the choice between its openings
TEST(FindGameBox, TheTwoBoxesTickOneAnotherAndTheChoiceIsKept)
{
	BoxFixture f;
	f.Show();
	EXPECT_TRUE(f.box.LocalNetworkTicked());
	EXPECT_TRUE(f.Click(k_Internet));
	EXPECT_FALSE(f.box.LocalNetworkTicked());
	EXPECT_TRUE(f.Click(k_Internet));
	EXPECT_FALSE(f.box.LocalNetworkTicked());
	EXPECT_TRUE(f.Click(k_Back));
	EXPECT_EQ(f.box.TakeAnswer(), FindGameBox::Choice::Back);
	f.box.Update(1.0f);
	f.Show();
	EXPECT_FALSE(f.box.LocalNetworkTicked());
	EXPECT_TRUE(f.Click(k_Lan));
	EXPECT_TRUE(f.box.LocalNetworkTicked());
	EXPECT_TRUE(f.Click(k_Next));
	EXPECT_EQ(f.box.TakeAnswer(), FindGameBox::Choice::LocalNetwork);
	EXPECT_FALSE(f.box.IsActive());
}

// Next with the internet ticked shows the message of no internet connection, which takes the clicks until its OK
TEST(FindGameBox, TheInternetShowsTheNoConnectionMessage)
{
	BoxFixture f;
	f.Show();
	EXPECT_TRUE(f.Click(k_Internet));
	EXPECT_TRUE(f.Click(k_Next));
	EXPECT_TRUE(f.box.IsMessageShown());
	EXPECT_EQ(f.box.TakeAnswer(), FindGameBox::Choice::None);
	EXPECT_TRUE(f.box.IsActive());
	// The box under the message takes no click
	f.Click(k_Back);
	EXPECT_EQ(f.box.TakeAnswer(), FindGameBox::Choice::None);
	EXPECT_TRUE(f.Click(k_Ok));
	EXPECT_FALSE(f.box.IsMessageShown());
	EXPECT_TRUE(f.Click(k_Back));
	EXPECT_EQ(f.box.TakeAnswer(), FindGameBox::Choice::Back);
}
