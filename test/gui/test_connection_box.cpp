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

#include <Gui/ConnectionBox.h>
#include <Gui/ConnectionBoxRules.h>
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
	    {u"HELP_TEXT_MPFE_TITLE_CHOOSE_CONNECTION", u"ABA"},
	    {u"HELP_TEXT_DIALOG_BACK", u"AB"},
	    {u"HELP_TEXT_DIALOG_ADDITION_96", u"AW"},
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
	ConnectionBox box {texts, font};

	void Show(std::vector<std::u16string> lines)
	{
		box.Show(std::move(lines));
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

constexpr glm::ivec2 k_Back = ConnectionBox::k_BackPosition + (ConnectionBox::k_ArrowSize / 2);
constexpr glm::ivec2 k_Continue = ConnectionBox::k_ContinuePosition + (ConnectionBox::k_ArrowSize / 2);
} // namespace

// The local network's line is numbered with no space after the point, and shows only with a network address
TEST(ConnectionBoxRules, TheLocalNetworkIsTheFirstLine)
{
	EXPECT_EQ(connection_box::Lines(true, u"LAN"), (std::vector<std::u16string> {u"1.LAN"}));
	EXPECT_TRUE(connection_box::Lines(false, u"LAN").empty());
	EXPECT_EQ(connection_box::FirstPick(1), std::optional<size_t>(0));
	EXPECT_EQ(connection_box::FirstPick(0), std::nullopt);
	EXPECT_TRUE(connection_box::ContinueShows(0, 1));
	EXPECT_FALSE(connection_box::ContinueShows(std::nullopt, 1));
	EXPECT_FALSE(connection_box::ContinueShows(1, 1));
}

// The box opens with the local network picked, so Continue shows and goes on with it; the answer comes once
TEST(ConnectionBox, ContinueGoesOnWithTheLocalNetwork)
{
	BoxFixture f;
	f.Show(connection_box::Lines(true, u"LAN"));
	EXPECT_TRUE(f.box.IsActive());
	EXPECT_EQ(f.box.GetSelection(), std::optional<size_t>(0));
	EXPECT_TRUE(f.box.ContinueShows());
	EXPECT_TRUE(f.Click(k_Continue));
	const auto answer = f.box.TakeAnswer();
	EXPECT_EQ(answer.choice, ConnectionBox::Choice::Continue);
	EXPECT_EQ(answer.connection, std::optional<size_t>(0));
	EXPECT_FALSE(f.box.IsActive());
	EXPECT_TRUE(f.box.IsVisible());
	f.box.Update(0.25f);
	EXPECT_FALSE(f.box.IsVisible());
	EXPECT_EQ(f.box.TakeAnswer().choice, ConnectionBox::Choice::None);
}

// With no connection listed Continue does not show and a click on its place does nothing; Back leaves
TEST(ConnectionBox, WithNoConnectionOnlyBackLeaves)
{
	BoxFixture f;
	f.Show({});
	EXPECT_FALSE(f.box.ContinueShows());
	f.Click(k_Continue);
	EXPECT_EQ(f.box.TakeAnswer().choice, ConnectionBox::Choice::None);
	EXPECT_TRUE(f.Click(k_Back));
	const auto answer = f.box.TakeAnswer();
	EXPECT_EQ(answer.choice, ConnectionBox::Choice::Back);
	EXPECT_EQ(answer.connection, std::nullopt);
}
