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

#include <Gui/Controls.h>
#include <Gui/RoomBox.h>
#include <Gui/RoomBoxRules.h>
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
	    {u"HELP_TEXT_PAUSE_STATS_126", u"A"},
	    {u"HELP_TEXT_PAUSE_STATS_127", u"B"},
	    {u"HELP_TEXT_DIALOG_ADDITION_10", u"%s %s %s %d"},
	    {u"HELP_TEXT_DIALOG_ADDITION_14", u"W"},
	    {u"HELP_TEXT_DIALOG_TATOOBACK", u"AB"},
	    {u"HELP_TEXT_PAUSE_STATS_132", u"AW"},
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
	NoopRenderer renderer;
	TextDatabase texts = Texts();
	GameFont font = LoadFont();
	RoomBox box {texts, font};
};

constexpr glm::ivec2 k_Back = RoomBox::k_BackPosition + (RoomBox::k_ArrowSize / 2);

RoomBox::View HostView()
{
	return {.playerName = u"ME",
	        .roomName = u"ROOM",
	        .host = true,
	        .players = {{.name = u"ME", .host = true, .ready = false}, {.name = u"YOU", .host = false, .ready = false}},
	        .maps = {u"mpm_2p_1"},
	        .start = {},
	        .ready = false};
}
} // namespace

// The room opens on the teams' tab; Back on the lands' tab comes back to it, and on it leaves the room
TEST(RoomBox, BackGoesToTheTeamsTabThenLeaves)
{
	BoxFixture f;
	f.box.Show(HostView());
	f.box.Update(1.0f);
	EXPECT_EQ(f.box.GetTab(), room_box::Tab::Teams);
	f.box.OpenTab(room_box::Tab::Clans);
	EXPECT_EQ(f.box.GetTab(), room_box::Tab::Teams);
	f.box.OpenTab(room_box::Tab::Lands);
	EXPECT_EQ(f.box.GetTab(), room_box::Tab::Lands);
	f.box.MouseMove(k_Back);
	f.box.MouseDown(k_Back);
	EXPECT_TRUE(f.box.MouseUp(k_Back));
	EXPECT_EQ(f.box.GetTab(), room_box::Tab::Teams);
	EXPECT_EQ(f.box.TakeAnswer(), RoomBox::Choice::None);
	f.box.MouseMove(k_Back);
	f.box.MouseDown(k_Back);
	EXPECT_TRUE(f.box.MouseUp(k_Back));
	EXPECT_EQ(f.box.TakeAnswer(), RoomBox::Choice::Leave);
}

// The host's land gives the map; Start shows on the lands' tab once the other player is ready
TEST(RoomBox, TheHostStartsOnceTheOthersAreReady)
{
	BoxFixture f;
	f.box.Show(HostView());
	f.box.OpenTab(room_box::Tab::Lands);
	EXPECT_FALSE(f.box.StartShows());
	f.box.SelectLand(0, {});
	EXPECT_TRUE(f.box.TakeChoicesChanged());
	EXPECT_EQ(f.box.GetHostChoices().start.map, std::optional<std::string>("mpm_2p_1"));
	EXPECT_FALSE(f.box.StartShows());
	auto view = HostView();
	view.players.at(1).ready = true;
	f.box.Refresh(view);
	EXPECT_TRUE(f.box.StartShows());
	EXPECT_FALSE(f.box.ReadyShows());
	EXPECT_EQ(f.box.GetConditions().GetItems().size(), 15U);
}

// A player who is not the host sees the host's ticked conditions and, once a map is picked, Ready
TEST(RoomBox, APlayerSeesTheHostsConditionsAndReady)
{
	BoxFixture f;
	auto view = HostView();
	view.host = false;
	f.box.Show(view);
	EXPECT_FALSE(f.box.ReadyShows());
	view.start.map = "mpm_2p_1";
	view.start.targets.at(0) = 7;
	f.box.Refresh(view);
	EXPECT_TRUE(f.box.ReadyShows());
	EXPECT_EQ(f.box.GetConditions().GetItems().size(), 1U);
}
