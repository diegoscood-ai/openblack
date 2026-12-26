/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <array>
#include <optional>
#include <string>
#include <vector>

#include <Gui/RoomBoxRules.h>
#include <gtest/gtest.h>

using namespace openblack;
using namespace openblack::gui;
using ecs::win_conditions::Type;

namespace
{
std::array<std::u16string, ecs::win_conditions::k_TypeCount> Names()
{
	std::array<std::u16string, ecs::win_conditions::k_TypeCount> names;
	for (size_t i = 0; i < names.size(); ++i)
	{
		names.at(i) = std::u16string(1, static_cast<char16_t>(u'A' + i));
	}
	return names;
}
} // namespace

// The time limit shows its hours, a colon and its minutes in two figures
TEST(RoomBoxRules, TheTimeLimitShowsHoursAndMinutes)
{
	EXPECT_EQ(room_box::TimeLimitText(30), u"0:30");
	EXPECT_EQ(room_box::TimeLimitText(65), u"1:05");
	EXPECT_EQ(room_box::TimeLimitText(1440), u"24:00");
}

// A player who is not the host sees each ticked condition with its target, the last condition first
TEST(RoomBoxRules, APlayerSeesTheTickedConditionsLastFirst)
{
	online::StartData start;
	start.targets.at(static_cast<size_t>(Type::KillVillagers)) = 20;
	start.targets.at(static_cast<size_t>(Type::GrowTrees)) = 5;
	EXPECT_EQ(room_box::PlayerConditionLines(start, Names()), (std::vector<std::u16string> {u"O (5)", u"A (20)"}));
}

// A map's template gives the targets and the limits; a tick takes the host's target, the arrows step it within the
// limits by the left or the right button's step, and the time limit steps by a minute or an hour from 10 to 1440
TEST(RoomBoxRules, TheHostTicksStepsAndSetsTheTimeLimit)
{
	const auto templates = ecs::win_conditions::ParseTemplate("FORMAP mpm_2p_1.txt\nWC_GROW_TREES: 50 10 100 5 20\n");
	room_box::HostChoices choices;
	room_box::PickMap(choices, templates, "mpm_2p_1");
	EXPECT_EQ(choices.start.map, std::optional<std::string>("mpm_2p_1"));
	room_box::Tick(choices, Type::GrowTrees, true);
	EXPECT_EQ(choices.start.targets.at(static_cast<size_t>(Type::GrowTrees)), std::optional<int32_t>(50));
	room_box::StepTarget(choices, Type::GrowTrees, false, true);
	EXPECT_EQ(choices.start.targets.at(static_cast<size_t>(Type::GrowTrees)), std::optional<int32_t>(55));
	room_box::StepTarget(choices, Type::GrowTrees, true, true);
	room_box::StepTarget(choices, Type::GrowTrees, true, true);
	room_box::StepTarget(choices, Type::GrowTrees, true, true);
	EXPECT_EQ(choices.start.targets.at(static_cast<size_t>(Type::GrowTrees)), std::optional<int32_t>(95));
	room_box::Tick(choices, Type::GrowTrees, false);
	EXPECT_FALSE(choices.start.targets.at(static_cast<size_t>(Type::GrowTrees)).has_value());
	room_box::StepTimeLimit(choices, true, true);
	EXPECT_EQ(choices.start.timeLimitMinutes, 90U);
	room_box::StepTimeLimit(choices, false, false);
	EXPECT_EQ(choices.start.timeLimitMinutes, 89U);
	choices.start.timeLimitMinutes = 10;
	room_box::StepTimeLimit(choices, false, false);
	EXPECT_EQ(choices.start.timeLimitMinutes, 10U);
}

// The tabs, Start, Ready and Back follow the original's room on the local network
TEST(RoomBoxRules, TheButtonsShowAsTheOriginalsRoom)
{
	using room_box::Tab;
	EXPECT_TRUE(room_box::TabOpens(Tab::Lands, true));
	EXPECT_FALSE(room_box::TabOpens(Tab::Clans, true));
	EXPECT_TRUE(room_box::TabOpens(Tab::Players, false));
	EXPECT_TRUE(room_box::StartShows(Tab::Lands, true, true, 2, true));
	EXPECT_FALSE(room_box::StartShows(Tab::Teams, true, true, 2, true));
	EXPECT_FALSE(room_box::StartShows(Tab::Lands, true, true, 1, true));
	EXPECT_FALSE(room_box::StartShows(Tab::Lands, true, true, 2, false));
	EXPECT_FALSE(room_box::StartShows(Tab::Lands, false, true, 2, true));
	EXPECT_TRUE(room_box::ReadyShows(false, true, true));
	EXPECT_FALSE(room_box::ReadyShows(true, true, true));
	EXPECT_FALSE(room_box::ReadyShows(false, true, false));
	EXPECT_TRUE(room_box::BackLeaves(Tab::Teams));
	EXPECT_FALSE(room_box::BackLeaves(Tab::Lands));
	EXPECT_EQ(room_box::Caption(u"%s in %s, %s (%s)", u"ME", u"ROOM", u"MAP", u"2"), u"ME in ROOM, MAP (2)");
}
