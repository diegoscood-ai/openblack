/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The game's interface against a made up script and font: its texts, its font and the Escape menu

#include <cmath>
#include <cstdint>
#include <cstring>

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <Gui/ButtonSound.h>
#include <Gui/Controls.h>
#include <Gui/DialogPainter.h>
#include <Gui/EndGameBox.h>
#include <Gui/GameFont.h>
#include <Gui/GameInterface.h>
#include <Gui/GameMenu.h>
#include <Gui/ListBar.h>
#include <Gui/ListMouse.h>
#include <Gui/ModsPage.h>
#include <Gui/StatisticsBox.h>
#include <Gui/StoryHistoryBox.h>
#include <Gui/TattooEditorDialog.h>
#include <Gui/TextDatabase.h>
#include <SDL_keycode.h>
#include <bgfx/bgfx.h>
#include <bgfx/platform.h>
#include <gtest/gtest.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/spdlog.h>

#include "Camera/PlayerCameraScript.h"
#include "Common/PlayerProfiles.h"
#include "ECS/Systems/CreatureHelpSystemInterface.h"
#include "ECS/Systems/TattooEditorSystemInterface.h"
#include "FakeGameFont.h"
#include "Help/DialogueText.h"
#include "Help/HelpSystem.h"
#include "Help/PlayerChoices.h"
#include "Help/ToolTips.h"
#include "Resources/ResourcesInterface.h"
#include "Simulation/WorldStart.h"
#include "support/BgfxShutdown.h"

using namespace openblack::gui;
using namespace openblack::gui::test;
using openblack::resources::GameFontLoader;

namespace
{
/// A control that turns with the wheel, and a menu that hands the wheel to its controls
template <typename T>
concept TakesTheWheel = requires(T& control) { control.Wheel(1); };

std::u16string ToString(const std::vector<std::u16string_view>& lines)
{
	std::u16string result;
	for (const auto& line : lines)
	{
		result += u"[";
		result += line;
		result += u"]";
	}
	return result;
}
} // namespace

TEST(TextDatabase, ReadsTheAddTextLines)
{
	TextDatabase texts;
	const auto added =
	    texts.AddScript(Utf16Script(u"// A comment ADD_TEXT\r\n"
	                                u"ADD_TEXT( 1, HELP_TEXT_NARRATOR_NONE, \"FIRST\", \"Continue Game\")\r\n"
	                                u"ADD_TEXT(1,HELP_TEXT_NARRATOR_NONE,\"SECOND\",\"Line one\\nline \\\"two\\\"\")\r\n"
	                                u"ADD_TEXT( 1, HELP_TEXT_NARRATOR_NONE, \"BROKEN\")\r\n"
	                                u"MY_ADD_TEXT( 1, NONE, \"NOT\", \"read\")\r\n"));
	EXPECT_EQ(added, 2);
	EXPECT_EQ(texts.Get("FIRST"), u"Continue Game");
	EXPECT_EQ(texts.Get("SECOND"), u"Line one\nline \"two\"");
	EXPECT_TRUE(texts.Get("BROKEN").empty());
	EXPECT_TRUE(texts.Get("NOT").empty());
	EXPECT_TRUE(texts.Get("MISSING").empty());

	// A later script, with no byte order mark, replaces a text of the same name
	texts.AddScript(Utf16Script(u"ADD_TEXT(1, NONE, \"FIRST\", \"Patched\")", false));
	EXPECT_EQ(texts.Get("FIRST"), u"Patched");
	EXPECT_EQ(texts.GetCount(), 2);
}

TEST(TextDatabase, NumbersTheHelpTextsInTheirOrder)
{
	TextDatabase texts;
	texts.AddHelpScript(Utf16Script(u"ADD_TEXT( 0, HELP_TEXT_NARRATOR_NONE, \"NONE\", \"Invalid\")\r\n"
	                                u"ADD_TEXT( 1, HELP_TEXT_NARRATOR_MAN, \"FIRST\", \"Hello\")\r\n"
	                                u"ADD_TEXT( 1, HELP_TEXT_NARRATOR_MAN, \"SECOND\", \"Over a line\r\nbreak\")\r\n"));
	texts.AddScript(Utf16Script(u"ADD_TEXT(1, NONE, \"PATCH\", \"Not numbered\")", false));
	const auto names = texts.GetHelpNames();
	ASSERT_EQ(names.size(), 3);
	EXPECT_EQ(names[0], "NONE");
	EXPECT_EQ(names[1], "FIRST");
	EXPECT_EQ(names[2], "SECOND");
	// A text whose closing quote is on the next line has its number, but no text by number or by name
	EXPECT_TRUE(texts.GetHelpText(2).text.empty());
	EXPECT_TRUE(texts.Get("SECOND").empty());
	EXPECT_EQ(texts.Get("FIRST"), u"Hello");
	EXPECT_EQ(texts.Get("PATCH"), u"Not numbered");
}

TEST(TextDatabase, KeepsTheHelpTextsNarratorsAndCodes)
{
	TextDatabase texts;
	texts.AddHelpScript(Utf16Script(u"SLONG    HELP_TEXT_NARRATOR_NONE\r\n"
	                                u"HELP_TEXT_NARRATOR_NONE =  0\r\n"
	                                u"HELP_TEXT_NARRATOR_EVIL_SPIRIT =  3\r\n"
	                                u"ADD_TEXT( 0, HELP_TEXT_NARRATOR_NONE, \"NONE\", \"Invalid\")\r\n"
	                                u"ADD_TEXT( 1, HELP_TEXT_NARRATOR_EVIL_SPIRIT, \"EVIL\", \"Click. $m2\")\r\n"
	                                u"ADD_TEXT( 0, 7, \"BREAK\", \"One\\nTwo\")\r\n"));
	ASSERT_EQ(texts.GetHelpTextCount(), 3);
	EXPECT_EQ(texts.GetHelpText(1).narrator, 3);
	EXPECT_TRUE(texts.GetHelpText(1).important);
	EXPECT_EQ(texts.GetHelpText(1).text, u"Click. $m2");
	EXPECT_EQ(texts.GetHelpText(2).narrator, 7);
	EXPECT_FALSE(texts.GetHelpText(2).important);
	// The help texts are converted as the game loads them: a backslash and n is a line break, by number as by name
	EXPECT_EQ(texts.GetHelpText(2).text, u"One\nTwo");
	EXPECT_EQ(texts.Get("BREAK"), u"One\nTwo");
	// Past the last, the first
	EXPECT_EQ(texts.GetHelpText(3).text, u"Invalid");
	EXPECT_EQ(texts.GetHelpText(0).narrator, 0);
}

TEST(TextDatabase, ConvertsBetweenUtf8AndUtf16)
{
	const std::u16string text = u"Bläck & Wh€te \U0001F600";
	EXPECT_EQ(ToUtf16(ToUtf8(text)), text);
	EXPECT_EQ(ToUtf8(u"Black & White"), "Black & White");
}

TEST(GameFont, DecodesTheGlyphsAtHalfSize)
{
	const NoopRenderer renderer;
	const auto font = LoadFont();
	EXPECT_EQ(font.GetHeight(), 80);
	EXPECT_EQ(font.GetAtlasSize(), glm::u16vec2(1024, 64));

	// Each glyph's place in the atlas is half its width, rounded up, and half the font's height
	const auto size = [&font](char16_t c) {
		const auto* glyph = font.Find(c);
		return glm::ivec2(glyph->atlasMax) - glm::ivec2(glyph->atlasMin);
	};
	EXPECT_EQ(size(u'A'), glm::ivec2(1, 40));
	EXPECT_EQ(size(u'B'), glm::ivec2(1, 40));
	EXPECT_EQ(size(u'?'), glm::ivec2(1, 40));
	EXPECT_EQ(size(u'W'), glm::ivec2(2, 40));
	EXPECT_EQ(size(u' ').x, 0);
}

TEST(GameFont, FallsBackToTheQuestionMark)
{
	const NoopRenderer renderer;
	const auto font = LoadFont();
	EXPECT_EQ(font.Find(u'Z'), font.Find(u'?'));
	EXPECT_EQ(font.Find(u'A')->character, u'A');
}

TEST(GameFont, MeasuresInLinesOfASize)
{
	const NoopRenderer renderer;
	const auto font = LoadFont();
	// The pen moves left + ink + right, scaled from the font's height to the size
	EXPECT_FLOAT_EQ(font.GetWidth(u"A", 4.0f), 4.0f);
	EXPECT_FLOAT_EQ(font.GetWidth(u"AB", 8.0f), 12.0f);
	EXPECT_FLOAT_EQ(font.GetWidth(u"A A", 4.0f), 10.0f);
	EXPECT_FLOAT_EQ(font.GetWidth(u"A\nA", 4.0f), 8.0f);
}

TEST(GameFont, WrapsAtSpacesHyphensAndLineBreaks)
{
	const NoopRenderer renderer;
	const auto font = LoadFont();
	// At size 4: A and B 4 and 2 wide, a space 2, a hyphen 2, W 8
	EXPECT_EQ(ToString(font.Wrap(u"AA AA", 4.0f, 10.0f)), u"[AA][AA]");
	EXPECT_EQ(ToString(font.Wrap(u"AA AA", 4.0f, 18.0f)), u"[AA AA]");
	EXPECT_EQ(ToString(font.Wrap(u"AA-BB", 4.0f, 11.0f)), u"[AA-][BB]");
	EXPECT_EQ(ToString(font.Wrap(u"A\nB", 4.0f, 100.0f)), u"[A][B]");
	EXPECT_EQ(ToString(font.Wrap(u"A\r\nB", 4.0f, 100.0f)), u"[A][B]");
	// A word too long for a line breaks where it reaches the end
	EXPECT_EQ(ToString(font.Wrap(u"WWW", 4.0f, 17.0f)), u"[WW][W]");
}

TEST(GameFont, RejectsFilesThatDontFit)
{
	MakeGraphicsLog();
	auto fake = MakeFont();
	const std::vector<uint8_t> shortMet(fake.met.begin(), fake.met.begin() + 100);
	EXPECT_THROW((void)GameFontLoader {}(GameFontLoader::FromBufferTag {}, shortMet, fake.fnt, "fake"), std::runtime_error);
	EXPECT_FALSE(GameFont::From(nullptr).has_value());
}

namespace
{
TextDatabase MenuTexts()
{
	std::u16string script;
	const std::vector<std::pair<std::u16string, std::u16string>> texts = {
	    {u"HELP_TEXT_DIALOG_WELCOME", u"Welcome %s"},
	    {u"HELP_TEXT_DIALOG_CONTINUEGAME", u"Continue"},
	    {u"HELP_TEXT_DIALOG_ADDITION_169", u"Skirmish"},
	    {u"HELP_TEXT_DIALOG_ADDITION_170", u"Leave Skirmish"},
	    {u"HELP_TEXT_DIALOG_ADDITION_167", u"Leave this skirmish?"},
	    {u"HELP_TEXT_DIALOG_JOINGONLINE", u"Online"},
	    {u"HELP_TEXT_DIALOG_OPTIONS", u"Options"},
	    {u"HELP_TEXT_DIALOG_QUIT", u"Quit"},
	    {u"HELP_TEXT_DIALOG_ADDITION_88", u"Main"},
	    // Inside the temple the first tab reads the World Room's title; a tab with no text cannot be clicked
	    {u"HELP_TEXT_ROOM_WORLD_TITLE", u"World Room"},
	    {u"HELP_TEXT_PAUSE_STATS_151", u"Stats"},
	    {u"HELP_TEXT_DIALOG_PLAYERLIST", u"Players"},
	    {u"HELP_TEXT_FRONT_END_06", u"Advanced"},
	    {u"HELP_TEXT_DIALOG_CONTROLOPTIONS", u"Controls"},
	    {u"HELP_TEXT_DIALOG_QUIT_QUESTION", u"Sure?"},
	    {u"HELP_TEXT_DIALOG_AREYOUSUREQUIT", u"Quit game?"},
	    {u"HELP_TEXT_REQUESTER_BOXES_01", u"Yes."},
	    {u"HELP_TEXT_REQUESTER_BOXES_02", u"No."},
	    {u"HELP_TEXT_DIALOG_BACK", u"Back"},
	    {u"HELP_TEXT_DIALOG_DETAIL_00", u"Minimum"},
	    {u"HELP_TEXT_DIALOG_DETAIL_04", u"Maximum"},
	    {u"HELP_TEXT_ACTIONS_HELP", u"Help"},
	    {u"HELP_TEXT_ACTIONS_SELECT", u"Move"},
	    {u"HELP_TEXT_ACTIONS_LEFTMOUSEBUTTON", u"LMB"},
	    {u"HELP_TEXT_ACTIONS_ZOOMON", u"Zoom On"},
	    {u"HELP_TEXT_REQUESTER_BOXES_04", u"OK"},
	    {u"HELP_TEXT_REQUESTER_BOXES_03", u"Cancel"},
	    {u"HELP_TEXT_DIALOG_KEYREMINDER", u"Define a key for"},
	    {u"HELP_TEXT_FRONT_END_12", u"Restart"},
	    {u"HELP_TEXT_DIALOG_RESTART_WARNING", u"Restart?"},
	    {u"HELP_TEXT_DIALOG_RESTART", u"Restarting now."},
	    {u"HELP_TEXT_DIALOG_AERYOUSUREDELETE", u"Delete player %s?"},
	    {u"HELP_TEXT_DIALOG_ADDITION_20", u"New game?"},
	    {u"HELP_TEXT_DIALOG_LOADDEFAULTS", u"Load Defaults"},
	};
	for (const auto& [name, text] : texts)
	{
		script.append(u"ADD_TEXT(1, N, \"").append(name).append(u"\", \"").append(text).append(u"\")\n");
	}
	TextDatabase database;
	database.AddScript(Utf16Script(script));
	return database;
}

using Action = GameMenu::Action;
using Page = GameMenu::Page;

/// Presses and lets go of the mouse button at a point
Action Click(GameMenu& menu, glm::ivec2 point)
{
	menu.MouseMove(point);
	menu.MouseDown(point);
	return menu.MouseUp(point);
}

glm::ivec2 ButtonCentre(size_t index)
{
	return GameMenu::GetButtonRect(index).Centre();
}

glm::ivec2 TabCentre(size_t index)
{
	return Dialog::GetTabRect(index).Centre();
}

struct MenuFixture
{
	NoopRenderer renderer;
	TextDatabase texts = MenuTexts();
	GameFont font = LoadFont();
	GameMenu menu {texts, font, u"aaa", MenuSettings {}};

	MenuFixture() { menu.Open(); }
};

// The arrows and squares are hit in their middle
constexpr glm::ivec2 k_Back {50, 550};
constexpr glm::ivec2 k_OptionsQuit {750, 550};
// The video change notice's OK
constexpr glm::ivec2 k_NoticeOk {400, 354};
// The Mods tab's panel's Settings button, for the mod picked
constexpr glm::ivec2 k_ModSettings {610, 516};
} // namespace

TEST(GameMenu, AModsLineNamesTheModItsVersionAndItsAuthor)
{
	EXPECT_EQ(MenuModLabel(u"Greener Grass", u"1.2", u"Someone"), u"Greener Grass 1.2 (Someone)");
	EXPECT_EQ(MenuModLabel(u"Greener Grass", u"", u""), u"Greener Grass");
	EXPECT_EQ(MenuModLabel(u"Greener Grass", u"", u"Someone"), u"Greener Grass (Someone)");
}

TEST(GameMenu, WithoutTheModsTheOptionsKeepTheOriginalsFiveTabs)
{
	MenuFixture f;
	EXPECT_FALSE(f.menu.HasModsPage());
	EXPECT_TRUE(f.menu.GetMods().empty());
	// the main menu's fourth tab, drawn without a label, does nothing; the fourth and fifth have no label, as the
	// original draws them
	EXPECT_TRUE(f.menu.MainTabLabel(3).empty());
	EXPECT_TRUE(f.menu.MainTabLabel(4).empty());
	EXPECT_FALSE(f.menu.MainTabLabel(0).empty());
	EXPECT_FALSE(f.menu.MainTabLabel(1).empty());
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	Click(f.menu, TabCentre(4));
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	Click(f.menu, ButtonCentre(3));
	// the fifth tab is still the Controls one, at the original's place
	Click(f.menu, TabCentre(4));
	EXPECT_EQ(f.menu.GetPage(), Page::Controls);
}

TEST(GameMenu, GivenTheModsTheMainMenusFourthTabListsThemWithASwitchEach)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::pair<size_t, bool>> asked;
	MenuMods mods {.heading = u"Mod loader 2: 2 mods",
	               .mods = {{.label = u"Alpha", .enabled = false}, {.label = u"Beta 1.0 (B)", .enabled = false}},
	               .onSwitch = [&asked](size_t index, bool on) {
		               asked.emplace_back(index, on);
		               return index == 0; // the second cannot be kept
	               }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	EXPECT_TRUE(menu.HasModsPage());
	EXPECT_EQ(menu.MainTabLabel(3), u"Mods");
	// the Mods page is the main menu's fourth tab, as soon as the menu opens
	Click(menu, TabCentre(3));
	EXPECT_EQ(menu.GetPage(), Page::Mods);
	// the first mod's square at 116, 131 and the second's 64 lower, beside their previews
	Click(menu, {128, 143});
	Click(menu, {128, 207});
	EXPECT_EQ(asked, (std::vector<std::pair<size_t, bool>> {{0, true}, {1, true}}));
	EXPECT_TRUE(menu.GetMods().at(0).enabled);
	EXPECT_FALSE(menu.GetMods().at(1).enabled);
	// its first tab and Back go to the main menu
	Click(menu, TabCentre(0));
	EXPECT_EQ(menu.GetPage(), Page::Main);
	Click(menu, TabCentre(3));
	Click(menu, k_Back);
	EXPECT_EQ(menu.GetPage(), Page::Main);
	// the options' box keeps the original's five tabs, the Controls tab the fifth
	Click(menu, ButtonCentre(3));
	EXPECT_EQ(menu.GetPage(), Page::Options);
	Click(menu, TabCentre(4));
	EXPECT_EQ(menu.GetPage(), Page::Controls);
}

TEST(GameMenu, AModsRowHasAStopSignWhileAModItRequiresIsOffAndAWarningUntilARestart)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	// the beach requires grass and the plants, the plants grass; grass is listed last; all three running
	MenuMods mods {.heading = u"Mod loader 2: 3 mods",
	               .mods = {{.label = u"Playa 1.0", .enabled = true, .name = u"Playa", .required = {2, 1}, .active = true},
	                        {.label = u"Plantas 1.0", .enabled = true, .name = u"Plantas", .required = {2}, .active = true},
	                        {.label = u"Grass 1.0", .enabled = true, .name = u"Grass", .active = true}},
	               .onSwitch = [](size_t, bool) { return true; }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	ASSERT_EQ(menu.GetPage(), Page::Mods);
	using Row = std::optional<std::pair<std::u16string, bool>>;
	using openblack::mod_log::Status;
	// one flat list in the folder's order, each row its name alone, the first picked for the panel; all well, so no
	// Debug button outside debug mode
	EXPECT_EQ(menu.GetModRow(0), Row({u"Playa", false}));
	EXPECT_EQ(menu.GetModRow(1), Row({u"Plantas", false}));
	EXPECT_EQ(menu.GetModRow(2), Row({u"Grass", false}));
	EXPECT_EQ(menu.GetModSelected(), 0u);
	EXPECT_EQ(menu.GetModStatus(0).status, Status::Ok);
	EXPECT_FALSE(menu.IsModsDebugShown());
	// grass, the third row, its square at 116, 259: switched off, it is dimmed and waits for a restart, and both that
	// need it have a stop sign naming it; the Debug button shows
	Click(menu, {128, 271});
	EXPECT_FALSE(menu.GetMods().at(2).enabled);
	EXPECT_EQ(menu.GetModRow(2), Row({u"Grass", true}));
	EXPECT_EQ(menu.GetModStatus(2),
	          (mods_page::RowStatus {.status = Status::Restart, .reason = u"Restart to apply (switched off)"}));
	EXPECT_EQ(menu.GetModStatus(0), (mods_page::RowStatus {.status = Status::Error, .reason = u"Missing: Grass"}));
	EXPECT_EQ(menu.GetModStatus(1), (mods_page::RowStatus {.status = Status::Error, .reason = u"Missing: Grass"}));
	EXPECT_TRUE(menu.IsModsDebugShown());
	// on again, and the plants off: only the beach waits on them
	Click(menu, {128, 271});
	Click(menu, {128, 207});
	EXPECT_FALSE(menu.GetMods().at(1).enabled);
	EXPECT_EQ(menu.GetModStatus(2).status, Status::Ok);
	EXPECT_EQ(menu.GetModStatus(0), (mods_page::RowStatus {.status = Status::Error, .reason = u"Missing: Plantas"}));
	EXPECT_EQ(menu.GetModStatus(1).status, Status::Restart);
	// the beach's panel says what it needs and why it cannot run; its mod.txt gives no online role, so no line of it
	const auto panel = menu.GetModPanel();
	EXPECT_EQ(panel.title, u"Playa");
	EXPECT_EQ(panel.needsLabel, u"Needs:");
	EXPECT_EQ(panel.needs, (std::vector<std::u16string> {u"Grass", u"Plantas"}));
	EXPECT_EQ(panel.lines, (std::vector<std::u16string> {u"Cannot run: Plantas, switched off"}));
	// it has no settings: the panel shows no Settings button
	EXPECT_FALSE(menu.IsModSettingsShown());
	// its two icons, and no third; a click on the second picks the plants
	ASSERT_TRUE(menu.GetModPanelIcon(false, 1).has_value());
	EXPECT_FALSE(menu.GetModPanelIcon(false, 2).has_value());
	EXPECT_FALSE(menu.GetModPanelIcon(true, 0).has_value());
	Click(menu, menu.GetModPanelIcon(false, 1)->Centre());
	EXPECT_EQ(menu.GetModSelected(), 1u);
	EXPECT_EQ(menu.GetModRow(1), Row({u"Plantas", true}));
	EXPECT_EQ(menu.GetModPanel().neededBy, (std::vector<std::u16string> {u"Playa"}));
}

TEST(GameMenu, ARowsSignOpensTheDebugPanelAtItsModsLinesAndExportWritesTheReport)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	int exported = 0;
	// grass said an error at the start, the beach a warning; the loader nothing of its own
	MenuMods mods {.heading = u"Mod loader 2: 2 mods",
	               .mods = {{.label = u"Beach", .enabled = true, .name = u"Beach", .active = true},
	                        {.label = u"Grass", .enabled = true, .name = u"Grass", .active = true, .error = u"bad grass"}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .linesOf = [](std::optional<size_t> mod) -> std::vector<openblack::mod_log::Line> {
		               if (mod == 0)
		               {
			               return {{.severity = openblack::mod_log::Severity::Info, .text = "loaded"},
			                       {.severity = openblack::mod_log::Severity::Warning, .text = "slow"}};
		               }
		               if (mod == 1)
		               {
			               return {{.severity = openblack::mod_log::Severity::Error, .text = "bad grass"}};
		               }
		               return {};
	               },
	               .onExport =
	                   [&exported] {
		                   ++exported;
		                   return std::u16string(u"Player/mods_report.txt");
	                   }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	EXPECT_EQ(menu.GetModStatus(1),
	          (mods_page::RowStatus {.status = openblack::mod_log::Status::Error, .reason = u"bad grass"}));
	EXPECT_TRUE(menu.IsModsDebugShown());
	EXPECT_FALSE(menu.IsModsDebugOpen());
	// grass's stop sign, at the second row's right end: the debug panel opens at its lines, in the panel's place
	Click(menu, {mods_page::k_TabLayout.listRight - 13, 120 + 64 + 24});
	ASSERT_TRUE(menu.IsModsDebugOpen());
	const auto& rows = menu.GetModsDebugRows();
	// each mod's name, then its lines under it, a long line wrapped to the panel onto rows indented further
	ASSERT_GE(rows.size(), 4u);
	EXPECT_EQ(rows[0], u"Beach");
	EXPECT_TRUE(rows[1].starts_with(u"  WARNING"));
	const auto grass = std::ranges::find(rows, std::u16string(u"Grass"));
	ASSERT_NE(grass, rows.end());
	// the rows' words joined, the indents and the wrap's breaks left out
	const auto joined = [](auto first, auto last) {
		std::u16string text;
		for (auto row = first; row != last; ++row)
		{
			std::ranges::copy_if(*row, std::back_inserter(text), [](char16_t c) { return c != u' '; });
		}
		return text;
	};
	EXPECT_NE(joined(rows.begin() + 1, grass).find(u"slow"), std::u16string::npos);
	EXPECT_NE(joined(grass + 1, rows.end()).find(u"ERROR"), std::u16string::npos);
	EXPECT_NE(joined(grass + 1, rows.end()).find(u"badgrass"), std::u16string::npos);
	// all its rows fit, so it stays at the first
	EXPECT_EQ(menu.GetModsDebugFirst(), 0u);
	// Export writes the report and says where
	Click(menu, {(mods_page::k_TabLayout.panelLeft + mods_page::k_TabLayout.panelRight) / 2,
	             mods_page::k_TabLayout.settingsTop + 16});
	EXPECT_EQ(exported, 1);
	EXPECT_EQ(menu.GetModsNotice(), u"Exported: Player/mods_report.txt");
	// the Debug button closes it, the mod's panel back
	Click(menu, {365, 546});
	EXPECT_FALSE(menu.IsModsDebugOpen());
	EXPECT_EQ(menu.GetModPanel().title, u"Beach");
}

TEST(GameMenu, ALongDescriptionScrollsUnderTheWheelOverIt)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::u16string description;
	for (int i = 0; i < 80; ++i)
	{
		description += u"words and more words ";
	}
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Long", .enabled = true, .name = u"Long", .description = description}},
	               .onSwitch = [](size_t, bool) { return true; }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	ASSERT_EQ(menu.GetPage(), Page::Mods);
	const auto rows = menu.GetModDescriptionRows().size();
	ASSERT_GT(rows, 10u);
	EXPECT_EQ(menu.GetModDescriptionFirst(), 0u);
	// the plan of a mod with no icons and no lines: its description's first row
	const auto plan = mods_page::PlanPanel(0, 0, 0);
	menu.Wheel({600, plan.descriptionTop + 4}, -2);
	EXPECT_EQ(menu.GetModDescriptionFirst(), 2u);
	// never past its last page
	menu.Wheel({600, plan.descriptionTop + 4}, -1000);
	EXPECT_EQ(menu.GetModDescriptionFirst(), rows - plan.descriptionRows);
	// over the list, the wheel scrolls the list
	menu.Wheel({200, 300}, 1);
	EXPECT_EQ(menu.GetModDescriptionFirst(), rows - plan.descriptionRows);
}

TEST(GameMenu, SwitchingAModOnSwitchesOnItsLibrariesWhichStayOnWhileItIs)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::pair<size_t, bool>> asked;
	// the plants require nature, a library requiring world, a library; all off
	MenuMods mods {.heading = u"Mod loader 2: 3 mods",
	               .mods = {{.label = u"World", .name = u"World", .library = true},
	                        {.label = u"Nature", .name = u"Nature", .required = {0}, .library = true},
	                        {.label = u"Plants", .name = u"Plants", .required = {1}}},
	               .onSwitch = [&asked](size_t index, bool on) {
		               asked.emplace_back(index, on);
		               return true;
	               }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	using Row = std::optional<std::pair<std::u16string, bool>>;
	EXPECT_EQ(menu.GetModRow(0), Row({u"World", true}));
	EXPECT_EQ(menu.GetModRow(1), Row({u"Nature", true}));
	// the library's panel names the mod that needs it
	EXPECT_EQ(menu.GetModPanel().neededBy, (std::vector<std::u16string> {u"Nature"}));
	// the plants, the third row: their square at 116, 259
	Click(menu, {128, 271});
	EXPECT_EQ(asked, (std::vector<std::pair<size_t, bool>> {{2, true}, {1, true}, {0, true}}));
	EXPECT_TRUE(menu.GetMods().at(0).enabled);
	EXPECT_TRUE(menu.GetMods().at(1).enabled);
	EXPECT_EQ(menu.GetModsNotice(), u"Also switched on, needed by Plants: Nature, World");
	// nature, the second row, stays on while the plants are
	Click(menu, {128, 207});
	EXPECT_TRUE(menu.GetMods().at(1).enabled);
	EXPECT_EQ(menu.GetModsNotice(), u"Nature is a library that Plants needs: switch that off first");
	EXPECT_EQ(asked.size(), 3u);
	// the plants off, and then nature goes off
	Click(menu, {128, 271});
	Click(menu, {128, 207});
	EXPECT_FALSE(menu.GetMods().at(1).enabled);
	EXPECT_EQ(menu.GetModsNotice(), u"");
}

TEST(GameMenu, AModsSettingsPageChangesItsSettingsThroughTheGame)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::tuple<size_t, size_t, int64_t>> asked;
	MenuMods mods {
	    .heading = u"Mod loader 2: 1 mod",
	    .mods =
	        {{.label = u"Grass",
	          .settings = {{.label = u"Wild herds", .kind = 0, .value = 0},
	                       {.label = u"Density", .kind = 2, .most = 2, .choices = {u"low", u"normal", u"high"}, .value = 1}}}},
	    .onSwitch = [](size_t, bool) { return true; },
	    .onSetting =
	        [&asked](size_t mod, size_t setting, int64_t value) {
		        asked.emplace_back(mod, setting, value);
		        return true;
	        }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	ASSERT_EQ(menu.GetPage(), Page::Mods);
	// the row's Settings button, from 610 to 750
	Click(menu, k_ModSettings);
	EXPECT_EQ(menu.GetPage(), Page::ModSettings);
	EXPECT_EQ(menu.GetSettingsMod(), 0u);
	// the toggle's square at 420, 120, and the choice's button below it, each click the next
	Click(menu, {432, 132});
	Click(menu, {560, 184});
	EXPECT_EQ(asked, (std::vector<std::tuple<size_t, size_t, int64_t>> {{0, 0, 1}, {0, 1, 2}}));
	Click(menu, k_Back);
	EXPECT_EQ(menu.GetPage(), Page::Mods);
}

TEST(GameMenu, AChangedPlaySettingsModSaysItAppliesFromTheNextLand)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Herds",
	                         .enabled = true,
	                         .settings = {{.label = u"Wild herds", .kind = 0, .value = 0, .play = true, .running = 0}},
	                         .name = u"Herds",
	                         .active = true}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .onSetting = [](size_t, size_t, int64_t) { return true; }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	EXPECT_EQ(menu.GetModStatus(0).status, openblack::mod_log::Status::Ok);
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	// the toggle on: the game plays with it off until the next land
	Click(menu, {432, 132});
	EXPECT_EQ(menu.GetModStatus(0),
	          (mods_page::RowStatus {.status = openblack::mod_log::Status::Restart, .reason = u"Applies from the next land"}));
	// back as it plays: all well again
	Click(menu, {432, 132});
	EXPECT_EQ(menu.GetModStatus(0).status, openblack::mod_log::Status::Ok);
}

TEST(GameMenu, AnObjectPanelGroupsFoldsSearchesAndSwitchesItsItems)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::tuple<size_t, size_t, int64_t>> asked;
	// three kinds, each its switch: rye and tall grass in the grass group, a rock on its own
	MenuMods mods {
	    .heading = u"Mod loader 2: 1 mod",
	    .mods = {{.label = u"Plants",
	              .settings = {{.label = u"On", .kind = 0, .value = 1, .name = "kinds.rye.on", .itemLabel = u"Rye"},
	                           {.label = u"On", .kind = 0, .value = 1, .name = "kinds.tall.on", .itemLabel = u"Tall grass"},
	                           {.label = u"On", .kind = 0, .value = 1, .name = "kinds.rock.on", .itemLabel = u"Rock"}},
	              .objects = {{.list = "kinds",
	                           .groups = {u"Grass", u"Grass", u""},
	                           .pictured = {false, false, false},
	                           .switchField = "on"}}}},
	    .onSwitch = [](size_t, bool) { return true; },
	    .onSetting =
	        [&asked](size_t mod, size_t setting, int64_t value) {
		        asked.emplace_back(mod, setting, value);
		        return true;
	        }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	// the rock first, alone; then the grass group's header and its two, the first picked
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"Rock", u"- Grass", u"Rye", u"Tall grass"}));
	// the header's fold box, under the search box (120 to 148) and the rock's row (156 to 226): folded, then open
	Click(menu, {72, 241});
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"Rock", u"+ Grass"}));
	Click(menu, {72, 241});
	EXPECT_EQ(menu.GetObjectRows().size(), 4u);
	// "TALL" typed in the search box: only the tall grass, under its header
	Click(menu, {150, 134});
	menu.TextInput(u"TALL");
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"- Grass", u"Tall grass"}));
	// the header's switch, all its items on: a click switches both off
	asked.clear();
	Click(menu, {100, 170});
	EXPECT_EQ(asked, (std::vector<std::tuple<size_t, size_t, int64_t>> {{0, 0, 0}, {0, 1, 0}}));
	// the page made again keeps the search
	menu.Update(0.1f);
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"- Grass", u"Tall grass"}));
}

TEST(GameMenu, ALandsStripShowsEachLandsTexturesAndThePickedOnesWords)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	using Picture = MenuMods::Mod::Objects::StripPicture;
	MenuMods mods {
	    .heading = u"Mod loader 2: 1 mod",
	    .mods =
	        {{.label = u"Terrain",
	          .settings =
	              {{.label = u"Tiling", .kind = 2, .most = 1, .choices = {u"same", u"x2"}, .name = "land_tiling.land1.tiling"},
	               {.label = u"Tiling", .kind = 2, .most = 1, .choices = {u"same", u"x2"}, .name = "land_tiling.land2.tiling"}},
	          .objects = {{.list = "land_tiling",
	                       .groups = {u"", u""},
	                       .pictured = {false, false},
	                       .labels = {u"Land1", u"Land2"},
	                       .strips = {{Picture {.file = u"assets/textures/lands/Land1/Land1_Grass_1.png",
	                                            .words = u"Meadow Grass",
	                                            .source = u"Words: from its name (renamed)"},
	                                   Picture {.file = u"assets/textures/lands/Land1/Land1_Sand_1.png",
	                                            .words = u"Desert Sand",
	                                            .source = u"Words: the library's default",
	                                            .edited = true}},
	                                  {}}}}}},
	    .onSwitch = [](size_t, bool) { return true; },
	    .onSetting = [](size_t, size_t, int64_t) { return true; }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	// a row a land by the mod's labels, the first picked, its first texture's lines
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"Land1", u"Land2"}));
	EXPECT_EQ(menu.GetObjectPictureLines(), (std::vector<std::u16string> {u"Land1_Grass_1.png", u"Meadow Grass",
	                                                                      u"Words: from its name (renamed)", u"As exported"}));
	// Land1's second texture, its row from 156, the pictures from x 176 every 70: its lines
	Click(menu, {176 + 70 + 32, 156 + 32});
	EXPECT_EQ(menu.GetObjectPictureLines(),
	          (std::vector<std::u16string> {u"Land1_Sand_1.png", u"Desert Sand", u"Words: the library's default", u"Edited"}));
	// Land2's label: picked, it has no textures to say
	Click(menu, {100, 156 + 70 + 32});
	EXPECT_EQ(menu.GetObjectRows(), (std::vector<std::u16string> {u"Land1", u"Land2"}));
	EXPECT_TRUE(menu.GetObjectPictureLines().empty());
}

TEST(GameMenu, APresetPickedShowsTheValuesItGaveTheOtherSettings)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	// a preset, low or lush, over a density the game sets to 150 when lush is picked
	int64_t density = 100;
	MenuMods mods {
	    .heading = u"Mod loader 2: 1 mod",
	    .mods =
	        {{.label = u"Grass",
	          .settings = {{.label = u"Preset", .kind = 2, .most = 1, .choices = {u"low", u"lush"}, .value = 0, .preset = true},
	                       {.label = u"Density", .kind = 1, .most = 200, .step = 10, .value = 100}}}},
	    .onSwitch = [](size_t, bool) { return true; },
	    .onSetting =
	        [&density](size_t /*mod*/, size_t setting, int64_t value) {
		        if (setting == 0)
		        {
			        density = value == 1 ? 150 : 50;
		        }
		        return true;
	        },
	    .valuesOf =
	        [&density](size_t /*mod*/) {
		        return std::vector<int64_t> {1, density};
	        }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	// the preset's button, the first row: lush; the page is made again with the density the game gave
	Click(menu, {560, 136});
	menu.Update(0.1f);
	EXPECT_EQ(menu.GetPage(), Page::ModSettings);
	EXPECT_EQ(menu.GetMods().at(0).settings.at(0).value, 1);
	EXPECT_EQ(menu.GetMods().at(0).settings.at(1).value, 150);
}

TEST(GameMenu, AListsArrowsStepThroughItsItemsAndItsFieldsFollowThePickedOne)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::tuple<size_t, size_t, int64_t>> asked;
	// a list of three kinds, a switch each: grass and moss on, fern off
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Plants",
	                         .settings = {{.label = u"On",
	                                       .kind = 0,
	                                       .value = 1,
	                                       .name = "kinds.grass.on",
	                                       .itemLabel = u"Grass",
	                                       .listLabel = u"Kinds"},
	                                      {.label = u"On",
	                                       .kind = 0,
	                                       .value = 0,
	                                       .name = "kinds.fern.on",
	                                       .itemLabel = u"Fern",
	                                       .listLabel = u"Kinds"},
	                                      {.label = u"On",
	                                       .kind = 0,
	                                       .value = 1,
	                                       .name = "kinds.moss.on",
	                                       .itemLabel = u"Moss",
	                                       .listLabel = u"Kinds"}}}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .onSetting =
	                   [&asked](size_t mod, size_t setting, int64_t value) {
		                   asked.emplace_back(mod, setting, value);
		                   return true;
	                   }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 0u);
	// the right arrow at the row's end (758 to 790) twice: the third kind, the moss, whose switch is the one shown
	Click(menu, {774, 136});
	Click(menu, {774, 136});
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 2u);
	Click(menu, {432, 180});
	EXPECT_EQ(asked, (std::vector<std::tuple<size_t, size_t, int64_t>> {{0, 2, 0}}));
	// the left arrow at the row's start (420 to 452): the fern, then the grass, then round to the moss
	Click(menu, {436, 136});
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 1u);
	Click(menu, {436, 136});
	Click(menu, {436, 136});
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 2u);
	// and the right arrow past the last round to the first, the grass
	Click(menu, {774, 136});
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 0u);
	Click(menu, {432, 180});
	EXPECT_EQ(asked.back(), (std::tuple<size_t, size_t, int64_t> {0, 0, 0}));
}

TEST(GameMenu, TheModsListOfMoreModsThanRowsScrollsByItsBarAndTheWheel)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	MenuMods mods {.heading = u"Mod loader 2: 20 mods", .onSwitch = [](size_t, bool) { return true; }};
	for (int i = 0; i < 20; ++i)
	{
		mods.mods.push_back({.label = u"Mod " + ToUtf16(std::to_string(i)), .name = u"Mod"});
	}
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	// six rows of the twenty, and the bar beside them
	EXPECT_TRUE(menu.IsModsBarShown());
	EXPECT_TRUE(menu.IsModRowShown(0));
	EXPECT_TRUE(menu.IsModRowShown(5));
	EXPECT_FALSE(menu.IsModRowShown(6));
	// three notches down: the rows from the fourth; the wheel past the end stops at the last six, and back up at the
	// first
	menu.Wheel({400, 300}, -3);
	EXPECT_EQ(menu.GetModsScroll(), 3u);
	EXPECT_FALSE(menu.IsModRowShown(2));
	EXPECT_TRUE(menu.IsModRowShown(8));
	menu.Wheel({400, 300}, -100);
	EXPECT_EQ(menu.GetModsScroll(), 14u);
	EXPECT_TRUE(menu.IsModRowShown(19));
	menu.Wheel({400, 300}, 100);
	EXPECT_EQ(menu.GetModsScroll(), 0u);
	// a press on the bar, right of the list, below its thumb: a page of rows down
	Click(menu, {mods_page::k_TabLayout.barLeft + (List::GetScrollBarWidth() / 2), 470});
	EXPECT_EQ(menu.GetModsScroll(), 6u);
	EXPECT_TRUE(menu.IsModRowShown(6));
	// the first row shown at the first row's place: its switch takes the click there
	EXPECT_EQ(menu.GetMods().at(6).enabled, false);
	Click(menu, {128, 143});
	EXPECT_EQ(menu.GetMods().at(6).enabled, true);
}

TEST(GameMenu, AListSettingShowsItsPickedItemsFieldsAndASetABoxForEachValue)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::tuple<size_t, size_t, int64_t>> asked;
	// a set alone, then a list of two plant kinds of one field each
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Plants",
	                         .settings = {{.label = u"Biomes",
	                                       .kind = 3,
	                                       .most = 7,
	                                       .choices = {u"meadow", u"forest", u"jungle"},
	                                       .value = 1,
	                                       .name = "biomes"},
	                                      {.label = u"On",
	                                       .kind = 0,
	                                       .value = 1,
	                                       .name = "kinds.grass.on",
	                                       .itemLabel = u"Grass",
	                                       .listLabel = u"Kinds"},
	                                      {.label = u"On",
	                                       .kind = 0,
	                                       .value = 0,
	                                       .name = "kinds.fern.on",
	                                       .itemLabel = u"Fern",
	                                       .listLabel = u"Kinds"}}}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .onSetting =
	                   [&asked](size_t mod, size_t setting, int64_t value) {
		                   asked.emplace_back(mod, setting, value);
		                   return true;
	                   }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	// the set's second box, on the row under its label, a column to the right of the first: the set's columns as its
	// widest name leaves room for across the page (mods_page::SetColumnsFor, PlaceSet); forest added to meadow
	constexpr int k_SetLeft = 60 + mods_page::k_SetIndent;
	const int right = mods_page::ColumnsOf(false).valueRight;
	float widest = 0.0f;
	for (const auto* choice : {u"meadow", u"forest", u"jungle"})
	{
		widest = std::max(widest, font.GetWidth(choice, static_cast<float>(DialogPainter::MidTextSize())));
	}
	const auto setColumns = mods_page::SetColumnsFor(right - k_SetLeft, static_cast<int>(std::ceil(widest)));
	ASSERT_GE(setColumns, 2u);
	const auto boxes = mods_page::PlaceSet(3, setColumns, k_SetLeft, right, mods_page::k_SettingsTop);
	EXPECT_EQ(boxes[1].top, mods_page::k_SettingsTop + mods_page::k_SetLabelRow);
	EXPECT_EQ(boxes[1].left, k_SetLeft + ((right - k_SetLeft) / static_cast<int>(setColumns)));
	Click(menu, {boxes[1].left + 12, boxes[1].top + 12});
	// the list on a page of its own, after Next: its item button on the first row picks the fern; its On box, the
	// second row, is then the one shown
	Click(menu, {750, 550});
	menu.Update(0.1f);
	ASSERT_EQ(menu.GetSettingsPageNumber(), 1u);
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 0u);
	Click(menu, {560, 136});
	EXPECT_EQ(menu.GetSettingsListItem("kinds"), 1u);
	Click(menu, {432, 180});
	EXPECT_EQ(asked, (std::vector<std::tuple<size_t, size_t, int64_t>> {{0, 0, 3}, {0, 2, 1}}));
}

TEST(GameMenu, AListsPreviewIsAskedForEachFrameWithThePickedItemAndTurnsWithTheMouse)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	struct Asked
	{
		std::string list;
		std::string item;
		std::vector<std::pair<std::string, int64_t>> values;
		float yaw {0.0f};
	};
	std::vector<Asked> asked;
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Plants",
	                         .settings = {{.label = u"Density",
	                                       .kind = 1,
	                                       .most = 200,
	                                       .step = 10,
	                                       .value = 100,
	                                       .name = "kinds.grass.density",
	                                       .itemLabel = u"Grass",
	                                       .listLabel = u"Kinds"},
	                                      {.label = u"Density",
	                                       .kind = 1,
	                                       .most = 200,
	                                       .step = 10,
	                                       .value = 40,
	                                       .name = "kinds.fern.density",
	                                       .itemLabel = u"Fern",
	                                       .listLabel = u"Kinds"}},
	                         .previewLists = {"kinds"}}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .previewOf = [&asked](size_t, const std::string& list, const std::string& item,
	                                     std::span<const std::pair<std::string, int64_t>> values, float,
	                                     float yaw) -> std::shared_ptr<const openblack::graphics::Texture2D> {
		               asked.push_back({.list = list, .item = item, .values = {values.begin(), values.end()}, .yaw = yaw});
		               return nullptr;
	               }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	// with no setting alone, the Settings button; the page has its preview on the right, from 560, 120
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	ASSERT_NE(menu.GetSettingsPreview(), nullptr);
	EXPECT_EQ(menu.GetSettingsPreview()->rect.min, glm::ivec2(560, 120));
	menu.Update(0.1f);
	ASSERT_FALSE(asked.empty());
	EXPECT_EQ(asked.back().list, "kinds");
	EXPECT_EQ(asked.back().item, "grass");
	EXPECT_EQ(asked.back().values, (std::vector<std::pair<std::string, int64_t>> {{"density", 100}}));
	// the item button, beside the preview from 310 to 540: the fern
	Click(menu, {420, 136});
	menu.Update(0.1f);
	EXPECT_EQ(asked.back().item, "fern");
	EXPECT_EQ(asked.back().values, (std::vector<std::pair<std::string, int64_t>> {{"density", 40}}));
}

TEST(GameMenu, AModsManySettingsGoInPagesTurnedByNextAndPrevious)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	MenuMods::Mod mod {.label = u"Plants"};
	for (int i = 0; i < 10; ++i)
	{
		mod.settings.push_back({.label = u"On", .kind = 0, .name = "on_" + std::to_string(i)});
	}
	MenuMods mods {.heading = u"Mods", .mods = {std::move(mod)}, .onSwitch = [](size_t, bool) { return true; }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	EXPECT_EQ(menu.GetSettingsPageCount(), 2u);
	EXPECT_EQ(menu.GetSettingsPageNumber(), 0u);
	// Next at the bottom right, as the options' Quit; the page is made again at the next update
	Click(menu, {750, 550});
	menu.Update(0.1f);
	EXPECT_EQ(menu.GetSettingsPageNumber(), 1u);
	// Previous a third across the bottom
	Click(menu, {320, 550});
	menu.Update(0.1f);
	EXPECT_EQ(menu.GetSettingsPageNumber(), 0u);
}

TEST(GameMenu, AModsSettingsInSectionsHaveTheirHeadingsAndTheListItsOwn)
{
	NoopRenderer renderer;
	const TextDatabase texts = MenuTexts();
	const GameFont font = LoadFont();
	std::vector<std::tuple<size_t, size_t, int64_t>> asked;
	// a General heading over two switches, then a list of kinds: General on the first page, the kinds on the second
	MenuMods mods {.heading = u"Mod loader 2: 1 mod",
	               .mods = {{.label = u"Plants",
	                         .settings = {{.label = u"General", .kind = 5, .most = 0, .name = "general"},
	                                      {.label = u"Wind", .kind = 0, .value = 1, .name = "wind"},
	                                      {.label = u"Bend", .kind = 0, .value = 0, .name = "bend"},
	                                      {.label = u"On",
	                                       .kind = 0,
	                                       .value = 1,
	                                       .name = "kinds.grass.on",
	                                       .itemLabel = u"Grass",
	                                       .listLabel = u"Each kind"}}}},
	               .onSwitch = [](size_t, bool) { return true; },
	               .onSetting =
	                   [&asked](size_t mod, size_t setting, int64_t value) {
		                   asked.emplace_back(mod, setting, value);
		                   return true;
	                   }};
	GameMenu menu {texts, font, u"aaa", MenuSettings {}, std::move(mods)};
	menu.Open();
	Click(menu, TabCentre(3));
	Click(menu, k_ModSettings);
	ASSERT_EQ(menu.GetPage(), Page::ModSettings);
	EXPECT_EQ(menu.GetSettingsPageCount(), 2u);
	// the heading's row from 120, 40 high: the bend's switch on the second row under it, from 208
	Click(menu, {432, mods_page::k_SettingsTop + mods_page::k_SectionHeight + mods_page::k_SettingsRowSpacing + 12});
	EXPECT_EQ(asked, (std::vector<std::tuple<size_t, size_t, int64_t>> {{0, 2, 1}}));
	// the kinds' page: their heading, then the picker, then the grass's switch
	Click(menu, {750, 550});
	menu.Update(0.1f);
	ASSERT_EQ(menu.GetSettingsPageNumber(), 1u);
	Click(menu, {432, mods_page::k_SettingsTop + mods_page::k_SectionHeight + mods_page::k_SettingsRowSpacing + 12});
	EXPECT_EQ(asked.back(), (std::tuple<size_t, size_t, int64_t> {0, 3, 0}));
}

TEST(GameMenu, IsLaidOutAsTheOriginal)
{
	// The main menu's 440 by 70 buttons 80 apart, from 145 down
	EXPECT_EQ(GameMenu::GetButtonRect(0).min, glm::ivec2(180, 145));
	EXPECT_EQ(GameMenu::GetButtonRect(0).max, glm::ivec2(620, 215));
	EXPECT_EQ(GameMenu::GetButtonRect(4).min, glm::ivec2(180, 465));
	// The main menu's tabs: a fifth of the box's width each, along its top
	EXPECT_EQ(Dialog::GetTabRect(0).min, glm::ivec2(10, 10));
	EXPECT_EQ(Dialog::GetTabRect(0).max, glm::ivec2(166, 50));
	EXPECT_EQ(Dialog::GetTabRect(4).max, glm::ivec2(790, 50));
}

TEST(GameMenu, GreetsThePlayer)
{
	const MenuFixture f;
	EXPECT_EQ(f.menu.GetWelcome(), u"Welcome aaa");
	EXPECT_EQ(f.menu.GetButtonLabel(0), u"Continue");
	EXPECT_EQ(f.menu.GetButtonLabel(4), u"Quit");
	// The player's creature takes their name until they give it another
	EXPECT_EQ(f.menu.GetSettings().creatureName, u"aaa");
}

TEST(GameMenu, FadesInAndOut)
{
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	GameMenu menu(texts, font, u"aaa", MenuSettings {});
	EXPECT_FALSE(menu.IsVisible());
	menu.Open();
	EXPECT_TRUE(menu.IsOpen());
	menu.Update(0.6f);
	menu.Close();
	EXPECT_FALSE(menu.IsOpen());
	EXPECT_TRUE(menu.IsVisible());
	menu.Update(0.1f);
	EXPECT_TRUE(menu.IsVisible());
	menu.Update(0.11f);
	EXPECT_FALSE(menu.IsVisible());
	// A page shown over the first and the menu closed at once: the page fades out as the menu did, the first gone
	menu.Open();
	menu.Update(0.6f);
	menu.ShowPage(GameMenu::Page::Options, GameMenu::PageSwitch::CrossFade);
	menu.Close();
	menu.Update(0.1f);
	EXPECT_TRUE(menu.IsVisible());
	menu.Update(0.11f);
	EXPECT_FALSE(menu.IsVisible());
}

TEST(StatisticsBoxLayout, ABoxWithTabsIsFortyDeeperBelowTheMiddle)
{
	// 780 by 500: from 250 above the middle of the dialog space to 290 below it
	EXPECT_EQ(TabbedBox({780, 500}).min, glm::ivec2(10, 50));
	EXPECT_EQ(TabbedBox({780, 500}).max, glm::ivec2(790, 590));
	EXPECT_EQ(StatisticsBox::k_Box.min, Dialog::k_Box.min);
	EXPECT_EQ(StatisticsBox::k_Box.max, Dialog::k_Box.max);
}

TEST(GameMenu, ButtonsActWhenLetGoOverTheOneTheyWentDownOn)
{
	MenuFixture f;
	EXPECT_EQ(Click(f.menu, ButtonCentre(0)), Action::Continue);
	EXPECT_EQ(Click(f.menu, ButtonCentre(1)), Action::StartSkirmish);
	EXPECT_EQ(Click(f.menu, ButtonCentre(2)), Action::JoinOnline);
	// The Statistics tab opens the Game Statistics box over the menu, and its first tab returns to the menu
	EXPECT_EQ(Click(f.menu, TabCentre(1)), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Statistics);
	EXPECT_EQ(Click(f.menu, {75, 30}), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	// Tabs without a label take no clicks
	EXPECT_EQ(Click(f.menu, TabCentre(3)), Action::None);
	// Between the buttons
	EXPECT_EQ(Click(f.menu, {400, 220}), Action::None);

	// Let go over another button
	f.menu.MouseDown(ButtonCentre(0));
	f.menu.MouseMove(ButtonCentre(2));
	EXPECT_EQ(f.menu.MouseUp(ButtonCentre(2)), Action::None);

	// Closed, it takes no clicks
	f.menu.Close();
	EXPECT_EQ(Click(f.menu, ButtonCentre(0)), Action::None);
}

TEST(GameMenu, InsideTheTempleTheFirstTabClosesTheOptionsWithoutTheMainMenu)
{
	MenuFixture f;
	f.menu.SetInsideTemple(true);
	f.menu.ShowPage(Page::Options, GameMenu::PageSwitch::Replace);
	ASSERT_EQ(f.menu.GetPage(), Page::Options);
	// The first tab (the World Room's, inside) has no page of its own: the dialogs go and no main menu shows
	Click(f.menu, TabCentre(0));
	EXPECT_FALSE(f.menu.IsOpen());
}

// Inside the temple the options room shows the options on their own: going back from any of their pages, by Back or
// Escape, closes them (and the room goes back to the main hall) rather than showing the main menu, and the options page
// has no Quit arrow
TEST(GameMenu, InsideTheTempleGoingBackClosesTheOptions)
{
	for (const auto page : {Page::Options, Page::Players, Page::Advanced, Page::Controls})
	{
		MenuFixture f;
		f.menu.SetInsideTemple(true);
		f.menu.ShowPage(page, GameMenu::PageSwitch::Replace);
		EXPECT_EQ(Click(f.menu, k_Back), Action::None);
		EXPECT_FALSE(f.menu.IsOpen());

		f.menu.Open();
		f.menu.ShowPage(page, GameMenu::PageSwitch::Replace);
		EXPECT_EQ(f.menu.Escape(), Action::None);
		EXPECT_FALSE(f.menu.IsOpen());
	}

	MenuFixture f;
	f.menu.SetInsideTemple(true);
	f.menu.ShowPage(Page::Options, GameMenu::PageSwitch::Replace);
	EXPECT_EQ(Click(f.menu, k_OptionsQuit), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_TRUE(f.menu.IsOpen());
	// The other tabs still move between the pages
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Advanced);

	// Out of the temple again, Back goes to the main menu and the options page has its Quit arrow
	f.menu.SetInsideTemple(false);
	Click(f.menu, TabCentre(1));
	Click(f.menu, k_Back);
	EXPECT_TRUE(f.menu.IsOpen());
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	f.menu.ShowPage(Page::Options, GameMenu::PageSwitch::Replace);
	EXPECT_EQ(Click(f.menu, k_OptionsQuit), Action::None);
	EXPECT_TRUE(f.menu.IsAskingToQuit());
}

TEST(GameMenu, OptionsOpenTheOptionsTabs)
{
	MenuFixture f;
	EXPECT_EQ(Click(f.menu, ButtonCentre(3)), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Options);
	Click(f.menu, TabCentre(2));
	EXPECT_EQ(f.menu.GetPage(), Page::Players);
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Advanced);
	Click(f.menu, TabCentre(4));
	EXPECT_EQ(f.menu.GetPage(), Page::Controls);
	Click(f.menu, TabCentre(1));
	EXPECT_EQ(f.menu.GetPage(), Page::Options);
	// Back, or the Main Menu tab, goes back to the first page
	Click(f.menu, k_Back);
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(0));
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	// Opening the menu again starts on the first page
	Click(f.menu, ButtonCentre(3));
	f.menu.Close();
	f.menu.Open();
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
}

// As the original's, the menu's lists scroll by their bar and the keys only: no control of the menu takes the wheel,
// which the menu swallows (GameInterface); the menu's wheel turns only the Mods page's list, a page of the mod
// loader's, and the Controls list's bar still pages it down
TEST(GameMenu, TheListsScrollByTheirBarAndNotTheWheel)
{
	static_assert(!TakesTheWheel<List>);
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);
	f.menu.Wheel({400, 300}, -3);
	EXPECT_EQ(f.menu.GetControls().GetScroll(), 0.0f);
	// a press on the bar below its thumb, at the foot of the list (100, 120 to 700, 440)
	Click(f.menu, {695, 430});
	EXPECT_GT(f.menu.GetControls().GetScroll(), 0.0f);
}

// A press on a list's bar above or below its thumb pages it, as the original's list: by the list's width less 20 (the
// Controls list is 600 wide, so 580), kept between its top and its end
TEST(GameMenu, TheBarPagesByTheListsWidthLessTwenty)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);
	const auto& list = f.menu.GetControls();
	const float most = static_cast<float>(std::max(0, list.GetContentHeight() - list.rect.Height() + List::k_EndSpace));
	ASSERT_GT(most, 20.0f);
	Click(f.menu, {695, 430});
	EXPECT_EQ(list.GetScroll(), std::min(580.0f, most));
	// and a press above the thumb pages back up, no further than the top
	Click(f.menu, {695, 125});
	EXPECT_EQ(list.GetScroll(), 0.0f);
}

namespace
{
std::vector<List::Item> ListItems(size_t count)
{
	return std::vector<List::Item>(count, List::Item {.text = u"A", .mouseCell = std::nullopt, .mouseMirrored = false});
}
} // namespace

// As the original's list, its end is where its last item ends 8 above the list's foot: ten items of 20 and their gap
// of 6 are 260 tall, so a 100 tall list pages down to 168, not 160
TEST(GameMenu, AListsEndLeavesEightBelowItsLastItem)
{
	NoopRenderer renderer;
	const GameFont font = LoadFont();
	List list(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 20, false, true, true);
	list.SetItems(ListItems(10));
	ASSERT_EQ(list.GetContentHeight(), 260);
	// a press on the bar at its foot, below the thumb: a page of 180, kept at the end
	list.MouseDown({199, 99});
	EXPECT_EQ(list.GetScroll(), 168.0f);
}

// As the original's list, whose rows are all deleted before new ones are added, new items leave the list at its top
TEST(GameMenu, NewItemsPutAListBackAtItsTop)
{
	NoopRenderer renderer;
	const GameFont font = LoadFont();
	List list(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 20, false, true, true);
	list.SetItems(ListItems(10));
	list.MouseDown({199, 99});
	ASSERT_GT(list.GetScroll(), 0.0f);
	list.SetItems(ListItems(9));
	EXPECT_EQ(list.GetScroll(), 0.0f);
}

// As the original's list, the bar shows by itself once the items are taller than the list less 8: items of 17 and
// their gap of 6 are 23 tall, so four (92) fit a 100 tall list and five (115) don't
TEST(GameMenu, AListsBarShowsOnceItsItemsDontFit)
{
	NoopRenderer renderer;
	const GameFont font = LoadFont();
	List list(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 17, false, true, true);
	list.SetItems(ListItems(4));
	ASSERT_EQ(list.GetContentHeight(), 92);
	EXPECT_FALSE(list.IsBarShown());
	EXPECT_EQ(list.GetBoxRight(), 200);
	// without the bar, a press at the list's right edge picks the item under it
	list.MouseDown({199, 30});
	EXPECT_EQ(list.GetSelection(), std::optional<size_t>(1));
	list.SetItems(ListItems(5));
	EXPECT_TRUE(list.IsBarShown());
	EXPECT_EQ(list.GetBoxRight(), 200 - 2 - list.GetScrollBarWidth());
	// and a list that may have no bar never shows one
	List bare(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 17, false, false, true);
	bare.SetItems(ListItems(5));
	EXPECT_FALSE(bare.IsBarShown());
}

// As the original's list, the bar is 24 wide at any text size, beside the box after a gap of 2, and takes the presses
// right of the list's right less 24: a press in the gap picks an item
TEST(GameMenu, AListsBarIsTwentyFourWideAndTakesThePressesRightOfItsLeft)
{
	NoopRenderer renderer;
	const GameFont font = LoadFont();
	List list(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 20, false, true, true);
	list.SetItems(ListItems(10));
	ASSERT_TRUE(list.IsBarShown());
	EXPECT_EQ(list.GetBoxRight(), 174);
	list.MouseDown({176, 30});
	EXPECT_EQ(list.GetSelection(), std::optional<size_t>(1));
	EXPECT_EQ(list.GetScroll(), 0.0f);
	list.MouseDown({177, 99});
	EXPECT_EQ(list.GetScroll(), 168.0f);
}

// As the original's list: the thumb is drawn along the bar less 3 at each end and takes presses along its whole
// height, each from the scroll's share of the items to the shown part's less 8, and dragging it scrolls by the items'
// height for the bar's whole height, cut to a whole unit. Ten items 260 tall in a list 100 tall
TEST(GameMenu, AListsThumbIsDrawnPressedAndDraggedAsTheOriginals)
{
	EXPECT_EQ(list_bar::DrawnThumb(0, 260, 100).top, 0);
	EXPECT_EQ(list_bar::DrawnThumb(0, 260, 100).bottom, 33);
	EXPECT_EQ(list_bar::DrawnThumb(168, 260, 100).top, 60);
	EXPECT_EQ(list_bar::DrawnThumb(168, 260, 100).bottom, 94);
	EXPECT_EQ(list_bar::PressedThumb(0, 260, 100, 0).bottom, 35);
	EXPECT_EQ(list_bar::PressedThumb(168, 260, 100, 365).top, 429);
	EXPECT_EQ(list_bar::PressedThumb(168, 260, 100, 365).bottom, 465);
	EXPECT_EQ(list_bar::DraggedScroll(0, 10, 260, 100), 26);
	EXPECT_EQ(list_bar::DraggedScroll(0, 1, 260, 100), 2);
	EXPECT_EQ(list_bar::DraggedScroll(168, -5, 260, 100), 155);

	NoopRenderer renderer;
	const GameFont font = LoadFont();
	List list(font, DialogRect {.min = {0, 0}, .max = {200, 100}}, 20, false, true, true);
	list.SetItems(ListItems(10));
	// a press just below the thumb's pressed part pages, though the thumb is drawn there
	list.MouseDown({199, 35});
	EXPECT_EQ(list.GetScroll(), 168.0f);
	list.SetItems(ListItems(10));
	// a press on it grabs it, and dragging it 10 down scrolls 26
	list.MouseDown({199, 34});
	list.Drag({199, 44});
	EXPECT_EQ(list.GetScroll(), 26.0f);
}

TEST(GameMenu, QuittingAsksFirst)
{
	MenuFixture f;
	EXPECT_EQ(Click(f.menu, ButtonCentre(4)), Action::None);
	EXPECT_TRUE(f.menu.IsAskingToQuit());
	// The menu's buttons are behind the question
	EXPECT_EQ(Click(f.menu, ButtonCentre(0)), Action::None);

	// Escape over the first page's question is the page's Continue: the question goes and the game goes on
	EXPECT_EQ(f.menu.Escape(), Action::Continue);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_TRUE(f.menu.IsOpen());

	// No backs out too, on the arrow or its label to its left
	Click(f.menu, ButtonCentre(4));
	EXPECT_EQ(Click(f.menu, {584, 354}), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	Click(f.menu, ButtonCentre(4));
	EXPECT_EQ(Click(f.menu, {560, 354}), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());

	// Yes quits, on its label to its right too
	Click(f.menu, ButtonCentre(4));
	EXPECT_EQ(Click(f.menu, {240, 354}), Action::Quit);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	Click(f.menu, ButtonCentre(4));
	EXPECT_EQ(Click(f.menu, {216, 354}), Action::Quit);

	// The options' Quit asks too
	Click(f.menu, ButtonCentre(3));
	EXPECT_EQ(Click(f.menu, k_OptionsQuit), Action::None);
	EXPECT_TRUE(f.menu.IsAskingToQuit());
	EXPECT_EQ(Click(f.menu, {216, 354}), Action::Quit);
}

TEST(GameMenu, OutOfASkirmishTheSecondButtonStartsASkirmishAtOnce)
{
	MenuFixture f;
	EXPECT_FALSE(f.menu.IsSkirmish());
	EXPECT_EQ(Click(f.menu, ButtonCentre(1)), Action::StartSkirmish);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
}

TEST(GameMenu, InASkirmishLeaveSkirmishGameAsksFirstAndYesLeaves)
{
	MenuFixture f;
	f.menu.SetSkirmish(true);
	EXPECT_EQ(f.menu.GetMainButton(1).label, u"Leave Skirmish");
	const auto leave = f.menu.GetMainButton(1).rect.Centre();
	EXPECT_EQ(Click(f.menu, leave), Action::None);
	ASSERT_TRUE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetQuestionText(), u"Leave this skirmish?");
	// No stays
	EXPECT_EQ(Click(f.menu, {584, 354}), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	// Yes leaves
	Click(f.menu, leave);
	EXPECT_EQ(Click(f.menu, {216, 354}), Action::LeaveSkirmish);
}

TEST(GameMenu, InASkirmishTheButtonsAreBiggerFurtherApartAndJoinOnlineDoesNotShow)
{
	MenuFixture f;
	f.menu.SetSkirmish(true);
	EXPECT_FALSE(f.menu.GetMainButton(2).visible);
	// 440 by 80, 100 apart from 150 down, Join Online Game taking no place
	EXPECT_EQ(f.menu.GetMainButton(0).rect.min, glm::ivec2(180, 150));
	EXPECT_EQ(f.menu.GetMainButton(0).rect.max, glm::ivec2(620, 230));
	EXPECT_EQ(f.menu.GetMainButton(1).rect.min, glm::ivec2(180, 250));
	EXPECT_EQ(f.menu.GetMainButton(3).rect.min, glm::ivec2(180, 350));
	EXPECT_EQ(f.menu.GetMainButton(4).rect.min, glm::ivec2(180, 450));
	// and back to the story's layout
	f.menu.SetSkirmish(false);
	EXPECT_TRUE(f.menu.GetMainButton(2).visible);
	EXPECT_EQ(f.menu.GetMainButton(1).label, u"Skirmish");
	for (size_t i = 0; i < GameMenu::k_ButtonCount; ++i)
	{
		EXPECT_EQ(f.menu.GetMainButton(i).rect.min, GameMenu::GetButtonRect(i).min) << i;
		EXPECT_EQ(f.menu.GetMainButton(i).rect.max, GameMenu::GetButtonRect(i).max) << i;
	}
}

TEST(GameMenu, AnAnsweredQuestionGivesTheBoxBackWhole)
{
	// Asked as the menu has only begun to fade in: its No puts the menu at once at its full alpha
	MenuFixture f;
	Click(f.menu, ButtonCentre(4));
	ASSERT_TRUE(f.menu.IsAskingToQuit());
	EXPECT_LT(f.menu.GetFades().Shown()->second, 1.0f);
	EXPECT_EQ(Click(f.menu, {584, 354}), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetFades().Shown()->second, 1.0f);
}

TEST(GameMenu, TheTabOfThePageShownShowsItAgainFromNothing)
{
	// a tab hides every box and shows its page, its own page's too: the page fades in again from nothing
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Advanced);
	f.menu.Update(0.6f);
	ASSERT_EQ(f.menu.GetFades().Shown()->second, 1.0f);
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Advanced);
	EXPECT_EQ(f.menu.GetFades().Shown()->second, 0.0f);
	EXPECT_FALSE(f.menu.GetFades().Leaving().has_value());
}

TEST(GameMenu, EscapeBacksOut)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	EXPECT_EQ(f.menu.Escape(), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	// The original's first page refuses Escape (its CanESCOut is false), so the key goes to the page, which does
	// nothing with it: the menu stays open on the first page
	EXPECT_EQ(f.menu.Escape(), Action::None);
	EXPECT_TRUE(f.menu.IsOpen());
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	f.menu.Close();
	EXPECT_EQ(f.menu.Escape(), Action::None);
}

TEST(GameMenu, ClicksOnEveryControlThatActs)
{
	MenuFixture f;
	EXPECT_FALSE(f.menu.TakeClicked());
	Click(f.menu, ButtonCentre(2));
	EXPECT_TRUE(f.menu.TakeClicked());
	EXPECT_FALSE(f.menu.TakeClicked());
	// Opening the question and answering it click too
	Click(f.menu, ButtonCentre(4));
	EXPECT_TRUE(f.menu.TakeClicked());
	Click(f.menu, {584, 354});
	EXPECT_TRUE(f.menu.TakeClicked());
	Click(f.menu, TabCentre(1));
	EXPECT_TRUE(f.menu.TakeClicked());
	// Missing, or letting go elsewhere, doesn't
	Click(f.menu, {400, 220});
	EXPECT_FALSE(f.menu.TakeClicked());
	f.menu.MouseDown(ButtonCentre(0));
	f.menu.MouseUp(ButtonCentre(2));
	EXPECT_FALSE(f.menu.TakeClicked());
	// Nor does Escape
	f.menu.Escape();
	EXPECT_FALSE(f.menu.TakeClicked());
}

TEST(GameMenu, TheClickIsTheMenuButtonsSound)
{
	// sample 159 of the InGame bank, mode 3, once, in 2D
	constexpr auto& k_Sound = openblack::gui::k_ButtonSound;
	EXPECT_EQ(k_Sound.sample, 159);
	EXPECT_EQ(k_Sound.mode, 3);
	EXPECT_EQ(k_Sound.loops, 0);
	EXPECT_FALSE(k_Sound.extra3DFlag);
	EXPECT_FALSE(k_Sound.is3D);
	EXPECT_EQ(k_Sound.bank, openblack::audio::SfxBank::InGame);
}

TEST(GameMenu, ASliderClicksAsItIsLetGoAndTheKeysNeverClick)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	EXPECT_TRUE(f.menu.TakeClicked());
	// A step of the SFX slider (300 by 30 at 250, 140) clicks as it is let go
	Click(f.menu, {300, 155});
	EXPECT_TRUE(f.menu.TakeClicked());
	// So does its knob, dragged and let go over the slider
	f.menu.MouseDown({500, 155});
	f.menu.MouseMove({473, 155});
	f.menu.Update(0.0f);
	f.menu.MouseUp({473, 155});
	EXPECT_TRUE(f.menu.TakeClicked());
	// Working the focused slider and the page from the keyboard never clicks
	for (const int key : {SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN, SDLK_TAB, SDLK_SPACE, SDLK_RETURN})
	{
		f.menu.KeyDown(key);
		EXPECT_FALSE(f.menu.TakeClicked()) << key;
	}
}

TEST(GameMenu, SlidersStepOrFollowTheKnob)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	f.menu.TakeSettingsChanged();
	// The SFX slider is 300 by 30 at 250, 140: at full volume its knob is at its right end
	EXPECT_FLOAT_EQ(f.menu.GetSettings().sfxVolume, 1.0f);
	Click(f.menu, {300, 155});
	EXPECT_NEAR(f.menu.GetSettings().sfxVolume, 0.9f, 1e-5f);
	EXPECT_TRUE(f.menu.TakeSettingsChanged());

	// Dragging the knob, at 250 + 270 * 0.9 = 493, 27 pixels left takes a tenth off
	f.menu.MouseDown({500, 155});
	f.menu.MouseMove({473, 155});
	f.menu.Update(0.0f);
	f.menu.MouseUp({473, 155});
	EXPECT_NEAR(f.menu.GetSettings().sfxVolume, 0.8f, 1e-5f);

	// The music slider below
	Click(f.menu, {300, 215});
	EXPECT_NEAR(f.menu.GetSettings().musicVolume, 0.9f, 1e-5f);
}

TEST(GameMenu, AVolumeSliderIsTheVolumeTimesTheFloatNearestOneOver127)
{
	// The eight volumes where that differs from dividing by 127, as the original's options box sets them
	constexpr std::array<std::pair<uint32_t, uint32_t>, 8> k_Cases = {{
	    {9, 0x3D912244u},
	    {13, 0x3DD1A346u},
	    {18, 0x3E112244u},
	    {26, 0x3E51A346u},
	    {36, 0x3E912244u},
	    {52, 0x3ED1A346u},
	    {72, 0x3F112244u},
	    {104, 0x3F51A346u},
	}};
	EXPECT_EQ(std::bit_cast<uint32_t>(k_SliderPerVolume), 0x3C010204u);
	for (const auto& [volume, bits] : k_Cases)
	{
		EXPECT_EQ(std::bit_cast<uint32_t>(SliderOfVolume(volume)), bits) << volume;
		// and read back, one lower
		EXPECT_EQ(VolumeOfSlider(SliderOfVolume(volume)), volume - 1) << volume;
	}
	EXPECT_EQ(SliderOfVolume(0), 0.0f);
	EXPECT_EQ(SliderOfVolume(127), 1.0f);
	EXPECT_EQ(VolumeOfSlider(1.0f), 127u);
}

TEST(GameMenu, TheVolumeSlidersAreSetFromTheMainVolumesEachTimeAnOptionsPageShows)
{
	MenuFixture f;
	uint32_t sfx = 127;
	uint32_t music = 127;
	f.menu.SetVolumeSource([&sfx, &music](bool /*boxLeft*/) { return std::pair(sfx, music); });
	Click(f.menu, ButtonCentre(3));
	EXPECT_EQ(f.menu.GetSettings().sfxVolume, 1.0f);
	// A click left of the knob steps it a tenth, to 0.9, which the game takes as the volume 114
	Click(f.menu, {300, 155});
	EXPECT_NEAR(f.menu.GetSettings().sfxVolume, 0.9f, 1e-5f);
	sfx = VolumeOfSlider(f.menu.GetSettings().sfxVolume);
	ASSERT_EQ(sfx, 114u);
	// The Advanced page shows: the sliders are set again, at the volume taken
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetSettings().sfxVolume, SliderOfVolume(114));
	// The Options page again, from its own tab too, and the knob is there: the next step starts from it
	music = 9;
	Click(f.menu, TabCentre(1));
	Click(f.menu, TabCentre(1));
	EXPECT_EQ(std::bit_cast<uint32_t>(f.menu.GetSettings().musicVolume), 0x3D912244u);
	Click(f.menu, {300, 155});
	EXPECT_FLOAT_EQ(f.menu.GetSettings().sfxVolume, SliderOfVolume(114) - 0.1f);
	// The Players and Controls pages and the first page do not set them
	music = 50;
	Click(f.menu, TabCentre(2));
	Click(f.menu, TabCentre(4));
	Click(f.menu, k_Back);
	EXPECT_EQ(std::bit_cast<uint32_t>(f.menu.GetSettings().musicVolume), 0x3D912244u);
}

TEST(GameMenu, TheVolumesAreKeptAsTheBoxIsLeftBeforeTheShownPageReadsThem)
{
	MenuFixture f;
	// The game's side: the volume played, the one kept for the computer, and what was done to them
	uint32_t played = 127;
	uint32_t kept = 100;
	std::vector<std::string> done;
	f.menu.SetVolumeSource([&played, &kept, &done](bool boxLeft) {
		if (boxLeft)
		{
			kept = played;
			done.emplace_back("keep");
		}
		played = kept;
		done.emplace_back("read");
		return std::pair(played, played);
	});
	// The game's own step for a leave keeps the volume played
	const auto takeLeave = [&f, &played, &kept, &done] {
		if (f.menu.TakeOptionsLeft())
		{
			kept = played;
			done.emplace_back("keep");
		}
	};
	// From the first page the Options page reads the kept volume
	Click(f.menu, ButtonCentre(3));
	takeLeave();
	EXPECT_EQ(done, std::vector<std::string> {"read"});
	EXPECT_EQ(f.menu.GetSettings().sfxVolume, SliderOfVolume(100));
	// The slider stepped down: the game plays its volume at once
	Click(f.menu, {300, 155});
	played = VolumeOfSlider(f.menu.GetSettings().sfxVolume);
	ASSERT_EQ(played, 87u);
	// The Advanced tab: the volume is kept before the Advanced page reads it, so the change stays
	done.clear();
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(done, (std::vector<std::string> {"keep", "read"}));
	EXPECT_EQ(kept, 87u);
	EXPECT_EQ(f.menu.GetSettings().sfxVolume, SliderOfVolume(87));
	takeLeave();
	EXPECT_EQ(kept, 87u);
	// Its own tab: kept, then read again
	done.clear();
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(done, (std::vector<std::string> {"keep", "read"}));
	takeLeave();
	// Back: kept by the game's step, nothing read
	done.clear();
	Click(f.menu, k_Back);
	takeLeave();
	EXPECT_EQ(done, std::vector<std::string> {"keep"});
}

TEST(GameMenu, SelectorsAndCheckBoxesChangeTheSettings)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	// The detail: the right arrow steps on and wraps round, the left steps back, the button steps on
	EXPECT_EQ(f.menu.GetSettings().detail, 4);
	Click(f.menu, {524, 365});
	EXPECT_EQ(f.menu.GetSettings().detail, 0);
	Click(f.menu, {276, 365});
	EXPECT_EQ(f.menu.GetSettings().detail, 4);
	Click(f.menu, {400, 365});
	EXPECT_EQ(f.menu.GetSettings().detail, 0);

	// AutoSave's square at 285, 450
	EXPECT_TRUE(f.menu.GetSettings().autoSave);
	Click(f.menu, {297, 462});
	EXPECT_FALSE(f.menu.GetSettings().autoSave);

	// The detail changed since the Options page opened: another tab first tells the player about the video change,
	// and the notice's OK goes on to that tab
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Options);
	EXPECT_TRUE(f.menu.IsAskingToQuit());
	Click(f.menu, k_NoticeOk);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetPage(), Page::Advanced);

	// Advanced: the left handed hand at 185, 450 and the help level
	Click(f.menu, {197, 462});
	EXPECT_TRUE(f.menu.GetSettings().leftHandedHand);
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 3);
	Click(f.menu, {524, 165});
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 4);
	EXPECT_TRUE(f.menu.TakeSettingsChanged());
}

TEST(GameMenu, TheOptionsBoxIsLeftByBackATabEscapeOrTheMenuClosing)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// The Options page left for the Advanced tab
	Click(f.menu, TabCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Advanced);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	// A selector steps only the page's own choice
	Click(f.menu, {524, 165});
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 4);
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Its own tab again
	Click(f.menu, TabCentre(3));
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	// Back
	Click(f.menu, k_Back);
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	// Escape
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	(void)f.menu.TakeOptionsLeft();
	(void)f.menu.Escape();
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	// The menu closing over the Advanced page, and only once
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	(void)f.menu.TakeOptionsLeft();
	f.menu.Close();
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	f.menu.Close();
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
}

TEST(GameMenu, ThePlayersAndControlsPagesAreNotTheOptionsBox)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	// Controls: the Options page is left
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	// Players, then the first page: the options' box is not left again
	Click(f.menu, TabCentre(2));
	ASSERT_EQ(f.menu.GetPage(), Page::Players);
	Click(f.menu, k_Back);
	ASSERT_EQ(f.menu.GetPage(), Page::Main);
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Nor by the menu closing over the first page
	f.menu.Close();
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
}

TEST(GameMenu, TheHelpTextSpeedIsTakenAsTheOptionsBoxIsLeft)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	(void)f.menu.TakeOptionsLeft();
	// The help text speed slider, 300 by 30 at 250, 365: a click left of the knob at 0.5 steps it a tenth down
	Click(f.menu, {300, 380});
	EXPECT_FLOAT_EQ(f.menu.GetSettings().helpTextSpeed, 0.4f);
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Back: the box is left with the new speed, which the game takes then, not as the menu closes later
	Click(f.menu, k_Back);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	EXPECT_FLOAT_EQ(f.menu.GetSettings().helpTextSpeed, 0.4f);
	f.menu.Close();
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
}

namespace
{
/// The creature help's switch, which is all the options set
class FakeCreatureHelp final: public openblack::ecs::systems::CreatureHelpSystemInterface
{
public:
	void Raise(entt::entity /*creature*/, const openblack::creature_help::Message& /*message*/) override {}
	void ProcessTurn() override {}
	void PromptKnown(entt::entity /*creature*/, openblack::creature_help::Prompt /*prompt*/) override {}
	void Fainting(entt::entity /*creature*/) override {}
	void SetHelpOn(bool on) override { helpOn = on; }
	[[nodiscard]] bool IsHelpOn() const override { return helpOn; }
	[[nodiscard]] const std::vector<Told>& GetTold() const override { return _told; }

	bool helpOn {true};

private:
	std::vector<Told> _told;
};
} // namespace

TEST(GameMenu, TheLeftHandedBoxReachesTheHandOnlyAsAPageShowsAfterTheLeave)
{
	// The original's check boxes tick themselves with no handler, the leave writes the left-handed box to the profile,
	// and the hand takes its side from the profile as a page next shows (the first page's own, the options pages'
	// own, and a tab's through the first page)
	MenuFixture f;
	EXPECT_TRUE(f.menu.TakeProfileShown());
	EXPECT_FALSE(f.menu.TakeProfileShown());
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Advanced);
	(void)f.menu.TakeOptionsLeft();
	(void)f.menu.TakeProfileShown();
	// The box at 185, 450: ticked, and no page shown
	Click(f.menu, {197, 462});
	EXPECT_TRUE(f.menu.GetSettings().leftHandedHand);
	EXPECT_FALSE(f.menu.TakeProfileShown());
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Back: the box left, then the first page shows
	Click(f.menu, k_Back);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	EXPECT_TRUE(f.menu.TakeProfileShown());
	// The menu closing shows no page
	f.menu.Close();
	EXPECT_FALSE(f.menu.TakeProfileShown());
}

TEST(GameMenu, TheMenuPausesTheGameAsItOpensAndContinueUnpausesItButNotInsideTheTemple)
{
	// The original's main menu pauses the game each time it shows (PauseGame(1), a single player game) and Continue
	// unpauses it (PauseGame(0), a plain flag, whatever paused the game before)
	bool menuPaused = false;
	auto change = StepMenuPause(true, false, false, menuPaused);
	EXPECT_EQ(change.pause, std::optional<bool>(true));
	EXPECT_FALSE(change.closed);
	EXPECT_TRUE(menuPaused);
	// open from frame to frame: nothing more
	change = StepMenuPause(true, true, false, menuPaused);
	EXPECT_FALSE(change.pause.has_value());
	EXPECT_FALSE(change.closed);
	change = StepMenuPause(false, true, false, menuPaused);
	EXPECT_EQ(change.pause, std::optional<bool>(false));
	EXPECT_TRUE(change.closed);
	change = StepMenuPause(false, false, false, menuPaused);
	EXPECT_FALSE(change.pause.has_value());
	EXPECT_FALSE(change.closed);

	// Inside the temple the main menu never shows (a tab shows it only outside the citadel, and the options room
	// shows the Options page itself) and no options page pauses: the temple's own pause holds, and closing gives
	// nothing back, even with the temple left while it was open
	change = StepMenuPause(true, false, true, menuPaused);
	EXPECT_FALSE(change.pause.has_value());
	EXPECT_FALSE(menuPaused);
	change = StepMenuPause(false, true, false, menuPaused);
	EXPECT_FALSE(change.pause.has_value());
	EXPECT_TRUE(change.closed);
}

TEST(GameMenu, TheAdvancedChoicesReachTheHelpAsTheOptionsBoxIsLeft)
{
	// The original's leave writes each selector's place, each box and the slider to the profile as they are, and the
	// help system takes them from there: the help level, the texts shown (TEXT_DRAW), the tooltips' level, the creature
	// help, where the newest text goes (TEXT_TOPTOBOTTOM) and the read speed
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Advanced);
	(void)f.menu.TakeOptionsLeft();
	// The help level's right arrow (3 to 4, all help), the story text's left one (1 to 0, no text), the tooltips'
	// right one (2 to 3, all), the creature help's box at 385, 450 (off), the text from the bottom's at 585, 450 (on)
	// and the speed slider a tenth down
	Click(f.menu, {524, 165});
	Click(f.menu, {276, 230});
	Click(f.menu, {524, 295});
	Click(f.menu, {397, 462});
	Click(f.menu, {597, 462});
	Click(f.menu, {300, 380});
	// Nothing reaches the help until the box is left
	Click(f.menu, k_Back);
	ASSERT_TRUE(f.menu.TakeOptionsLeft());
	const auto kept = ToProfileSettings(f.menu.GetSettings());

	std::unique_ptr<openblack::help::DialogueText> dialogue;
	openblack::help::HelpSystem help(openblack::help::HelpSystem::Info {8, 5}, {}, {}, dialogue);
	FakeCreatureHelp creatureHelp;
	openblack::help::ApplyPlayerChoices(kept, &help, dialogue.get(), &creatureHelp);
	EXPECT_EQ(help.GetHelpLevel(), 4);
	EXPECT_EQ(dialogue->GetTextDraw(), 0);
	EXPECT_EQ(openblack::help::tooltips::Level(), 3);
	EXPECT_FALSE(creatureHelp.IsHelpOn());
	EXPECT_TRUE(dialogue->GetTextTopToBottom());
	EXPECT_FLOAT_EQ(dialogue->GetReadSpeed(), 0.4f);

	// Before the help system is made only the tooltips' level is taken
	openblack::player_profiles::Settings again = kept;
	again.toolTips = 1;
	openblack::help::ApplyPlayerChoices(again, nullptr, nullptr, nullptr);
	EXPECT_EQ(openblack::help::tooltips::Level(), 1);
}

TEST(GameMenu, TheCreatureHelpBoxShowsTheSwitchAndThePlayerChangesItFromThere)
{
	MenuFixture f;
	// The game shows the switch a script turned off: no change of the player's
	f.menu.ShowCreatureHelp(false);
	EXPECT_FALSE(f.menu.GetSettings().creatureHelp);
	EXPECT_FALSE(f.menu.TakeSettingsChanged());
	// Advanced: the creature help box at 385, 450 turns it on again from what it showed
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(3));
	EXPECT_EQ(f.menu.GetPage(), Page::Advanced);
	f.menu.TakeSettingsChanged();
	Click(f.menu, {397, 462});
	EXPECT_TRUE(f.menu.GetSettings().creatureHelp);
	// And shown off again, the next click turns it on, not off
	f.menu.ShowCreatureHelp(false);
	Click(f.menu, {397, 462});
	EXPECT_TRUE(f.menu.GetSettings().creatureHelp);
	EXPECT_TRUE(f.menu.TakeSettingsChanged());
}

TEST(GameMenu, TheOptionsPagesTakeTheProfilesChoicesEachTimeEitherShows)
{
	MenuFixture f;
	openblack::player_profiles::Settings kept;
	kept.helpLevel = 1;
	kept.storyText = 2;
	kept.toolTips = 0;
	kept.creatureHelp = false;
	kept.readSpeed = 0.25f;
	kept.textFromBottom = true;
	kept.leftHanded = true;
	kept.autoSave = false;
	f.menu.SetProfileSource([&kept] { return std::optional(kept); });
	// What the game does as the box is left: the menu's choices kept with the profile
	const auto keepIfLeft = [&f, &kept] {
		if (f.menu.TakeOptionsLeft())
		{
			kept = ToProfileSettings(f.menu.GetSettings());
		}
	};
	// While the menu is closed the creature help box follows a script's switch
	f.menu.ShowCreatureHelp(true);
	Click(f.menu, ButtonCentre(3));
	keepIfLeft();
	const auto& shown = f.menu.GetSettings();
	EXPECT_FALSE(shown.creatureHelp);
	EXPECT_FALSE(shown.autoSave);
	EXPECT_EQ(shown.helpLevel, 1);
	EXPECT_EQ(shown.storyText, 2);
	EXPECT_EQ(shown.toolTips, 0);
	EXPECT_FLOAT_EQ(shown.helpTextSpeed, 0.25f);
	EXPECT_TRUE(shown.textFromBottom);
	// The left-handed box stays as the hand is drawn
	EXPECT_FALSE(shown.leftHandedHand);
	// The boxes show them: the auto save box ticks on from off
	Click(f.menu, {297, 462});
	EXPECT_TRUE(shown.autoSave);
	// The Advanced tab: leaving the Options page keeps its choice first, so it stays
	Click(f.menu, TabCentre(3));
	EXPECT_TRUE(shown.autoSave);
	keepIfLeft();
	EXPECT_TRUE(kept.autoSave);
	// The creature help box ticks on from off, and the help text speed steps a tenth down from 0.25
	Click(f.menu, {397, 462});
	EXPECT_TRUE(shown.creatureHelp);
	Click(f.menu, {260, 380});
	EXPECT_FLOAT_EQ(shown.helpTextSpeed, 0.15f);
	Click(f.menu, k_Back);
	keepIfLeft();
	EXPECT_TRUE(kept.creatureHelp);

	// The profile changed while the box was away: shown again, the page takes it, and its selector steps on from it
	kept.helpLevel = 4;
	kept.creatureHelp = false;
	Click(f.menu, ButtonCentre(3));
	keepIfLeft();
	Click(f.menu, TabCentre(3));
	keepIfLeft();
	EXPECT_EQ(shown.helpLevel, 4);
	EXPECT_FALSE(shown.creatureHelp);
	Click(f.menu, {524, 165});
	EXPECT_EQ(shown.helpLevel, 0);

	// Without a profile the pages keep the menu's own choices
	f.menu.SetProfileSource([] { return std::optional<openblack::player_profiles::Settings>(); });
	Click(f.menu, k_Back);
	(void)f.menu.TakeOptionsLeft();
	Click(f.menu, ButtonCentre(3));
	EXPECT_EQ(shown.helpLevel, 0);
}

TEST(GameMenu, PlayersNameTheirCreatureAndPickASymbol)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(2));

	// The creature's name box takes the focus and the keyboard; the first click into it selects the whole name, which
	// typing replaces
	Click(f.menu, {400, 390});
	f.menu.TextInput(u"AB");
	EXPECT_EQ(f.menu.GetSettings().creatureName, u"AB");
	f.menu.KeyDown(SDLK_BACKSPACE);
	EXPECT_EQ(f.menu.GetSettings().creatureName, u"A");

	// Holding the button down on the symbol brings up the others to pick from, once they are all the way up
	// (without a profile the menu starts at the first symbol)
	EXPECT_EQ(f.menu.GetSettings().symbol, 0);
	const SymbolPicture picture({.min = {368, 295}, .max = {432, 359}}, 0);
	const auto three = picture.GetRingRect(3).Centre();
	f.menu.MouseDown({400, 327});
	f.menu.MouseMove(three);
	f.menu.Update(0.1f);
	f.menu.MouseUp(three);
	EXPECT_EQ(f.menu.GetSettings().symbol, 0);
	f.menu.MouseDown({400, 327});
	f.menu.MouseMove(three);
	f.menu.Update(0.6f);
	f.menu.MouseUp(three);
	EXPECT_EQ(f.menu.GetSettings().symbol, 3);
}

namespace
{
/// A point on a row of the Players page's list
glm::ivec2 PlayerRow(const GameMenu& menu, size_t row)
{
	for (int y = 120; y < 280; ++y)
	{
		if (menu.GetPlayers().ItemAt(y) == row)
		{
			return {400, y};
		}
	}
	return {400, 0};
}

/// The menu on the Players page, Ann, Bob and Matt kept and Matt played
struct PlayersFixture: MenuFixture
{
	PlayersFixture()
	{
		menu.SetPlayers({u"Ann", u"Bob", u"Matt"}, 2);
		Click(menu, ButtonCentre(3));
		Click(menu, TabCentre(2));
	}
};

constexpr glm::ivec2 k_Yes {216, 354};
constexpr glm::ivec2 k_No {584, 354};
constexpr glm::ivec2 k_Ok {400, 354};
} // namespace

// As the original's Players page, its profiles list is 400 by 160 at 200, 120, with its names centred, and shows its
// bar once the profiles don't fit
TEST(GameMenu, ThePlayersListShowsItsBarOnceItsProfilesDontFit)
{
	PlayersFixture f;
	const auto& list = f.menu.GetPlayers();
	EXPECT_EQ(list.rect.min, glm::ivec2(200, 120));
	EXPECT_EQ(list.rect.max, glm::ivec2(600, 280));
	EXPECT_FALSE(list.IsBarShown());
	std::vector<std::u16string> names(12, u"Ann");
	f.menu.SetPlayers(names, 0);
	ASSERT_GT(list.GetContentHeight(), list.rect.Height() - List::k_EndSpace);
	EXPECT_TRUE(list.IsBarShown());
	EXPECT_EQ(list.GetBoxRight(), 600 - 2 - List::k_BarWidth);
}

TEST(GameMenu, PlayersPickAProfileAndLeavingStartsTheGameAgain)
{
	PlayersFixture f;
	EXPECT_EQ(f.menu.GetPlayers().GetSelection(), 2u);
	EXPECT_EQ(f.menu.GetPlayersBackLabel(), u"Back");
	EXPECT_FALSE(f.menu.IsRestartPending());

	// Picking another plays as it at once; leaving the page then starts the game again
	EXPECT_EQ(Click(f.menu, PlayerRow(f.menu, 0)), Action::PickPlayer);
	EXPECT_EQ(f.menu.GetPickedPlayer(), 0u);
	EXPECT_TRUE(f.menu.IsRestartPending());
	EXPECT_EQ(f.menu.GetPlayersBackLabel(), u"Restart");
	// The one picked again is no change
	EXPECT_EQ(Click(f.menu, PlayerRow(f.menu, 0)), Action::None);

	// Escape can't leave the page
	EXPECT_EQ(f.menu.Escape(), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Players);
	// Restart asks first; No stays
	EXPECT_EQ(Click(f.menu, k_Back), Action::None);
	EXPECT_EQ(f.menu.GetQuestionText(), u"Restart?");
	EXPECT_EQ(Click(f.menu, k_No), Action::None);
	EXPECT_EQ(f.menu.GetPage(), Page::Players);
	// So does another tab, but not the page's own
	Click(f.menu, TabCentre(2));
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	Click(f.menu, TabCentre(1));
	EXPECT_EQ(f.menu.GetQuestionText(), u"Restart?");
	EXPECT_EQ(Click(f.menu, k_Yes), Action::Restart);

	// Picking the one the game was started as again is Back once more
	EXPECT_EQ(Click(f.menu, PlayerRow(f.menu, 2)), Action::PickPlayer);
	EXPECT_FALSE(f.menu.IsRestartPending());
	EXPECT_EQ(f.menu.GetPlayersBackLabel(), u"Back");
	Click(f.menu, k_Back);
	EXPECT_EQ(f.menu.GetPage(), Page::Main);
}

TEST(GameMenu, PlayersAreDeletedAfterAskingByName)
{
	PlayersFixture f;
	// Deleting another than the one the game was started as plays the one it was started as
	Click(f.menu, PlayerRow(f.menu, 0));
	Click(f.menu, f.menu.GetPlayerButtonRect(1).Centre());
	EXPECT_EQ(f.menu.GetQuestionText(), u"Delete player Ann?");
	EXPECT_EQ(Click(f.menu, k_No), Action::None);
	Click(f.menu, f.menu.GetPlayerButtonRect(1).Centre());
	EXPECT_EQ(Click(f.menu, k_Yes), Action::DeletePlayer);
	EXPECT_EQ(f.menu.GetPlayerToDelete(), u"Ann");
	EXPECT_EQ(f.menu.GetPickedPlayer(), 1u);
	f.menu.SetPlayers({u"Bob", u"Matt"}, 1);
	EXPECT_FALSE(f.menu.IsRestartPending());

	// Deleting the one it was started as plays the first left, and leaving the page must start the game again
	Click(f.menu, f.menu.GetPlayerButtonRect(1).Centre());
	EXPECT_EQ(Click(f.menu, k_Yes), Action::DeletePlayer);
	EXPECT_EQ(f.menu.GetPlayerToDelete(), u"Matt");
	EXPECT_EQ(f.menu.GetPickedPlayer(), 0u);
	f.menu.SetPlayers({u"Bob"}, 0);
	EXPECT_TRUE(f.menu.IsRestartPending());
	EXPECT_EQ(f.menu.GetPlayersBackLabel(), u"Restart");
	// It tells the player, with an OK
	Click(f.menu, k_Back);
	EXPECT_EQ(f.menu.GetQuestionText(), u"Restarting now.");
	EXPECT_EQ(Click(f.menu, k_Ok), Action::Restart);

	// Deleting the last leaves none to play
	Click(f.menu, f.menu.GetPlayerButtonRect(1).Centre());
	EXPECT_EQ(Click(f.menu, k_Yes), Action::DeletePlayer);
	EXPECT_FALSE(f.menu.GetPickedPlayer().has_value());
}

TEST(GameMenu, PlayersStartANewGameOrMakeAPlayerAfterAsking)
{
	PlayersFixture f;
	Click(f.menu, f.menu.GetPlayerButtonRect(3).Centre());
	EXPECT_EQ(f.menu.GetQuestionText(), u"New game?");
	EXPECT_EQ(Click(f.menu, k_Yes), Action::StartNewGame);
	EXPECT_EQ(Click(f.menu, f.menu.GetPlayerButtonRect(0).Centre()), Action::CreatePlayer);
	// A profile made is played: the game must start again
	f.menu.SetPlayers({u"Ann", u"Bob", u"Matt", u"Zed"}, 3);
	EXPECT_TRUE(f.menu.IsRestartPending());
}

TEST(GameMenu, PlayersSquareButtonsSpreadOutWithEditTattooOrWithout)
{
	PlayersFixture f;
	// Without Edit Tattoo, three
	EXPECT_FALSE(f.menu.IsPlayerButtonVisible(2));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(0).min, glm::ivec2(188, 450));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(1).min, glm::ivec2(388, 450));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(3).min, glm::ivec2(588, 450));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(3).max, glm::ivec2(613, 475));
	// With it, four
	f.menu.SetTattooAvailable(true);
	EXPECT_TRUE(f.menu.IsPlayerButtonVisible(2));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(0).min.x, 138);
	EXPECT_EQ(f.menu.GetPlayerButtonRect(1).min.x, 305);
	EXPECT_EQ(f.menu.GetPlayerButtonRect(2).min.x, 471);
	EXPECT_EQ(f.menu.GetPlayerButtonRect(3).min.x, 638);
	// Not while leaving the page starts the game again
	Click(f.menu, PlayerRow(f.menu, 0));
	EXPECT_FALSE(f.menu.IsPlayerButtonVisible(2));
	EXPECT_EQ(f.menu.GetPlayerButtonRect(0).min.x, 188);
}

TEST(GameMenu, PlayersEditsAreKeptAsThePageIsLeft)
{
	PlayersFixture f;
	EXPECT_FALSE(f.menu.TakePlayerEdits().has_value());
	Click(f.menu, {400, 390});
	f.menu.TextInput(u"Rex");
	EXPECT_FALSE(f.menu.TakePlayerEdits().has_value());
	f.menu.KeyDown(SDLK_RETURN);
	auto edits = f.menu.TakePlayerEdits();
	ASSERT_TRUE(edits.has_value());
	EXPECT_EQ(edits->creatureName, u"Rex");
	Click(f.menu, TabCentre(3));
	EXPECT_TRUE(f.menu.TakePlayerEdits().has_value());
	EXPECT_FALSE(f.menu.TakePlayerEdits().has_value());

	// Another profile shows its own creature's name, symbol and options
	openblack::player_profiles::Settings kept;
	kept.helpLevel = 0;
	f.menu.ShowPlayer(u"Spot", 7, kept);
	EXPECT_EQ(f.menu.GetSettings().creatureName, u"Spot");
	EXPECT_EQ(f.menu.GetSettings().symbol, 7);
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 0);
}

TEST(GameMenu, AToolTipLevelOutOfTheSelectorsFourIsShownAtItsPlaceOnIt)
{
	// The options box's own wrap: a negative value 400 up, then its size, of four
	EXPECT_EQ(OptionsIndex(2, 4, 400), 2);
	EXPECT_EQ(OptionsIndex(5, 4, 400), 1);
	EXPECT_EQ(OptionsIndex(7, 4, 400), 3);
	EXPECT_EQ(OptionsIndex(-1, 4, 400), 3);
	EXPECT_EQ(OptionsIndex(-401, 4, 400), 1);
	// and with the counts and offsets of the help level's and the story text's selectors
	EXPECT_EQ(OptionsIndex(-1, 5, 500), 4);
	EXPECT_EQ(OptionsIndex(4, 3, 300), 1);

	// A profile's level 5 shows at Minimum, the Advanced page made with it, and is kept so as the box is left
	MenuFixture f;
	openblack::player_profiles::Settings kept;
	kept.toolTips = 5;
	f.menu.ShowPlayer(u"Spot", 7, kept);
	EXPECT_EQ(f.menu.GetSettings().toolTips, 1);
	EXPECT_EQ(ToProfileSettings(f.menu.GetSettings()).toolTips, 1);
	MenuSettings settings;
	kept.toolTips = -1;
	TakeProfileSettings(settings, kept);
	EXPECT_EQ(settings.toolTips, 3);
}

TEST(GameMenu, AStoryTextOrHelpLevelOutOfItsSelectorIsShownAtItsPlaceOnIt)
{
	// The story text's selector, of three, a negative value 300 up; the help level's, of five, 500 up
	MenuSettings settings;
	openblack::player_profiles::Settings kept;
	const std::array<std::pair<int, int>, 5> k_Stories = {{{2, 2}, {4, 1}, {7, 1}, {-1, 2}, {-301, 1}}};
	for (const auto& [value, place] : k_Stories)
	{
		kept.storyText = value;
		TakeProfileSettings(settings, kept);
		EXPECT_EQ(settings.storyText, place) << value;
	}
	const std::array<std::pair<int, int>, 5> k_Helps = {{{3, 3}, {5, 0}, {12, 2}, {-1, 4}, {-500, 0}}};
	for (const auto& [value, place] : k_Helps)
	{
		kept.helpLevel = value;
		TakeProfileSettings(settings, kept);
		EXPECT_EQ(settings.helpLevel, place) << value;
	}
	// Below -500 the original reads its label from outside its list: here the selector still shows one of its five
	kept.helpLevel = -503;
	TakeProfileSettings(settings, kept);
	EXPECT_GE(settings.helpLevel, 0);
	EXPECT_LT(settings.helpLevel, 5);

	// The Advanced page is made with such values without throwing, and keeps their places as the box is left
	MenuFixture f;
	kept.storyText = 7;
	kept.helpLevel = -1;
	f.menu.ShowPlayer(u"Spot", 7, kept);
	EXPECT_EQ(f.menu.GetSettings().storyText, 1);
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 4);
	EXPECT_EQ(ToProfileSettings(f.menu.GetSettings()).helpLevel, 4);
}

TEST(GameMenu, APickedProfilesChoicesWaitForTheOptionsBoxToBeLeft)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(2));
	ASSERT_EQ(f.menu.GetPage(), Page::Players);
	(void)f.menu.TakeOptionsLeft();
	// Another profile picked: the menu shows its choices, but picking is not leaving the options' box
	openblack::player_profiles::Settings kept;
	kept.helpLevel = 0;
	kept.readSpeed = 0.8f;
	f.menu.ShowPlayer(u"Spot", 7, kept);
	EXPECT_EQ(f.menu.GetSettings().helpLevel, 0);
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Nor is going on to the Advanced page from the Players page
	Click(f.menu, TabCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Advanced);
	EXPECT_FALSE(f.menu.TakeOptionsLeft());
	// Leaving it is, with the picked profile's choices, the read speed too
	Click(f.menu, k_Back);
	EXPECT_TRUE(f.menu.TakeOptionsLeft());
	const auto applied = ToProfileSettings(f.menu.GetSettings());
	EXPECT_EQ(applied.helpLevel, 0);
	EXPECT_FLOAT_EQ(applied.readSpeed, 0.8f);
}

TEST(GameMenu, OptionsAreKeptWithTheProfileAsTheyAre)
{
	MenuSettings settings;
	settings.toolTips = 0;
	settings.storyText = 2;
	settings.helpLevel = 1;
	settings.creatureHelp = false;
	settings.helpTextSpeed = 0.75f;
	settings.textFromBottom = true;
	settings.leftHandedHand = true;
	settings.pushScrolling = true;
	settings.autoSave = false;
	const auto kept = ToProfileSettings(settings);
	MenuSettings back;
	TakeProfileSettings(back, kept);
	EXPECT_EQ(ToProfileSettings(back), kept);
	EXPECT_EQ(kept.helpLevel, 1);
	EXPECT_FALSE(kept.autoSave);
	EXPECT_TRUE(kept.leftHanded);
}

TEST(GameMenu, TheMainPageAndTheOptionsBoxReadTheProfileAgainAsTheyShow)
{
	using Page = GameMenu::Page;
	EXPECT_TRUE(GameMenu::PageReadsProfileAgain(Page::Main));
	EXPECT_TRUE(GameMenu::PageReadsProfileAgain(Page::Options));
	EXPECT_TRUE(GameMenu::PageReadsProfileAgain(Page::Advanced));
	EXPECT_FALSE(GameMenu::PageReadsProfileAgain(Page::Players));
	EXPECT_FALSE(GameMenu::PageReadsProfileAgain(Page::Controls));
	EXPECT_FALSE(GameMenu::PageReadsProfileAgain(Page::Statistics));
	EXPECT_FALSE(GameMenu::PageReadsProfileAgain(Page::Mods));
}

TEST(GameMenu, InsideTheTempleOnlyTheOptionsBoxGivesTheHandItsSide)
{
	using Page = GameMenu::Page;
	// outside the temple every page shown gives it, a tab showing the first page first
	for (const auto page : {Page::Main, Page::Options, Page::Players, Page::Advanced, Page::Controls, Page::Statistics})
	{
		EXPECT_TRUE(GameMenu::PageTakesHandSide(page, false));
	}
	// inside it the options' box does, its Players and Controls pages shown on their own do not
	EXPECT_TRUE(GameMenu::PageTakesHandSide(Page::Options, true));
	EXPECT_TRUE(GameMenu::PageTakesHandSide(Page::Advanced, true));
	EXPECT_FALSE(GameMenu::PageTakesHandSide(Page::Players, true));
	EXPECT_FALSE(GameMenu::PageTakesHandSide(Page::Controls, true));
	EXPECT_FALSE(GameMenu::PageTakesHandSide(Page::Mods, true));
}

TEST(GameMenu, TheProfilesPushScrollingReachesTheCameraAsItIsTakenUp)
{
	openblack::player_camera::Reset();
	ASSERT_FALSE(openblack::player_camera::Get().pushScrolling);
	// a profile with push scrolling taken up (picked, or read again as a page shows): the camera takes it at once
	openblack::player_profiles::Settings settings;
	settings.pushScrolling = true;
	openblack::simulation::TakePushScrolling(settings);
	EXPECT_TRUE(openblack::player_camera::Get().pushScrolling);
	// another without it, as its box is unticked
	settings.pushScrolling = false;
	openblack::simulation::TakePushScrolling(settings);
	EXPECT_FALSE(openblack::player_camera::Get().pushScrolling);
	openblack::player_camera::Reset();
}

TEST(SymbolPicture, RingComesUpAndGoes)
{
	SymbolPicture picture({.min = {368, 295}, .max = {432, 359}}, 15);
	EXPECT_FLOAT_EQ(picture.GetRingOpening(), 0.0f);
	// The symbol picture's ring opens up over half a second, down over a second
	picture.MouseDown({400, 327});
	picture.Update(0.25f);
	EXPECT_GT(picture.GetRingOpening(), 0.0f);
	EXPECT_LT(picture.GetRingOpening(), 1.0f);
	picture.Update(0.3f);
	EXPECT_FLOAT_EQ(picture.GetRingOpening(), 1.0f);
	picture.Release();
	EXPECT_FALSE(picture.IsRingOpen());
	picture.Update(0.5f);
	EXPECT_GT(picture.GetRingOpening(), 0.0f);
	picture.Update(0.6f);
	EXPECT_FLOAT_EQ(picture.GetRingOpening(), 0.0f);

	// Six symbols on the inner ring 56 out from the centre, the first at the top, ten on the outer 104 out, each 23 either way
	// of its centre (24 at an opacity of 255 over 256)
	EXPECT_EQ(picture.GetRingRect(0).Centre(), glm::ivec2(400, 327 - 56));
	EXPECT_EQ(picture.GetRingRect(0).Width(), 46);
	EXPECT_EQ(picture.GetRingRect(3).Centre(), glm::ivec2(400, 327 + 56));
	EXPECT_EQ(picture.GetRingRect(6).Centre(), glm::ivec2(400, 327 - 104));
}

// The key binding list's mouse picture stands at the item's top, as high as the text size, across from the middle of
// the box less half the item's text width by the text before its gap, and only for an item wholly inside the list
TEST(GameMenu, AControlsMousePictureStandsAtItsItemsTopByTheTextBeforeItsGap)
{
	using openblack::gui::list_mouse::PlaceOf;
	// a box from 100 to 700, the list from 120 to 440; an item from 150 to 175 of text 26 high, 201 wide, 120 before
	// the gap: (100 - 201 + 700) / 2 = 299 (cut towards zero), then 120 on
	const auto place = PlaceOf(100, 700, 120, 440, 150, 175, 26, 201, 120);
	ASSERT_TRUE(place.has_value());
	EXPECT_EQ(place->x, 419);
	EXPECT_EQ(place->y, 150);
	// the item is shorter than the text size: as high as the item
	EXPECT_EQ(place->size, 25);
	EXPECT_EQ(PlaceOf(100, 700, 120, 440, 150, 190, 26, 201, 120)->size, 26);
	// widths past the box are cut to it
	EXPECT_EQ(PlaceOf(100, 700, 120, 440, 150, 175, 26, 900, 900)->x, 700);
	// an item cut by either end of the list has none
	EXPECT_FALSE(PlaceOf(100, 700, 120, 440, 110, 135, 26, 201, 120).has_value());
	EXPECT_FALSE(PlaceOf(100, 700, 120, 440, 430, 455, 26, 201, 120).has_value());
}

// On the screen the picture's place is taken as the game takes it: the box's sides and the item's top and bottom (cut
// to the text size first) placed on the screen, the text's widths at the list's own size. On 800 by 600 or more that is
// the dialog's place moved to the screen; on a smaller screen, where the text is drawn smaller, it stands off the gap
TEST(GameMenu, AControlsMousePictureIsPlacedOnTheScreenWithTheTextsWidthsAtItsOwnSize)
{
	using openblack::gui::DialogPainter;
	using openblack::gui::list_mouse::PlaceOf;
	using openblack::gui::list_mouse::PlaceOnScreen;
	const auto on = [](glm::u16vec2 resolution) {
		return [resolution](int x, int y) {
			return glm::ivec2(
			    DialogPainter::PointOnScreen(resolution, glm::vec2(static_cast<float>(x), static_cast<float>(y))));
		};
	};
	// 1024 by 768: the dialog's place, 112 and 84 on
	const auto large = PlaceOnScreen(on({1024, 768}), 100, 700, 120, 440, 150, 175, 26, 201, 120);
	const auto dialog = PlaceOf(100, 700, 120, 440, 150, 175, 26, 201, 120);
	ASSERT_TRUE(large.has_value());
	EXPECT_EQ(large->x, dialog->x + 112);
	EXPECT_EQ(large->y, dialog->y + 84);
	EXPECT_EQ(large->size, dialog->size);
	EXPECT_EQ(PlaceOnScreen(on({1024, 768}), 100, 700, 120, 440, 150, 190, 26, 201, 120)->size, 26);
	// 640 by 480, the dialog space divided by 650 / 480: the sides at 98 and 541, the top at 129 and the bottom at 147,
	// so (98 - 201 + 541) / 2 + 120 = 339, where the dialog's place would be at 334
	const auto small = PlaceOnScreen(on({640, 480}), 100, 700, 120, 440, 150, 175, 26, 201, 120);
	ASSERT_TRUE(small.has_value());
	EXPECT_EQ(small->x, 339);
	EXPECT_EQ(small->y, 129);
	EXPECT_EQ(small->size, 18);
	EXPECT_EQ(on({640, 480})(dialog->x, dialog->y).x, 334);
	// an item cut by either end of the list has none, judged in the dialog space
	EXPECT_FALSE(PlaceOnScreen(on({640, 480}), 100, 700, 120, 440, 110, 135, 26, 201, 120).has_value());
	EXPECT_FALSE(PlaceOnScreen(on({640, 480}), 100, 700, 120, 440, 430, 455, 26, 201, 120).has_value());
}

TEST(GameMenu, ListsTheControls)
{
	const MenuFixture f;
	const auto& items = f.menu.GetControls().GetItems();
	ASSERT_EQ(items.size(), 33);
	// A control's text: the action, its key and its mouse button after a gap for the mouse's picture
	EXPECT_EQ(items[0].text, u"Help : F1 ");
	EXPECT_FALSE(items[0].mouseCell.has_value());
	EXPECT_EQ(items[1].text, u"Move :       (LMB)");
	EXPECT_EQ(items[1].mouseCell, 9);
	EXPECT_TRUE(items[1].mouseMirrored);
	EXPECT_EQ(items[6].text, u"Zoom On : CTRL ");
	EXPECT_EQ(items[6].mouseCell, 10);
	EXPECT_EQ(items[29].text, u" : CTRL + S ");
}

TEST(GameMenu, PushScrollIsReportedAsItIsClicked)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	ASSERT_EQ(f.menu.GetPage(), Page::Options);
	// AutoSave's square at 285, 450 is not Push Scroll
	Click(f.menu, {297, 462});
	EXPECT_FALSE(f.menu.TakePushScrollChanged());
	// Push Scroll's at 485, 450, reported once
	Click(f.menu, {497, 462});
	EXPECT_TRUE(f.menu.GetSettings().pushScrolling);
	EXPECT_TRUE(f.menu.TakePushScrollChanged());
	EXPECT_FALSE(f.menu.TakePushScrollChanged());
}

namespace
{
/// A point of the Controls page's list on a row
glm::ivec2 ControlRow(const GameMenu& menu, size_t row)
{
	for (int y = 120; y < 440; ++y)
	{
		if (menu.GetControls().ItemAt(y) == row)
		{
			return {400, y};
		}
	}
	return {400, 0};
}

/// A double click on a row of the Controls page: its first click picks it, its second press binds it anew
void DoubleClick(GameMenu& menu, glm::ivec2 point)
{
	menu.MouseDown(point);
	menu.MouseUp(point);
	menu.MouseDown(point, true);
	menu.MouseUp(point);
}
} // namespace

// The game's key binding box: a double click on an action asks for its key or button in a box of a Cancel and an OK;
// a key it takes (with the modifier held) or a button pressed away from the answers is shown, and the OK binds the
// last one, taking it off any other action
TEST(GameMenu, ADoubleClickedActionIsBoundToTheKeyOrButtonPressed)
{
	using openblack::gui::control_bindings::Mouse;
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);

	// Help: Ctrl + Z, by its OK on the right
	DoubleClick(f.menu, ControlRow(f.menu, 0));
	ASSERT_EQ(f.menu.GetQuestionText(), u"Define a key for Help:");
	f.menu.BindingKey(SDL_SCANCODE_Z, false, true, false);
	EXPECT_EQ(f.menu.GetQuestionText(), u"Define a key for Help:\nCTRL + Z");
	// P is never bound: the box keeps the last key
	f.menu.BindingKey(SDL_SCANCODE_P, false, false, false);
	EXPECT_EQ(f.menu.GetQuestionText(), u"Define a key for Help:\nCTRL + Z");
	EXPECT_EQ(Click(f.menu, k_No), Action::RedefineControl);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetControlBindings()[0].key, 0x2C);
	EXPECT_EQ(f.menu.GetControlBindings()[0].modifier, 0x1D);
	// Rotate Left keeps its Z alone
	EXPECT_EQ(f.menu.GetControlBindings()[13].key, 0x2C);

	// Move: Z alone, by its OK on the right; Rotate Left loses it
	DoubleClick(f.menu, ControlRow(f.menu, 1));
	f.menu.BindingKey(SDL_SCANCODE_Z, false, false, false);
	EXPECT_EQ(Click(f.menu, k_No), Action::RedefineControl);
	EXPECT_EQ(f.menu.GetControlBindings()[1].key, 0x2C);
	EXPECT_EQ(f.menu.GetControlBindings()[13].key, 0);

	// Help: the left button, pressed away from the answers; Move loses it
	DoubleClick(f.menu, ControlRow(f.menu, 0));
	f.menu.BindingMouse({100, 100}, Mouse::Left);
	// a press on the OK is the OK's, not a binding
	f.menu.BindingMouse(k_No, Mouse::Right);
	EXPECT_EQ(Click(f.menu, k_No), Action::RedefineControl);
	EXPECT_EQ(f.menu.GetControlBindings()[0].mouse, Mouse::Left);
	EXPECT_EQ(f.menu.GetControlBindings()[1].mouse, Mouse::None);
	EXPECT_EQ(f.menu.GetControlBindings()[0].key, 0x2C);
	// with Move no longer the left button, Zoom On shows no picture of both buttons
	EXPECT_FALSE(f.menu.GetControls().GetItems()[6].mouseCell.has_value());

	// Escape cancels: nothing changes
	DoubleClick(f.menu, ControlRow(f.menu, 2));
	f.menu.BindingKey(SDL_SCANCODE_X, false, false, false);
	EXPECT_EQ(f.menu.Escape(), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetControlBindings()[2].key, 0);

	// Return is a key the box takes: it is bound, then answers the OK
	DoubleClick(f.menu, ControlRow(f.menu, 3));
	f.menu.BindingKey(SDL_SCANCODE_RETURN, false, false, false);
	EXPECT_EQ(f.menu.KeyDown(SDLK_RETURN), Action::RedefineControl);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetControlBindings()[3].key, 0x1C);

	// a double click on another row than the one its first click picked asks nothing
	Click(f.menu, ControlRow(f.menu, 2));
	f.menu.MouseDown(ControlRow(f.menu, 3), true);
	f.menu.MouseUp(ControlRow(f.menu, 3));
	EXPECT_FALSE(f.menu.IsAskingToQuit());

	// Load Defaults puts the page's bindings back too
	Click(f.menu, {400, 550});
	EXPECT_EQ(Click(f.menu, k_No), Action::LoadDefaultControls);
	EXPECT_EQ(f.menu.GetControlBindings()[0].key, 0x3B);
	EXPECT_EQ(f.menu.GetControlBindings()[1].mouse, Mouse::Left);
}

// Before a load of a save made with other mods than run now, the menu asks first: OK loads it anyway, Cancel does not
TEST(GameMenu, BeforeALoadOfASaveOfOtherModsTheMenuAsksToLoadItAnywayOrNot)
{
	// one fixture only: the renderer's Noop is made once a test
	MenuFixture f;
	f.menu.AskToLoadDespiteMods(u"This game was saved with other mods:\nadded: grass 1.0\nLoad it anyway?");
	EXPECT_TRUE(f.menu.IsAskingToQuit());
	// the Cancel, on the left, loads nothing
	EXPECT_EQ(Click(f.menu, k_Yes), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	// the OK, on the right, loads it anyway
	f.menu.AskToLoadDespiteMods(u"This game was saved with other mods:\nmissing: grass 1.0\nLoad it anyway?");
	EXPECT_EQ(Click(f.menu, k_No), Action::LoadDespiteMods);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
}

// Leaving the Controls page, by another tab, keeps its bindings with the profile, and so does the menu closing over any
// page, as the original's main menu does; a profile's bindings given to the page are listed
TEST(GameMenu, LeavingTheControlsPageKeepsItsBindings)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);
	EXPECT_FALSE(f.menu.TakeControlsLeft());
	Click(f.menu, TabCentre(3));
	EXPECT_TRUE(f.menu.TakeControlsLeft());
	EXPECT_FALSE(f.menu.TakeControlsLeft());
	Click(f.menu, TabCentre(4));
	f.menu.Close();
	EXPECT_TRUE(f.menu.TakeControlsLeft());
	f.menu.Open();
	ASSERT_EQ(f.menu.GetPage(), Page::Main);
	f.menu.Close();
	EXPECT_TRUE(f.menu.TakeControlsLeft());

	auto bindings = openblack::gui::control_bindings::k_Bindings;
	bindings.at(0).key = 0x2C;
	f.menu.SetControlBindings(bindings);
	EXPECT_EQ(f.menu.GetControlBindings()[0].key, 0x2C);
	EXPECT_EQ(f.menu.GetControlBindings()[5].key, 0x14);
}

TEST(GameMenu, LoadDefaultsAsksFirstWithItsOwnLabel)
{
	MenuFixture f;
	Click(f.menu, ButtonCentre(3));
	Click(f.menu, TabCentre(4));
	ASSERT_EQ(f.menu.GetPage(), Page::Controls);
	constexpr glm::ivec2 k_LoadDefaults {400, 550};
	// The box of a Cancel and an OK: the Cancel, on the left, leaves the bindings as they are
	EXPECT_EQ(Click(f.menu, k_LoadDefaults), Action::None);
	EXPECT_EQ(f.menu.GetQuestionText(), u"Load Defaults");
	EXPECT_EQ(Click(f.menu, k_Yes), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	// The OK, on the right, puts them back
	Click(f.menu, k_LoadDefaults);
	EXPECT_EQ(Click(f.menu, k_No), Action::LoadDefaultControls);
	EXPECT_EQ(f.menu.GetPage(), Page::Controls);
	// Escape is its Cancel, Return its OK, and no letter answers it
	Click(f.menu, k_LoadDefaults);
	EXPECT_EQ(f.menu.Escape(), Action::None);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	Click(f.menu, k_LoadDefaults);
	EXPECT_EQ(f.menu.TextInput(u"s"), Action::None);
	EXPECT_TRUE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.KeyDown(SDLK_RETURN), Action::LoadDefaultControls);
	EXPECT_FALSE(f.menu.IsAskingToQuit());
	EXPECT_EQ(f.menu.GetPage(), Page::Controls);
}

namespace
{
/// A tattoo editor that only counts what the dialog asks of it
class FakeTattooEditor final: public openblack::ecs::systems::TattooEditorSystemInterface
{
public:
	void Open(entt::entity /*creature*/, const openblack::creature_tattoo_editor::Orbit& /*view*/) override { open = true; }
	void Close() override { open = false; }
	[[nodiscard]] bool IsOpen() const override { return open; }
	[[nodiscard]] std::optional<entt::entity> GetCreature() const override { return std::nullopt; }
	[[nodiscard]] const openblack::creature_tattoo_editor::Orbit& GetView() const override { return view; }
	[[nodiscard]] const openblack::creature_tattoo_editor::Session& GetSession() const override { return session; }
	void Update(float /*milliseconds*/) override {}
	void Steer(glm::ivec2 /*grab*/, glm::ivec2 /*pointer*/, float /*milliseconds*/) override {}
	void Hover(std::span<const openblack::creature_tattoo_editor::SiteOnScreen> /*sites*/, glm::ivec2 /*pointer*/) override {}
	[[nodiscard]] std::optional<uint8_t> GetHoveredSite() const override { return hovered; }
	[[nodiscard]] std::optional<glm::ivec2> GetHoveredPoint() const override { return std::nullopt; }
	bool Drop(uint8_t /*design*/, const glm::u8vec3& /*colour*/) override { return false; }
	std::optional<openblack::creature_tattoo::Slot> Lift() override { return std::exchange(lifted, std::nullopt); }
	openblack::creature_tattoo_editor::Accept Ok(bool /*networkGame*/) override
	{
		++oks;
		open = false;
		return openblack::creature_tattoo_editor::Accept::Close;
	}
	void Answered() override {}
	void Cancel() override
	{
		++cancels;
		open = false;
	}

	bool open {true};
	int oks {0};
	int cancels {0};
	openblack::creature_tattoo_editor::Orbit view {};
	openblack::creature_tattoo_editor::Session session {};
	/// The place under the pointer, and the tattoo the next lift takes off it
	std::optional<uint8_t> hovered;
	std::optional<openblack::creature_tattoo::Slot> lifted;
};
} // namespace

TEST(TattooEditorDialog, TakesOnlyEnterAndEscapeOfTheKeys)
{
	// The movement keys go past the dialog to the camera, which closes the editor as it is
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	TattooEditorDialog dialog(texts, font);
	FakeTattooEditor editor;
	dialog.Open(false);
	for (const int key : {SDLK_w, SDLK_a, SDLK_s, SDLK_d, SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT})
	{
		EXPECT_FALSE(dialog.KeyDown(key, editor));
	}
	EXPECT_TRUE(dialog.IsOpen());
	EXPECT_EQ(editor.oks + editor.cancels, 0);
	// Enter is OK and Escape Cancel
	EXPECT_TRUE(dialog.KeyDown(SDLK_RETURN, editor));
	EXPECT_EQ(editor.oks, 1);
	EXPECT_FALSE(dialog.IsOpen());
	editor.open = true;
	dialog.Open(false);
	EXPECT_TRUE(dialog.KeyDown(SDLK_ESCAPE, editor));
	EXPECT_EQ(editor.cancels, 1);
	EXPECT_FALSE(dialog.IsOpen());
}

TEST(TattooEditorDialog, TheSymbolsAreTwoColumnsOfEightEitherSideOfTheCreature)
{
	// The first eight at x 80 and the rest at x 656, each column from y 35 down in steps of 65
	for (size_t i = 0; i < 16; ++i)
	{
		const auto row = static_cast<int>(i % 8);
		EXPECT_EQ(TattooEditorDialog::GetSymbolPosition(i), glm::ivec2(i < 8 ? 80 : 656, 35 + (65 * row))) << i;
	}
	EXPECT_EQ(TattooEditorDialog::GetSymbolPosition(7), glm::ivec2(80, 490));
	EXPECT_EQ(TattooEditorDialog::GetSymbolPosition(8), glm::ivec2(656, 35));
}

namespace
{
/// Whether all sixteen symbols, and the dialog, have the one colour
void ExpectSymbolsTinted(const TattooEditorDialog& dialog, glm::u8vec4 tint)
{
	EXPECT_EQ(dialog.GetTint(), tint);
	for (size_t i = 0; i < 16; ++i)
	{
		EXPECT_EQ(dialog.GetSymbol(i).tint, tint) << i;
	}
}

/// A point on the palette, and points on the brightness bar beside the right column of symbols: one above the bar, one
/// below it and one just past its middle, where the bar gives the palette's colour itself
constexpr glm::ivec2 k_OnPalette {50, 40};
constexpr glm::ivec2 k_OnBrightness {740, 40};
constexpr glm::ivec2 k_AboveBrightness {740, 0};
constexpr glm::ivec2 k_BelowBrightness {740, 600};
constexpr glm::ivec2 k_BrightnessMiddle {740, 295};
} // namespace

TEST(TattooEditorDialog, EitherPickersDragTintsAllSixteenSymbols)
{
	// The bar's colour at its arrow: towards black above its middle, keeping the bar's opacity, which is none until a
	// palette colour is picked, and towards white from its middle down, opaque
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	TattooEditorDialog tattoo(texts, font);
	FakeTattooEditor editor;
	const std::vector<std::array<uint8_t, 3>> palette(static_cast<size_t>(32) * 128, {200, 100, 50});
	tattoo.Open(false);
	tattoo.Update(0.1f, editor, palette, false);
	ExpectSymbolsTinted(tattoo, {255, 255, 255, 255});

	tattoo.MouseDown(k_OnBrightness);
	tattoo.MouseMove(k_AboveBrightness);
	tattoo.Update(0.1f, editor, palette, true);
	ExpectSymbolsTinted(tattoo, {0, 0, 0, 0});
	tattoo.MouseMove(k_BelowBrightness);
	tattoo.Update(0.1f, editor, palette, true);
	ExpectSymbolsTinted(tattoo, {255, 255, 255, 255});
	tattoo.MouseUp(k_BelowBrightness, editor);

	// The palette's colour becomes the bar's middle, opaque; the bar's arrow stays at the bottom
	tattoo.MouseDown(k_OnPalette);
	ExpectSymbolsTinted(tattoo, {255, 255, 255, 255});
	tattoo.MouseUp(k_OnPalette, editor);
	tattoo.MouseDown(k_BrightnessMiddle);
	ExpectSymbolsTinted(tattoo, {200, 100, 50, 255});
	tattoo.MouseMove(k_AboveBrightness);
	tattoo.Update(0.1f, editor, palette, true);
	ExpectSymbolsTinted(tattoo, {0, 0, 0, 255});
	tattoo.MouseUp(k_AboveBrightness, editor);
}

TEST(TattooEditorDialog, LiftingATattooOffTintsTheSymbolsWithItsColourAndLeavesThePickers)
{
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	TattooEditorDialog tattoo(texts, font);
	FakeTattooEditor editor;
	const std::vector<std::array<uint8_t, 3>> palette(static_cast<size_t>(32) * 128, {200, 100, 50});
	tattoo.Open(false);
	tattoo.Update(0.1f, editor, palette, false);
	tattoo.MouseDown(k_OnPalette);
	tattoo.MouseUp(k_OnPalette, editor);

	// Pressing on a place with a tattoo lifts it off: its symbol is dragged and all sixteen take its colour, opaque
	editor.hovered = uint8_t {3};
	editor.lifted = openblack::creature_tattoo::Slot {.design = 5, .site = 3, .colour = {10, 20, 30}};
	tattoo.Update(0.1f, editor, palette, true);
	EXPECT_FALSE(editor.lifted.has_value());
	EXPECT_TRUE(tattoo.GetSymbol(5).IsDragging());
	ExpectSymbolsTinted(tattoo, {10, 20, 30, 255});
	editor.hovered.reset();
	tattoo.MouseUp(k_OnPalette, editor);

	// The pickers are as they were: the bar's middle is still the palette's colour
	tattoo.MouseDown(k_BrightnessMiddle);
	ExpectSymbolsTinted(tattoo, {200, 100, 50, 255});
	tattoo.MouseUp(k_BrightnessMiddle, editor);
}

TEST(HideAllDialogs, TheMenuClosesAndTheTempleBoxesGoWithNeitherOkNorCancel)
{
	// As the bars come in: the menu fades out over a fifth of a second; the tattoo editor closes with its box, with
	// neither OK nor Cancel, its tattoos as they are, and the history's buttons go
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	GameMenu menu(texts, font, u"aaa", MenuSettings {});
	TattooEditorDialog tattoo(texts, font);
	StoryHistoryBox history(texts, font);
	FakeTattooEditor editor;
	menu.Open();
	tattoo.Open(false);
	history.SetShown(true);
	menu.Update(0.6f);
	tattoo.Update(0.6f, editor, {}, false);
	history.Update(0.6f);

	HideAllDialogs(menu, tattoo, history, &editor);

	EXPECT_FALSE(menu.IsOpen());
	EXPECT_TRUE(menu.IsVisible());
	menu.Update(0.21f);
	EXPECT_FALSE(menu.IsVisible());
	EXPECT_FALSE(tattoo.IsOpen());
	EXPECT_EQ(editor.oks + editor.cancels, 0);
	EXPECT_FALSE(editor.open);
	EXPECT_FALSE(history.IsActive());
	// Nothing is up: putting them away again changes nothing
	HideAllDialogs(menu, tattoo, history, &editor);
	EXPECT_FALSE(menu.IsOpen());
	EXPECT_EQ(editor.oks + editor.cancels, 0);
}

TEST(LeaveTemple, TheOptionsStayUpAndTheHistorysButtonsGo)
{
	// Leaving the temple puts no dialog away: the options the options room opened stay up, out of the temple
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	GameMenu menu(texts, font, u"aaa", MenuSettings {});
	StoryHistoryBox history(texts, font);
	menu.SetInsideTemple(true);
	menu.Open();
	menu.ShowPage(GameMenu::Page::Options, GameMenu::PageSwitch::Replace);
	history.SetShown(true);
	history.Update(0.6f);

	LeaveTemple(menu, history);

	EXPECT_TRUE(menu.IsOpen());
	EXPECT_FALSE(menu.IsInsideTemple());
	EXPECT_FALSE(history.IsActive());
}

TEST(TattooEditorDialog, ShownAgainItFadesInFromNothing)
{
	// As every box shown: from nothing over half a second, even when it was still fading out
	const NoopRenderer renderer;
	const auto texts = MenuTexts();
	const auto font = LoadFont();
	TattooEditorDialog tattoo(texts, font);
	StoryHistoryBox history(texts, font);
	FakeTattooEditor editor;
	tattoo.Open(false);
	history.SetShown(true);
	tattoo.Update(0.6f, editor, {}, false);
	history.Update(0.6f);
	ASSERT_EQ(tattoo.GetAlpha(), 1.0f);
	ASSERT_EQ(history.GetAlpha(), 1.0f);
	tattoo.Close();
	history.SetShown(false);
	tattoo.Update(0.05f, editor, {}, false);
	history.Update(0.05f);
	EXPECT_GT(tattoo.GetAlpha(), 0.0f);
	EXPECT_GT(history.GetAlpha(), 0.0f);
	tattoo.Open(false);
	history.SetShown(true);
	EXPECT_EQ(tattoo.GetAlpha(), 0.0f);
	EXPECT_EQ(history.GetAlpha(), 0.0f);
	tattoo.Update(0.6f, editor, {}, false);
	history.Update(0.6f);
	EXPECT_EQ(tattoo.GetAlpha(), 1.0f);
	EXPECT_EQ(history.GetAlpha(), 1.0f);
}

namespace
{
/// The Game Statistics box's texts, by the names the original's box reads: the six tabs, the end of a game's first tab,
/// the heading, the Back arrow, the line graphs, the check boxes and the totals' heading
TextDatabase StatisticsTexts()
{
	std::u16string script;
	const std::vector<std::pair<std::u16string, std::u16string>> texts = {
	    {u"HELP_TEXT_DIALOG_ADDITION_88", u"Main Menu"},
	    {u"HELP_TEXT_DIALOG_ADDITION_111", u"Player Stats"},
	    {u"HELP_TEXT_DIALOG_ADDITION_46", u"Creature Stats"},
	    {u"HELP_TEXT_DIALOG_ADDITION_138", u"Town Stats"},
	    {u"HELP_TEXT_DIALOG_ADDITION_87", u"Miracle Stats"},
	    {u"HELP_TEXT_DIALOG_ADDITION_124", u"Tech Stats"},
	    {u"HELP_TEXT_GAME_OVER", u"Game Over"},
	    {u"HELP_TEXT_DIALOG_ADDITION_61", u"Game Statistics"},
	    {u"HELP_TEXT_DIALOG_TATOOBACK", u"Back"},
	    {u"HELP_TEXT_PAUSE_STATS_05", u"Influence"},
	    {u"HELP_TEXT_PAUSE_STATS_06", u"Population"},
	    {u"HELP_TEXT_PAUSE_STATS_07", u"Graphic"},
	    {u"HELP_TEXT_PAUSE_STATS_08", u"Numeric"},
	    {u"HELP_TEXT_PAUSE_STATS_03", u"Total"},
	    {u"HELP_TEXT_PAUSE_STATS_151", u"Statistics"},
	};
	for (const auto& [name, text] : texts)
	{
		script.append(u"ADD_TEXT(1, N, \"").append(name).append(u"\", \"").append(text).append(u"\")\n");
	}
	TextDatabase database;
	database.AddScript(Utf16Script(script));
	return database;
}

/// Two players with a few figures
openblack::statistics::BoxFigures TwoPlayersFigures()
{
	openblack::statistics::BoxFigures figures;
	figures.playersInGame = 2;
	figures.landNumber = 1;
	openblack::statistics::PlayerFigures one {.player = openblack::PlayerNames::PLAYER_ONE};
	one.population = 40;
	one.births = 3;
	openblack::statistics::PlayerFigures two {.player = openblack::PlayerNames::PLAYER_TWO};
	two.population = 10;
	two.births = 1;
	figures.players = {one, two};
	return figures;
}

struct StatisticsFixture
{
	NoopRenderer renderer;
	TextDatabase texts = StatisticsTexts();
	GameFont font = LoadFont();
	int backs {0};
	StatisticsBox box {texts, font, [this] { ++backs; }};

	StatisticsFixture() { box.Open(TwoPlayersFigures(), openblack::PlayerNames::PLAYER_ONE, false); }

	void Click(glm::ivec2 point)
	{
		auto& dialog = box.GetDialog();
		dialog.MouseMove(point);
		dialog.MouseDown(point);
		dialog.MouseUp(point);
	}
	bool Over(glm::ivec2 point)
	{
		box.GetDialog().MouseMove(point);
		return box.GetDialog().IsPointerOverControl();
	}
};

/// The middle of one of the box's tabs: six across the box from 10, 130 wide each
glm::ivec2 StatisticsTab(size_t index)
{
	return {75 + (130 * static_cast<int>(index)), 30};
}
} // namespace

TEST(StatisticsBox, IsSetUpAsTheOriginal)
{
	// The heading's band, the three graph boxes, the two line graphs and the list, as the original makes them
	EXPECT_EQ(StatisticsBox::k_Heading.min, glm::ivec2(40, 60));
	EXPECT_EQ(StatisticsBox::k_Heading.max, glm::ivec2(760, 88));
	const std::array<int, 3> left {40, 290, 540};
	for (size_t i = 0; i < left.size(); ++i)
	{
		EXPECT_EQ(StatisticsBox::k_GraphBoxes.at(i).min, glm::ivec2(left.at(i), 100));
		EXPECT_EQ(StatisticsBox::k_GraphBoxes.at(i).Width(), 220);
		EXPECT_EQ(StatisticsBox::k_GraphBoxes.at(i).Height(), 230);
	}
	EXPECT_EQ(StatisticsBox::k_Influence.min, glm::ivec2(40, 100));
	EXPECT_EQ(StatisticsBox::k_Influence.max, glm::ivec2(510, 200));
	EXPECT_EQ(StatisticsBox::k_Population.min, glm::ivec2(40, 230));
	EXPECT_EQ(StatisticsBox::k_Population.max, glm::ivec2(510, 330));
	EXPECT_EQ(StatisticsBox::k_List.min, glm::ivec2(40, 365));
	EXPECT_EQ(StatisticsBox::k_List.max, glm::ivec2(760, 515));
	// The Back arrow, 40 across, and the two check boxes along the bottom
	EXPECT_EQ(StatisticsBox::k_BackAt, glm::ivec2(20, 530));
	EXPECT_EQ(StatisticsBox::k_BackSize, 40);
	EXPECT_EQ(StatisticsBox::k_GraphicAt, glm::ivec2(290, 530));
	EXPECT_EQ(StatisticsBox::k_NumericAt, glm::ivec2(490, 530));
	// Small text for the tabs and the list, mid text for the heading
	EXPECT_EQ(StatisticsBox::k_TabTextSize, DialogPainter::k_SmallTextSize);
	EXPECT_EQ(StatisticsBox::k_ListTextSize, DialogPainter::k_SmallTextSize);
	EXPECT_EQ(StatisticsBox::k_HeadingTextSize, DialogPainter::k_MidTextSize);
	EXPECT_EQ(StatisticsBox::k_HeadingText, "HELP_TEXT_DIALOG_ADDITION_61");
	EXPECT_EQ(StatisticsBox::k_BackText, "HELP_TEXT_DIALOG_TATOOBACK");
	EXPECT_EQ(StatisticsBox::k_InfluenceText, "HELP_TEXT_PAUSE_STATS_05");
	EXPECT_EQ(StatisticsBox::k_PopulationText, "HELP_TEXT_PAUSE_STATS_06");
	EXPECT_EQ(StatisticsBox::k_GraphicText, "HELP_TEXT_PAUSE_STATS_07");
	EXPECT_EQ(StatisticsBox::k_NumericText, "HELP_TEXT_PAUSE_STATS_08");
	EXPECT_EQ(StatisticsBox::k_TotalText, "HELP_TEXT_PAUSE_STATS_03");
}

TEST(StatisticsBox, ItsControlsAnswerAtTheirPlaces)
{
	StatisticsFixture f;
	// Player Stats: the two line graphs on the left and the right hand graph box
	EXPECT_TRUE(f.Over({40, 100}));
	EXPECT_TRUE(f.Over({509, 199}));
	EXPECT_FALSE(f.Over({100, 215}));
	EXPECT_TRUE(f.Over({100, 230}));
	EXPECT_FALSE(f.Over({520, 150}));
	EXPECT_TRUE(f.Over({540, 150}));
	// Town Stats: the three graph boxes, 30 apart
	f.box.SetTab(statistics_box::Tab::Town);
	EXPECT_TRUE(f.Over({259, 329}));
	EXPECT_FALSE(f.Over({260, 200}));
	EXPECT_TRUE(f.Over({290, 200}));
	EXPECT_FALSE(f.Over({100, 99}));
	EXPECT_FALSE(f.Over({100, 330}));
	EXPECT_TRUE(f.Over({759, 329}));
	// The list below them
	EXPECT_FALSE(f.Over({100, 364}));
	EXPECT_TRUE(f.Over({100, 365}));
	EXPECT_FALSE(f.Over({39, 400}));
	// The heading takes no clicks
	EXPECT_FALSE(f.Over({400, 70}));
}

// As the original's box, a tab replaces every row of the list, which leaves it at its top
TEST(StatisticsBox, ATabPutsTheListBackAtItsTop)
{
	StatisticsFixture f;
	const auto& list = *f.box.GetList();
	// a press on the list's bar at its foot, below the thumb
	f.Click({755, 510});
	ASSERT_GT(list.GetScroll(), 0.0f);
	f.Click(StatisticsTab(2));
	EXPECT_EQ(list.GetScroll(), 0.0f);
}

TEST(StatisticsBox, SixTabsReadTheOriginalsTextsAndOpenTheirPages)
{
	EXPECT_EQ(StatisticsBox::k_TabTexts,
	          (std::array<std::string_view, statistics_box::k_TabCount> {
	              "HELP_TEXT_DIALOG_ADDITION_88", "HELP_TEXT_DIALOG_ADDITION_111", "HELP_TEXT_DIALOG_ADDITION_46",
	              "HELP_TEXT_DIALOG_ADDITION_138", "HELP_TEXT_DIALOG_ADDITION_87", "HELP_TEXT_DIALOG_ADDITION_124"}));
	EXPECT_EQ(StatisticsBox::k_GameOverText, "HELP_TEXT_GAME_OVER");
	// A tab without its text takes no click: each tab is found by its own text
	StatisticsFixture f;
	const std::array<statistics_box::Tab, 5> pages {statistics_box::Tab::Player, statistics_box::Tab::Creature,
	                                                statistics_box::Tab::Town, statistics_box::Tab::Miracle,
	                                                statistics_box::Tab::Tech};
	for (size_t i = pages.size(); i > 0; --i)
	{
		f.Click(StatisticsTab(i));
		EXPECT_EQ(f.box.GetTab(), pages.at(i - 1));
	}
	EXPECT_EQ(f.backs, 0);
	f.Click(StatisticsTab(0));
	EXPECT_EQ(f.backs, 1);
	// Opened from the end of a game the first tab reads Game Over, and still goes back
	f.box.Open(TwoPlayersFigures(), openblack::PlayerNames::PLAYER_ONE, true);
	f.Click(StatisticsTab(0));
	EXPECT_EQ(f.backs, 2);
}

TEST(EndGameBox, ItsStatisticsTabOpensTheGameStatisticsWhoseFirstTabAndBackComeBackToIt)
{
	NoopRenderer renderer;
	const TextDatabase texts = StatisticsTexts();
	const GameFont font = LoadFont();
	EndGameBox box {texts, font};
	int taken = 0;
	box.SetStatisticsSource([&taken] {
		++taken;
		return std::pair {TwoPlayersFigures(), openblack::PlayerNames::PLAYER_ONE};
	});
	box.Open({.box = {.kind = openblack::end_game_box::Kind::Won, .watch = false}, .title = u"won", .colour = glm::vec4(1.0f)});
	const auto click = [&box](glm::ivec2 point) {
		box.MouseMove(point);
		box.MouseDown(point);
		box.MouseUp(point);
	};
	// the end box's seven tabs share its width, 40 high above it
	const auto tab = [](size_t index) {
		const auto& box = EndGameBox::k_Box;
		const auto width = static_cast<float>(box.Width()) / 7.0f;
		const auto left = static_cast<float>(box.min.x) + (width * static_cast<float>(index));
		return glm::ivec2(static_cast<int>(left + (width / 2.0f)), box.min.y - 20);
	};
	ASSERT_TRUE(box.ShowsItself());
	// the third tab, Statistics, opens the Game Statistics box in the end box's place, the figures taken as it opens
	click(tab(2));
	EXPECT_TRUE(box.ShowsStatistics());
	EXPECT_EQ(taken, 1);
	// its first tab, Game Over, comes back to the end box as it opened
	click(StatisticsTab(0));
	EXPECT_FALSE(box.ShowsStatistics());
	EXPECT_TRUE(box.ShowsItself());
	// and so does its Back arrow
	click(tab(2));
	ASSERT_TRUE(box.ShowsStatistics());
	click({40, 550});
	EXPECT_TRUE(box.ShowsItself());
	EXPECT_EQ(taken, 2);
}

TEST(EndGameBox, ItTellsItShowsItselfAsItOpensAndBackFromItsStatisticsTab)
{
	NoopRenderer renderer;
	const TextDatabase texts = StatisticsTexts();
	const GameFont font = LoadFont();
	EndGameBox box {texts, font};
	box.SetStatisticsSource([] { return std::pair {TwoPlayersFigures(), openblack::PlayerNames::PLAYER_ONE}; });
	std::vector<openblack::end_game_box::Kind> shown;
	box.SetShownListener([&shown](const openblack::end_game_box::Box& opened) { shown.push_back(opened.kind); });
	const auto click = [&box](glm::ivec2 point) {
		box.MouseMove(point);
		box.MouseDown(point);
		box.MouseUp(point);
	};
	const auto statisticsTab = [] {
		const auto& rect = EndGameBox::k_Box;
		const auto width = static_cast<float>(rect.Width()) / 7.0f;
		const auto left = static_cast<float>(rect.min.x) + (width * 2.0f);
		return glm::ivec2(static_cast<int>(left + (width / 2.0f)), rect.min.y - 20);
	};
	box.Open(
	    {.box = {.kind = openblack::end_game_box::Kind::Lost, .watch = true}, .title = u"lost", .colour = glm::vec4(1.0f)});
	ASSERT_EQ(shown.size(), 1u);
	EXPECT_EQ(shown.back(), openblack::end_game_box::Kind::Lost);
	// the Game Statistics box over it is not the end box showing itself
	click(statisticsTab());
	ASSERT_TRUE(box.ShowsStatistics());
	EXPECT_EQ(shown.size(), 1u);
	// coming back to it is
	click(StatisticsTab(0));
	ASSERT_TRUE(box.ShowsItself());
	EXPECT_EQ(shown.size(), 2u);
	// and so is the box opening again with other contents
	box.Open({.box = {.kind = openblack::end_game_box::Kind::Won, .watch = false}, .title = u"won", .colour = glm::vec4(1.0f)});
	ASSERT_EQ(shown.size(), 3u);
	EXPECT_EQ(shown.back(), openblack::end_game_box::Kind::Won);
}

TEST(StatisticsBox, ItOpensOnPlayerStatsWithTheFiguresTakenOnce)
{
	StatisticsFixture f;
	EXPECT_EQ(f.box.GetTab(), statistics_box::Tab::Player);
	// Every tab lists the figures the box took as it opened
	const auto figures = TwoPlayersFigures();
	f.box.SetTab(statistics_box::Tab::Town);
	f.box.SetTab(statistics_box::Tab::Player);
	f.box.SetTab(statistics_box::Tab::Town);
	const auto expected = statistics_box::MakePage(statistics_box::Tab::Town, figures, openblack::PlayerNames::PLAYER_ONE);
	ASSERT_EQ(f.box.GetPage().rows.size(), expected.rows.size());
	for (size_t i = 0; i < expected.rows.size(); ++i)
	{
		EXPECT_EQ(f.box.GetPage().rows.at(i).label, expected.rows.at(i).label);
		EXPECT_EQ(f.box.GetPage().rows.at(i).values, expected.rows.at(i).values);
	}
	// Opened again, it is on Player Stats again
	f.box.Open(figures, openblack::PlayerNames::PLAYER_ONE, false);
	EXPECT_EQ(f.box.GetTab(), statistics_box::Tab::Player);
}

TEST(StatisticsBox, TheBackArrowClosesTheBox)
{
	StatisticsFixture f;
	f.Click({40, 550});
	EXPECT_EQ(f.backs, 1);
}

TEST(StatisticsBox, GraphicAndNumericWorkAsAPair)
{
	StatisticsFixture f;
	constexpr glm::ivec2 k_Graphic {300, 540};
	constexpr glm::ivec2 k_Numeric {500, 540};
	// Graphic starts ticked; a click on the ticked box keeps it ticked, a click on the other swaps them
	EXPECT_TRUE(f.box.IsGraphic());
	f.Click(k_Graphic);
	EXPECT_TRUE(f.box.IsGraphic());
	f.Click(k_Numeric);
	EXPECT_FALSE(f.box.IsGraphic());
	f.Click(k_Numeric);
	EXPECT_FALSE(f.box.IsGraphic());
	f.Click(k_Graphic);
	EXPECT_TRUE(f.box.IsGraphic());
}

TEST(StatisticsBoxLayout, AGraphsNameIsUnderItWithAShadowAndLightsUp)
{
	const auto places = statistics_box::CaptionPlacesOf({.min = {40, 100}, .max = {510, 200}});
	// The shadow one down and to the right, the name along the graph's bottom edge, a small text high
	EXPECT_EQ(places.shadow.min, glm::ivec2(41, 201));
	EXPECT_EQ(places.shadow.max, glm::ivec2(511, 221));
	EXPECT_EQ(places.text.min, glm::ivec2(40, 200));
	EXPECT_EQ(places.text.max, glm::ivec2(510, 220));
	EXPECT_EQ(statistics_box::CaptionColour(true), glm::vec4(0xC0 / 255.0f, 0x80 / 255.0f, 0x20 / 255.0f, 1.0f));
	EXPECT_EQ(statistics_box::CaptionColour(false), glm::vec4(1.0f));
}

TEST(StatisticsBoxLayout, ALineGraphWritesTheValueAtThePointer)
{
	using statistics_box::LineReadout;
	// Shares: a whole percentage, cut down
	EXPECT_EQ(LineReadout(true, 0.456f, {}), "45%");
	EXPECT_EQ(LineReadout(true, 1.0f, {}), "100%");
	// Values: two decimals up to a top of 10, whole numbers, cut down, above it
	EXPECT_EQ(LineReadout(false, 0.5f, {.lowest = 0.0f, .highest = 8.0f}), "4.00");
	EXPECT_EQ(LineReadout(false, 0.25f, {.lowest = 0.0f, .highest = 10.0f}), "2.50");
	EXPECT_EQ(LineReadout(false, 0.33f, {.lowest = 0.0f, .highest = 40.0f}), "13");
	EXPECT_EQ(LineReadout(false, 0.5f, {.lowest = 20.0f, .highest = 40.0f}), "30");
}

// The front end's boxes on the screen, as the game's setup screens place them: on 800 by 600 or more a pixel a unit,
// centred by whole pixels; on a smaller screen the lengths divided by the larger of 850 over the width and 650 over the
// height, centred, each point cut to a whole pixel towards zero
TEST(DialogPainter, ABoxIsPlacedOnTheScreenAsTheSetupScreensPlaceIt)
{
	using openblack::gui::DialogPainter;
	EXPECT_EQ(DialogPainter::PointOnScreen({800, 600}, {100.0f, 60.0f}), glm::vec2(100.0f, 60.0f));
	EXPECT_EQ(DialogPainter::PointOnScreen({1025, 768}, {100.0f, 60.0f}), glm::vec2(212.0f, 144.0f));
	// 640 by 480: 650 / 480 is larger than 850 / 640, so the space is 590.77 by 443.08, from (24.62, 18.46)
	EXPECT_FLOAT_EQ(DialogPainter::SmallScreenDivisor({640, 480}), 650.0f / 480.0f);
	EXPECT_EQ(DialogPainter::PointOnScreen({640, 480}, {0.0f, 0.0f}), glm::vec2(24.0f, 18.0f));
	EXPECT_EQ(DialogPainter::PointOnScreen({640, 480}, {100.0f, 60.0f}), glm::vec2(98.0f, 62.0f));
	EXPECT_EQ(DialogPainter::PointOnScreen({640, 480}, {800.0f, 600.0f}), glm::vec2(615.0f, 461.0f));
	// a tall screen: 650 / 500 = 1.3 is the larger
	EXPECT_FLOAT_EQ(DialogPainter::SmallScreenDivisor({700, 500}), 1.3f);
}

// The Mods tab's panel's text, from a mod as the list keeps it: its title, its description, and a line each for what it
// needs, what needs it, its online part (when given), its conflicts, why it cannot run and its cost, the empty ones
// left out; and the list's row of its name alone with its conflict's mark
TEST(ModsPage, ThePanelSaysWhatTheRowNoLongerDoes)
{
	using namespace openblack::gui::mods_page;
	const ModDetail mod {.name = u"Playa",
	                     .version = u"1.2",
	                     .author = u"Someone",
	                     .description = u"Shells and palms on the beaches",
	                     .needs = {u"Plantas", u"Sea"},
	                     .neededBy = {u"Coast"},
	                     .online = 1,
	                     .conflict = u"overrides x.png, also changed by Other; Other wins by load order",
	                     .broken = u"Sea, switched off",
	                     .cost = u"0.120 ms a turn, Lua 12.0 KiB"};
	const auto text = DetailOf(mod, "en");
	EXPECT_EQ(text.title, u"Playa");
	EXPECT_EQ(text.byline, u"1.2 (Someone)");
	EXPECT_EQ(text.description, u"Shells and palms on the beaches");
	EXPECT_EQ(text.needsLabel, u"Needs:");
	EXPECT_EQ(text.neededByLabel, u"Needed by:");
	EXPECT_EQ(text.needs, (std::vector<std::u16string> {u"Plantas", u"Sea"}));
	EXPECT_EQ(text.neededBy, (std::vector<std::u16string> {u"Coast"}));
	EXPECT_EQ(text.lines,
	          (std::vector<std::u16string> {u"Conflicts: overrides x.png, also changed by Other; Other wins by load order",
	                                        u"Cannot run: Sea, switched off", u"Cost: 0.120 ms a turn, Lua 12.0 KiB"}));
	// a mod with nothing besides: no lines; its online part a line only when its mod.txt gives it
	EXPECT_TRUE(DetailOf({.name = u"Grass", .online = 2}, "en").lines.empty());
	EXPECT_EQ(DetailOf({.name = u"Grass", .online = 2, .onlineGiven = true}, "en").lines,
	          (std::vector<std::u16string> {u"Online: not in online games"}));
	EXPECT_EQ(DetailOf({.name = u"Grass", .online = 1, .onlineGiven = true}, "en").lines,
	          (std::vector<std::u16string> {u"Online: this computer only (presentation)"}));
	EXPECT_EQ(DetailOf({.name = u"Grass", .onlineGiven = true}, "es").lines,
	          (std::vector<std::u16string> {u"En l\u00ednea: todos los jugadores lo necesitan"}));
	EXPECT_EQ(DetailOf({.name = u"Grass", .version = u"2"}, "en").byline, u"2");
	EXPECT_EQ(DetailOf({.name = u"Grass", .author = u"Me"}, "en").byline, u"(Me)");
	// the rows: the name, and the conflict's mark
	EXPECT_EQ(ListRowOf(u"World", false, "en"), u"World");
	EXPECT_EQ(ListRowOf(u"World", true, "en"), u"World (!)");
}

// The panel, top to bottom: the title, the byline, the picture centred, the rows of icons, the lines, the description,
// all above the Settings button
TEST(ModsPage, ThePanelStandsTopToBottomAboveItsSettingsButton)
{
	using namespace openblack::gui::mods_page;
	const auto& layout = k_TabLayout;
	const auto plan = PlanPanel(6, 1, 3);
	EXPECT_GT(plan.bylineTop, layout.titleTop);
	EXPECT_EQ(plan.pictureLeft - layout.panelLeft, layout.panelRight - (plan.pictureLeft + layout.pictureSide));
	EXPECT_GT(plan.pictureTop, plan.bylineTop);
	// six icons: a row of as many as fit right of the label, the rest on the next
	ASSERT_EQ(plan.needs.size(), 6u);
	ASSERT_TRUE(plan.needsTop.has_value());
	EXPECT_GE(*plan.needsTop, plan.pictureTop + layout.pictureSide);
	EXPECT_EQ(plan.needs[0], glm::ivec2(layout.panelLeft + layout.iconLabelWidth, *plan.needsTop));
	EXPECT_LE(plan.needs[3].x + layout.iconSide, layout.panelRight);
	EXPECT_EQ(plan.needs[4], glm::ivec2(plan.needs[0].x, plan.needs[0].y + layout.iconSpacing));
	ASSERT_EQ(plan.neededBy.size(), 1u);
	EXPECT_EQ(*plan.neededByTop, plan.needs[4].y + layout.iconSpacing);
	ASSERT_EQ(plan.lineTops.size(), 3u);
	EXPECT_EQ(plan.lineTops[0], *plan.neededByTop + layout.iconSpacing);
	EXPECT_GT(plan.descriptionTop, plan.lineTops[2]);
	EXPECT_LE(plan.descriptionTop + (static_cast<int>(plan.descriptionRows) * layout.lineSpacing), layout.settingsTop);
	// with nothing to show, the description has the most rows; empty rows are not planned
	const auto bare = PlanPanel(0, 0, 0);
	EXPECT_FALSE(bare.needsTop.has_value());
	EXPECT_GT(bare.descriptionRows, plan.descriptionRows);
	EXPECT_GE(bare.descriptionRows, 8u);
	// a description of 20 rows shown 8 at a time stops at 12
	EXPECT_EQ(ClampDescription(-3, 20, 8), 0u);
	EXPECT_EQ(ClampDescription(50, 20, 8), 12u);
	EXPECT_EQ(ClampDescription(5, 4, 8), 0u);
}
