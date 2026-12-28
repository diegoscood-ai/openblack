/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "Gui/ModsPage.h"
#include "Gui/ObjectPanel.h"

using namespace openblack::gui::mods_page;

TEST(ModsPage, ARequirementNamesItsModBeforeItsBounds)
{
	EXPECT_EQ(RequiredId("grass"), "grass");
	EXPECT_EQ(RequiredId("grass >= 1.0"), "grass");
	EXPECT_EQ(RequiredId("  render_plus>=1.2 <2"), "render_plus");
	EXPECT_EQ(RequiredId("a=1"), "a");
	EXPECT_EQ(RequiredId(""), "");
}

TEST(ModsPage, AModIsKeptFromRunningByAModItRequiresThatIsOffOrKept)
{
	const std::vector<std::vector<size_t>> required = {{}, {0}, {1}, {0, 4}, {}};
	// everything on: none kept
	EXPECT_EQ(BlockedBy(required, {true, true, true, true, true}), (std::vector<std::optional<size_t>> {{}, {}, {}, {}, {}}));
	// 0 off: 1 by 0, 2 by 1 (on, kept itself), 3 by 0, the first of its two
	EXPECT_EQ(BlockedBy(required, {false, true, true, true, true}), (std::vector<std::optional<size_t>> {{}, 0, 1, 0, {}}));
	// only 4 off: 3 by 4
	EXPECT_EQ(BlockedBy(required, {true, true, true, true, false}), (std::vector<std::optional<size_t>> {{}, {}, {}, 4, {}}));
	// a cycle with every mod on keeps none
	EXPECT_EQ(BlockedBy({{1}, {0}}, {true, true}), (std::vector<std::optional<size_t>> {{}, {}}));
}

TEST(ModsPage, AStopsRowIsRedAndARestartsYellowWithABandBehindThem)
{
	const auto stop = RowColoursOf(openblack::mod_log::Status::Error);
	const auto restart = RowColoursOf(openblack::mod_log::Status::Restart);
	ASSERT_TRUE(stop.text.has_value() && stop.band.has_value());
	ASSERT_TRUE(restart.text.has_value() && restart.band.has_value());
	EXPECT_GT(stop.band->r, stop.band->g);       // red
	EXPECT_GT(restart.band->g, restart.band->b); // yellow
	EXPECT_LT(stop.band->a, 0.5f);               // soft, so the name stays readable
	EXPECT_EQ(RowColoursOf(openblack::mod_log::Status::Ok), RowColours {});
	EXPECT_EQ(RowColoursOf(openblack::mod_log::Status::Off), RowColours {});
}

TEST(ModsPage, AModWithNoPreviewHasTheLibrarysBook)
{
	constexpr uint32_t k_Side = 100;
	const auto pixels = DefaultPreview(k_Side);
	ASSERT_EQ(pixels.size(), size_t {k_Side} * k_Side * 4);
	const auto at = [&pixels](uint32_t x, uint32_t y) {
		const size_t i = (size_t {y} * k_Side + x) * 4;
		return std::vector<uint8_t> {pixels[i], pixels[i + 1], pixels[i + 2], pixels[i + 3]};
	};
	EXPECT_EQ(at(0, 0), (std::vector<uint8_t> {150, 150, 158, 255}));   // the frame
	EXPECT_EQ(at(10, 10), (std::vector<uint8_t> {40, 44, 60, 255}));    // the ground
	EXPECT_EQ(at(50, 50), (std::vector<uint8_t> {110, 80, 50, 255}));   // the spine
	EXPECT_EQ(at(30, 30), (std::vector<uint8_t> {222, 205, 160, 255})); // a page
	EXPECT_EQ(at(30, 34), (std::vector<uint8_t> {150, 130, 95, 255}));  // a line of writing
	EXPECT_EQ(at(47, 34), (std::vector<uint8_t> {222, 205, 160, 255})); // the margin by the spine
}

TEST(ModsPage, AModsSettingsAreGroupedIntoTheOnesAloneAndItsLists)
{
	const std::vector<std::string> names = {"distance",      "kinds.grass.on",    "kinds.grass.density",
	                                        "kinds.fern.on", "colours.red.shade", "kinds.fern.density",
	                                        "herds"};
	const auto plan = PlanSettings(names);
	EXPECT_EQ(plan.alone, (std::vector<size_t> {0, 6}));
	ASSERT_EQ(plan.lists.size(), 2u);
	EXPECT_EQ(plan.lists[0].name, "kinds");
	EXPECT_EQ(plan.lists[0].items, (std::vector<std::string> {"grass", "fern"}));
	EXPECT_EQ(plan.lists[0].fields, (std::vector<std::vector<size_t>> {{1, 2}, {3, 5}}));
	EXPECT_EQ(plan.lists[1].name, "colours");
	EXPECT_EQ(plan.lists[1].fields, (std::vector<std::vector<size_t>> {{4}}));
	EXPECT_EQ(SetRows(0), 1u);
	EXPECT_EQ(SetRows(4), 1u);
	EXPECT_EQ(SetRows(5), 2u);
}

TEST(ModsPage, TwentyModsScrollEightAtATime)
{
	// eight rows shown of twenty: from 0 to the last start, 12
	EXPECT_EQ(ShownRows(20, 8, 0), (RowRange {.first = 0, .end = 8}));
	EXPECT_EQ(ShownRows(20, 8, 12), (RowRange {.first = 12, .end = 20}));
	EXPECT_EQ(ShownRows(20, 8, 15), (RowRange {.first = 12, .end = 20}));
	EXPECT_EQ(ShownRows(20, 8, -3), (RowRange {.first = 0, .end = 8}));
	EXPECT_EQ(ShownRows(6, 8, 4), (RowRange {.first = 0, .end = 6}));
	EXPECT_EQ(ClampScroll(5, 6, 8), 0u);
	EXPECT_EQ(ClampScroll(100, 20, 8), 12u);
}

TEST(ModsPage, ARowsSignSaysWhyAModCannotRunOrWaitsForARestart)
{
	using openblack::mod_log::Status;
	const auto none = std::optional<std::u16string_view> {};
	// switched on and running, nothing said: all well; off and not running: no sign
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"", u"", false, "en"), (RowStatus {.status = Status::Ok}));
	EXPECT_EQ(RowStatusOf(false, false, none, u"", u"", u"", false, "en"), RowStatus {});
	// a mod it needs off: missing, by its name, whatever else it is
	EXPECT_EQ(RowStatusOf(true, true, u"Grass", u"", u"", u"", false, "en"),
	          (RowStatus {.status = Status::Error, .reason = u"Missing: Grass"}));
	EXPECT_EQ(RowStatusOf(true, false, u"Hierba", u"", u"", u"", false, "es"),
	          (RowStatus {.status = Status::Error, .reason = u"Falta: Hierba"}));
	// refused by the load order: why
	EXPECT_EQ(RowStatusOf(true, false, none, u"its version is too old", u"", u"", false, "en"),
	          (RowStatus {.status = Status::Error, .reason = u"its version is too old"}));
	// switched since the start: a restart applies it
	EXPECT_EQ(RowStatusOf(true, false, none, u"", u"", u"", false, "en"),
	          (RowStatus {.status = Status::Restart, .reason = u"Restart to apply (switched on)"}));
	EXPECT_EQ(RowStatusOf(false, true, none, u"", u"", u"", false, "en"),
	          (RowStatus {.status = Status::Restart, .reason = u"Restart to apply (switched off)"}));
	// one of its hooks stopped alone: a warning, its line; an error said wins
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"", u"plants: warning: its turn hook 1 is stopped for the rest of the game",
	                      false, "en"),
	          (RowStatus {.status = Status::Warning,
	                      .reason = u"plants: warning: its turn hook 1 is stopped for the rest of the game"}));
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"plants: attempt to index nil", u"plants: warning: x", false, "en").status,
	          Status::Error);
	// it said an error since the start: that error; once switched off, a restart, not the error
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"plants: attempt to index nil", u"", false, "en"),
	          (RowStatus {.status = Status::Error, .reason = u"plants: attempt to index nil"}));
	EXPECT_EQ(RowStatusOf(false, true, none, u"", u"plants: attempt to index nil", u"", false, "en").status, Status::Restart);
	// a play setting changed: it applies from the next land, a warning; an error still wins
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"", u"", true, "en"),
	          (RowStatus {.status = Status::Restart, .reason = u"Applies from the next land"}));
	EXPECT_EQ(RowStatusOf(true, true, none, u"", u"bad", u"", true, "en").status, Status::Error);
}

TEST(ModsPage, TheDebugPanelGroupsEachModsErrorsAndWarningsUnderItsName)
{
	using openblack::mod_log::Severity;
	using openblack::mod_log::Status;
	const std::vector<DebugGroup> groups = {
	    {.name = u"Grass",
	     .status = {.status = Status::Ok},
	     .lines = {{.severity = Severity::Info, .text = "loaded"}, {.severity = Severity::Warning, .text = "left out: a.png"}}},
	    {.name = u"Quiet", .status = {.status = Status::Ok}, .lines = {{.severity = Severity::Info, .text = "loaded"}}},
	    {.name = u"Beach",
	     .status = {.status = Status::Error, .reason = u"beach: attempt to call nil"},
	     .lines = {{.severity = Severity::Error, .text = "beach: attempt to call nil"}}},
	    {.name = u"Bees", .status = {.status = Status::Restart, .reason = u"Restart to apply (switched on)"}},
	};
	const auto entries = DebugEntriesOf(groups);
	// the quiet mod is left out; the error its status gives is said once; a restart is a warning
	EXPECT_EQ(entries, (std::vector<DebugEntry> {
	                       {.text = u"Grass", .heading = true, .group = 0},
	                       {.text = u"WARNING  left out: a.png", .severity = Severity::Warning, .group = 0},
	                       {.text = u"Beach", .heading = true, .group = 2},
	                       {.text = u"ERROR  beach: attempt to call nil", .severity = Severity::Error, .group = 2},
	                       {.text = u"Bees", .heading = true, .group = 3},
	                       {.text = u"WARNING  Restart to apply (switched on)", .severity = Severity::Warning, .group = 3},
	                   }));
	EXPECT_TRUE(DebugEntriesOf(std::span(groups).subspan(1, 1)).empty());
}

TEST(ModsPage, TheItemPickerStepsRoundTheListAndNamesTheItemsPlace)
{
	EXPECT_EQ(StepItem(0, 42, 1), 1u);
	EXPECT_EQ(StepItem(41, 42, 1), 0u);
	EXPECT_EQ(StepItem(0, 42, -1), 41u);
	EXPECT_EQ(StepItem(2, 3, -5), 0u);
	EXPECT_EQ(StepItem(5, 3, 0), 2u);
	EXPECT_EQ(StepItem(0, 0, 1), 0u);
	EXPECT_EQ(PickerLabel(u"Grass 1", 2, 42), u"Grass 1  3 / 42");
}

TEST(ModsPage, ASetTakesFewerColumnsWhenItsLabelsWouldMeet)
{
	// each column a box, its name beside it and a gap: beside the preview, 480 wide (x 70 to 550), three for names up
	// to 125 wide, two for longer ones, one for a name wider than half; never none
	EXPECT_EQ(SetColumnsFor(480, 116), 3u);
	EXPECT_EQ(SetColumnsFor(480, 125), 3u);
	EXPECT_EQ(SetColumnsFor(480, 126), 2u);
	EXPECT_EQ(SetColumnsFor(480, 300), 1u);
	EXPECT_EQ(SetColumnsFor(480, 1000), 1u);
	// the page's own width, 720: at most four
	EXPECT_EQ(SetColumnsFor(720, 80), 4u);
	EXPECT_EQ(SetRows(5, 2), 3u);
	EXPECT_EQ(SetRows(5, 1), 5u);
	EXPECT_EQ(SetRows(0, 1), 1u);
	// the set's label row, then a row of boxes 32 apart
	EXPECT_EQ(SetHeight(5, 2), 40 + (3 * 32));
	EXPECT_EQ(PlaceSet(5, 2, 70, 550, 200), (std::vector<BoxPlace> {{.left = 70, .top = 240},
	                                                                {.left = 310, .top = 240},
	                                                                {.left = 70, .top = 272},
	                                                                {.left = 310, .top = 272},
	                                                                {.left = 70, .top = 304}}));
}

TEST(ModsPage, ThePagesOwnWordsAreInTheGamesLanguage)
{
	EXPECT_EQ(WordsOf(Words::Settings, "en"), u"Settings");
	EXPECT_EQ(WordsOf(Words::Settings, "es"), u"Ajustes");
	// any other language is English
	EXPECT_EQ(WordsOf(Words::Settings, "fr"), u"Settings");
	EXPECT_EQ(TitleOf("es"), u"Mods");
	EXPECT_EQ(TitleOf("en"), u"Mods");
	// the cost as a word in normal mode
	EXPECT_EQ(CostWordOf(0.0, "en"), u"Light");
	EXPECT_EQ(CostWordOf(0.5, "es"), u"Medio");
	EXPECT_EQ(CostWordOf(1.0, "en"), u"Heavy");
	// the panel's line: the word alone in normal mode, the word and the figures in the same language in debug mode
	EXPECT_EQ(CostTextOf(0.0, 100.6, std::nullopt, false, "es"), u"Ligero");
	EXPECT_EQ(CostTextOf(0.0, 100.6, 1.5, true, "es"), u"Ligero: 0.000 ms por turno, Lua 100.6 KiB; 1.5 MB");
	EXPECT_EQ(CostTextOf(2.5, std::nullopt, std::nullopt, true, "en"), u"Heavy: 2.500 ms a turn");
	EXPECT_EQ(CostTextOf(std::nullopt, std::nullopt, 1.5, true, "en"), u"1.5 MB");
	EXPECT_EQ(CostTextOf(std::nullopt, std::nullopt, 1.5, false, "en"), u"");
	for (size_t i = 0; i < static_cast<size_t>(Words::_count); ++i)
	{
		EXPECT_FALSE(WordsOf(static_cast<Words>(i), "es").empty()) << i;
		EXPECT_FALSE(WordsOf(static_cast<Words>(i), "en").empty()) << i;
	}
}

TEST(ModsPage, AConflictMarkNamesTheOthersAndTheWinner)
{
	const std::vector<std::u16string> others = {u"Rounded models", u"Big trees"};
	EXPECT_EQ(ConflictLineOf(u"Data/AllMeshes.g3d", others, u"Big trees", 0, "en"),
	          u"overrides Data/AllMeshes.g3d, also changed by Rounded models, Big trees; Big trees wins by load order");
	const std::vector<std::u16string> one = {u"A"};
	EXPECT_EQ(ConflictLineOf(u"x", one, u"A", 2, "en"), u"overrides x, also changed by A; A wins by load order (+2 more)");
	EXPECT_EQ(
	    ConflictLineOf(u"x", others, u"Big trees", 1, "es"),
	    u"cambia x, que tambi\u00e9n cambia Rounded models, Big trees; Big trees gana por el orden de carga (+1 m\u00e1s)");
}

TEST(ModsPage, AModsSettingsGoInPagesAListOnAPageOfItsOwn)
{
	// a plant mod's shape, in rows: 24 settings alone (four groups of six) and a list of five fields, one of them a
	// set three rows high: its picker and 7 field rows
	SettingsPlan plants;
	for (size_t i = 0; i < 24; ++i)
	{
		plants.alone.push_back(i);
	}
	plants.lists.push_back({.name = "kinds", .items = {"grass_1"}, .fields = {{24, 25, 26, 27, 28}}});
	std::vector<int> heights(29, 1);
	heights[28] = 3;
	const auto pages = PagesOf(plants, heights, 1, 8);
	ASSERT_EQ(pages.size(), 4u);
	EXPECT_EQ(pages[0].alone, (std::vector<size_t> {0, 1, 2, 3, 4, 5, 6, 7}));
	EXPECT_EQ(pages[2].alone.back(), 23u);
	EXPECT_TRUE(pages[2].lists.empty());
	EXPECT_EQ(pages[3], (SettingsPage {.alone = {}, .lists = {0}, .fields = {{.first = 0, .end = 5}}}));
	// fewer than a page: one page; with a list, the list on the next
	SettingsPlan few;
	few.alone = {0, 1, 2};
	const std::vector<int> ones(3, 1);
	EXPECT_EQ(PagesOf(few, ones, 1, 8), (std::vector<SettingsPage> {{.alone = {0, 1, 2}}}));
	few.lists.push_back({.name = "colours"});
	EXPECT_EQ(PagesOf(few, ones, 1, 8),
	          (std::vector<SettingsPage> {{.alone = {0, 1, 2}}, {.lists = {0}, .fields = {{.first = 0, .end = 0}}}}));
	// a list alone starts the first page; a set taller than the room left goes on the next page
	SettingsPlan listOnly;
	listOnly.lists.push_back({.name = "kinds"});
	EXPECT_EQ(PagesOf(listOnly, {}, 1, 8), (std::vector<SettingsPage> {{.lists = {0}, .fields = {{.first = 0, .end = 0}}}}));
	SettingsPlan sets;
	sets.alone = {0, 1};
	const std::vector<int> tall = {6, 3};
	EXPECT_EQ(PagesOf(sets, tall, 1, 8), (std::vector<SettingsPage> {{.alone = {0}}, {.alone = {1}}}));
	EXPECT_EQ(PagesOf({}, {}, 1, 8).size(), 1u);
}

TEST(ModsPage, ASectionsHeadingKeepsItsFirstSettingAndComesAgainOverTheRestOnTheNextPage)
{
	// in rows: a heading and five settings, a heading and four more; eight rows a page
	SettingsPlan plan;
	plan.alone = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
	const std::vector<int> heights(11, 1);
	std::vector<bool> headings(11, false);
	headings[0] = true;
	headings[6] = true;
	EXPECT_EQ(PagesOf(plan, heights, 1, 8, headings),
	          (std::vector<SettingsPage> {{.alone = {0, 1, 2, 3, 4, 5, 6, 7}}, {.alone = {6, 8, 9, 10}}}));
	// a heading that would end a page goes on to the next with the setting under it
	SettingsPlan late;
	late.alone = {0, 1, 2, 3, 4, 5, 6, 7, 8};
	std::vector<bool> lateHeadings(9, false);
	lateHeadings[7] = true;
	EXPECT_EQ(PagesOf(late, std::vector<int>(9, 1), 1, 8, lateHeadings),
	          (std::vector<SettingsPage> {{.alone = {0, 1, 2, 3, 4, 5, 6}}, {.alone = {7, 8}}}));
	// without headings, as before
	EXPECT_EQ(PagesOf(late, std::vector<int>(9, 1), 1, 8),
	          (std::vector<SettingsPage> {{.alone = {0, 1, 2, 3, 4, 5, 6, 7}}, {.alone = {8}}}));
	// a list's own heading over its picker
	SettingsPlan listed;
	listed.lists.push_back({.name = "kinds", .items = {"grass"}, .fields = {{0, 1}}});
	const std::vector<int> two = {1, 1};
	const auto pages = PagesOf(listed, two, 1, 8, {}, 1);
	ASSERT_EQ(pages.size(), 1u);
	const auto layout = LayOut(listed, pages[0], two, 1, 100, 1);
	EXPECT_EQ(layout.listHeadingTops, (std::vector<std::pair<size_t, int>> {{0, 100}}));
	EXPECT_EQ(layout.pickerTops, (std::vector<std::pair<size_t, int>> {{0, 101}}));
	EXPECT_EQ(layout.settingTops, (std::vector<std::pair<size_t, int>> {{0, 102}, {1, 103}}));
}

TEST(ModsPage, AListsFieldsPastThePagesEndGoOnToTheNextUnderItsPickerAgain)
{
	// two items of three fields; each field as tall as its tallest item's: 1, 5 and 4
	SettingsPlan plan;
	plan.lists.push_back({.name = "kinds", .items = {"grass", "fern"}, .fields = {{0, 1, 2}, {3, 4, 5}}});
	const std::vector<int> heights = {1, 5, 3, 1, 2, 4};
	EXPECT_EQ(FieldHeight(plan.lists[0], 1, heights), 5);
	EXPECT_EQ(FieldHeight(plan.lists[0], 2, heights), 4);
	const auto pages = PagesOf(plan, heights, 1, 8);
	EXPECT_EQ(pages, (std::vector<SettingsPage> {{.lists = {0}, .fields = {{.first = 0, .end = 2}}},
	                                             {.lists = {0}, .fields = {{.first = 2, .end = 3}}}}));
	// the second page: the picker again at the top, then both items' third field in one row
	const auto layout = LayOut(plan, pages[1], heights, 1, 100);
	EXPECT_EQ(layout.pickerTops, (std::vector<std::pair<size_t, int>> {{0, 100}}));
	EXPECT_EQ(layout.settingTops, (std::vector<std::pair<size_t, int>> {{2, 101}, {5, 101}}));
	EXPECT_EQ(layout.bottom, 105);
	// a field taller than a page has one to itself, under the picker
	const std::vector<int> huge = {1, 20, 1, 1, 1, 1};
	EXPECT_EQ(PagesOf(plan, huge, 1, 8), (std::vector<SettingsPage> {{.lists = {0}, .fields = {{.first = 0, .end = 1}}},
	                                                                 {.lists = {0}, .fields = {{.first = 1, .end = 2}}},
	                                                                 {.lists = {0}, .fields = {{.first = 2, .end = 3}}}}));
}

TEST(ModsPage, BesideThePreviewEveryColumnEndsBeforeItsBoxWithRoomForAValue)
{
	// without the preview: the page's columns as before
	const auto wide = ColumnsOf(false);
	EXPECT_EQ(wide.controlLeft, 420);
	EXPECT_EQ(wide.controlRight, 700);
	EXPECT_EQ(wide.valueLeft, 710);
	EXPECT_EQ(wide.valueRight, 790);
	const auto narrow = ColumnsOf(true);
	EXPECT_LT(narrow.labelRight, narrow.controlLeft);
	EXPECT_LT(narrow.controlLeft, narrow.controlRight);
	EXPECT_LT(narrow.controlRight, narrow.valueLeft);
	EXPECT_GE(narrow.valueRight - narrow.valueLeft, k_ValueWidth);
	EXPECT_LT(narrow.valueRight, k_PreviewBoxLeft);
}

// An item with no text of its own is shown by its name, its words apart and its first letter a capital
TEST(ModsPage, AnItemWithNoTextIsShownByItsNameMadeReadable)
{
	EXPECT_EQ(ReadableName("meadow_grass_1"), "Meadow grass 1");
	EXPECT_EQ(ReadableName("forest_tropical_plant_2"), "Forest tropical plant 2");
	EXPECT_EQ(ReadableName("fern"), "Fern");
	EXPECT_EQ(ReadableName("2_ferns"), "2 ferns");
	EXPECT_EQ(ReadableName(""), "");
}

// the object panel: ungrouped objects first, then each group's header and its objects, a folded group's hidden; a
// search shows only what it matches, under its headers, folded or not
TEST(ObjectPanel, ItsRowsAreGroupedFoldedAndSearched)
{
	using namespace openblack::gui::object_panel;
	using R = Row;
	const std::vector<Item> items = {
	    {u"Meadow grass", u"Grass"}, {u"Daisy", u"Flowers"}, {u"Rock", u""}, {u"Tall grass", u"Grass"}, {u"Poppy", u"Flowers"}};
	EXPECT_EQ(GroupsOf(items), (std::vector<std::u16string> {u"Grass", u"Flowers"}));
	EXPECT_EQ(RowsOf(items, {}, u""),
	          (std::vector<Row> {R {.index = 2}, R {.header = true, .index = 0}, R {.index = 0}, R {.index = 3},
	                             R {.header = true, .index = 1}, R {.index = 1}, R {.index = 4}}));
	const std::vector<bool> grassFolded = {true, false};
	EXPECT_EQ(RowsOf(items, grassFolded, u""),
	          (std::vector<Row> {R {.index = 2}, R {.header = true, .index = 0}, R {.header = true, .index = 1}, R {.index = 1},
	                             R {.index = 4}}));
	// "GRASS" finds both grasses, the folded group shown open; the flowers have none and are left out
	EXPECT_EQ(RowsOf(items, grassFolded, u"GRASS"),
	          (std::vector<Row> {R {.header = true, .index = 0}, R {.index = 0}, R {.index = 3}}));
	EXPECT_TRUE(RowsOf(items, {}, u"cactus").empty());
	EXPECT_TRUE(Matches(u"\u00c1rbol", u"\u00e1rb"));
	EXPECT_FALSE(Matches(u"Rock", u"Rocks"));
}

TEST(ObjectPanel, AGroupsSwitchIsOnOffOrMixed)
{
	using namespace openblack::gui::object_panel;
	EXPECT_EQ(GroupSwitchOf(std::vector<bool> {true, true}), GroupSwitch::On);
	EXPECT_EQ(GroupSwitchOf(std::vector<bool> {false, false}), GroupSwitch::Off);
	EXPECT_EQ(GroupSwitchOf(std::vector<bool> {true, false}), GroupSwitch::Mixed);
	EXPECT_EQ(GroupSwitchOf(std::vector<bool> {}), GroupSwitch::Off);
}

// the rows placed from the first scrolled to while they fit, a header 30 high and an object 70; the last first row
// shows the end whole
TEST(ObjectPanel, ItsRowsArePlacedWhileTheyFit)
{
	using namespace openblack::gui::object_panel;
	using R = Row;
	const std::vector<Row> rows = {R {.header = true}, R {}, R {}, R {.header = true}, R {}};
	// the second header ends at 300, the bottom, so it shows; its object does not fit
	EXPECT_EQ(
	    Place(rows, 0, 100, 300),
	    (std::vector<Placed> {{.row = 0, .top = 100}, {.row = 1, .top = 130}, {.row = 2, .top = 200}, {.row = 3, .top = 270}}));
	EXPECT_EQ(Place(rows, 3, 100, 300), (std::vector<Placed> {{.row = 3, .top = 100}, {.row = 4, .top = 130}}));
	EXPECT_TRUE(Place(rows, 9, 100, 300).empty());
	// 200 of room: the last object (70), its header (30) and an object (70) fit, not the next object
	EXPECT_EQ(LastFirst(rows, 100, 300), 2u);
	EXPECT_EQ(LastFirst(rows, 0, 1000), 0u);
}

// a GIF plays its frames by their delays, round again; a frame is cut out of the atlas by its place
TEST(ObjectPanel, AnAnimationsFrameFollowsItsDelaysAndIsCutFromItsAtlas)
{
	using namespace openblack::gui::object_panel;
	const std::vector<uint32_t> delays = {50, 0, 200};
	EXPECT_EQ(FrameAt(delays, 0), 0u);
	EXPECT_EQ(FrameAt(delays, 49), 0u);
	EXPECT_EQ(FrameAt(delays, 50), 1u);
	EXPECT_EQ(FrameAt(delays, 149), 1u);
	EXPECT_EQ(FrameAt(delays, 150), 2u);
	EXPECT_EQ(FrameAt(delays, 350), 0u);
	EXPECT_EQ(FrameAt({}, 99), 0u);
	// an atlas of 2 by 2 frames of 1 by 1 pixel: each pixel's red its index
	const std::vector<uint8_t> atlas = {0, 0, 0, 255, 1, 0, 0, 255, 2, 0, 0, 255, 3, 0, 0, 255};
	EXPECT_EQ(CropFrame(atlas, 2, 1, 1, 2, 3), (std::vector<uint8_t> {3, 0, 0, 255}));
	EXPECT_EQ(CropFrame(atlas, 2, 1, 1, 2, 1), (std::vector<uint8_t> {1, 0, 0, 255}));
	EXPECT_TRUE(CropFrame(atlas, 2, 1, 1, 2, 4).empty());
}

// The loader's reasons a mod is refused (ModRefusal), in the page's own words, its ids, ranges, versions and file put in
TEST(ModsPage, TheLoadersReasonsAreInTheGamesLanguage)
{
	const auto both = [](const ModRefusal& refusal, std::u16string_view english, std::u16string_view spanish) {
		EXPECT_EQ(RefusalReasonOf(refusal, "en"), english);
		EXPECT_EQ(RefusalReasonOf(refusal, "es"), spanish);
	};
	both({.kind = ModRefusalKind::NotSwitchedOn, .id = "habitat"}, u"Needs habitat, which is not switched on",
	     u"Necesita habitat, que no est\u00e1 activado");
	both({.kind = ModRefusalKind::RequirementRefused, .id = "habitat"}, u"Needs habitat, which cannot run",
	     u"Necesita habitat, que no puede funcionar");
	both({.kind = ModRefusalKind::OutOfRange, .id = "grass", .range = ">= 1.0 < 2", .version = "2.1"},
	     u"Needs grass >= 1.0 < 2, but grass is version 2.1", u"Necesita grass >= 1.0 < 2, pero grass es la versi\u00f3n 2.1");
	both({.kind = ModRefusalKind::NoVersion, .id = "grass", .range = ">= 1.0"}, u"Needs grass >= 1.0, but grass has no version",
	     u"Necesita grass >= 1.0, pero grass no tiene versi\u00f3n");
	both({.kind = ModRefusalKind::Cycle, .detail = "soft_a, soft_b"}, u"In a loop of requires and load order: soft_a, soft_b",
	     u"En un bucle de requisitos y orden de carga: soft_a, soft_b");
	both({.kind = ModRefusalKind::BadEntry, .detail = "Grass!"},
	     u"Its requires entry \"Grass!\" is not a mod id with an optional version range (such as \"grass >= 1.0\")",
	     u"Su requisito \"Grass!\" no es un id de mod con un rango de versiones opcional (como \"grass >= 1.0\")");
	both({.kind = ModRefusalKind::Unreadable, .detail = "line 3"}, u"Its mod.txt does not read: line 3",
	     u"Su mod.txt no se puede leer: line 3");
	both({.kind = ModRefusalKind::ApiLevel, .range = "1", .version = "2"}, u"Written for API level 2; the game's is 1",
	     u"Escrito para el nivel de API 2; el del juego es el 1");
	both({.kind = ModRefusalKind::ClientChangesPlay},
	     u"Says online: client, but changes play (affects: play, or no affects line)",
	     u"Dice online: client, pero cambia la partida (affects: play, o sin l\u00ednea affects)");
	both({.kind = ModRefusalKind::ClientReplaces, .detail = "Data/x.txt"},
	     u"Says online: client, but replaces Data/x.txt, which can change play (only pictures and sounds can be client)",
	     u"Dice online: client, pero reemplaza Data/x.txt, que puede cambiar la partida (solo im\u00e1genes y sonidos "
	     u"pueden ser client)");
	// not refused: nothing to say; a word that is not ASCII is kept
	both({}, u"", u"");
	both({.kind = ModRefusalKind::NotSwitchedOn,
	      .id = "h\xc3\xa1"
	            "bitat"},
	     u"Needs h\u00e1bitat, which is not switched on", u"Necesita h\u00e1bitat, que no est\u00e1 activado");
}

TEST(ModsPage, EveryWordOfThePageHasItsEnglishAndSpanish)
{
	for (size_t i = 0; i < static_cast<size_t>(Words::_count); ++i)
	{
		const auto words = static_cast<Words>(i);
		EXPECT_FALSE(WordsOf(words, "en").empty()) << "English word " << i;
		EXPECT_FALSE(WordsOf(words, "es").empty()) << "Spanish word " << i;
	}
}

namespace
{
/// Whether a text the player reads in normal mode carries a figure or a word only debug mode shows
bool HasDebugText(std::u16string_view text)
{
	const bool digit = std::ranges::any_of(text, [](char16_t c) { return c >= u'0' && c <= u'9'; });
	const auto has = [text](std::u16string_view word) { return text.find(word) != std::u16string_view::npos; };
	return digit || has(u"ms ") || has(u"KiB") || has(u" MB") || has(u"ERROR") || has(u"WARNING");
}
} // namespace

TEST(ModsPage, NormalModeShowsNoDebugTextOrFigures)
{
	for (const std::string_view language : {"en", "es"})
	{
		// the cost: the word alone, for every band and with every figure known
		for (const double ms : {0.0, 0.5, 3.0})
		{
			const auto cost = CostTextOf(ms, 100.6, 1.5, false, language);
			EXPECT_FALSE(cost.empty()) << language << " " << ms;
			EXPECT_FALSE(HasDebugText(cost)) << language << " " << ms;
		}
		EXPECT_TRUE(HasDebugText(CostTextOf(0.5, 100.6, 1.5, true, language))) << language; // the test sees debug text
		// the title
		EXPECT_FALSE(HasDebugText(TitleOf(language))) << language;
		// a panel as normal mode fills it: its cost line is the word, its other lines the mod's own words
		const ModDetail mod {.name = u"Grass",
		                     .version = u"",
		                     .author = u"openblack",
		                     .description = u"Grass on the land",
		                     .needs = {u"Serapeum Library"},
		                     .online = 1,
		                     .onlineGiven = true,
		                     .cost = CostTextOf(0.05, 100.6, 1.5, false, language)};
		const auto detail = DetailOf(mod, language);
		for (const auto& line : detail.lines)
		{
			EXPECT_FALSE(HasDebugText(line)) << language;
		}
		// the rows' reasons in normal mode: a stop, a restart, the next land
		for (const auto& status : {RowStatusOf(true, true, std::u16string_view(u"Grass"), u"", u"", u"", false, language),
		                           RowStatusOf(true, false, std::nullopt, u"", u"", u"", false, language),
		                           RowStatusOf(true, true, std::nullopt, u"", u"", u"", true, language)})
		{
			EXPECT_FALSE(status.reason.empty()) << language;
			EXPECT_FALSE(HasDebugText(status.reason)) << language;
		}
	}
}

TEST(ModsPage, TheDebugButtonShowsAlwaysInDebugModeAndInNormalModeOnlyOnAStopOrAWarning)
{
	using openblack::mod_log::Status;
	const auto rows = [](std::initializer_list<Status> statuses) {
		std::vector<RowStatus> out;
		for (const auto status : statuses)
		{
			out.push_back({.status = status});
		}
		return out;
	};
	const auto none = rows({});
	const auto ok = rows({Status::Ok, Status::Off});
	const auto warning = rows({Status::Ok, Status::Restart});
	const auto stop = rows({Status::Off, Status::Error});
	// debug mode: always, with no mods too
	EXPECT_TRUE(ShowsDebugButton(true, none));
	EXPECT_TRUE(ShowsDebugButton(true, ok));
	EXPECT_TRUE(ShowsDebugButton(true, warning));
	EXPECT_TRUE(ShowsDebugButton(true, stop));
	// normal mode: only on a warning or a stop
	EXPECT_FALSE(ShowsDebugButton(false, none));
	EXPECT_FALSE(ShowsDebugButton(false, ok));
	EXPECT_TRUE(ShowsDebugButton(false, warning));
	EXPECT_TRUE(ShowsDebugButton(false, stop));
}

TEST(ModsPage, AModsPageTakesTheSettingsWordsOfTheLibraryItRequires)
{
	// the grass mod's Spanish texts, and the Serapeum Library's, which puts the density and the draw distance on its page
	const std::map<std::string, std::string> grass = {{"name", "Hierba"}, {"setting.grass_enabled", "Hierba"}};
	const std::vector<std::map<std::string, std::string>> required = {{{"name", "Biblioteca del Serapeo"},
	                                                                   {"setting.all_density", "Densidad (%)"},
	                                                                   {"setting.all_distance", "Distancia de dibujo (m)"},
	                                                                   {"setting.grass_enabled", "otra"}}};
	const auto texts = WithRequiredTexts(grass, required);
	EXPECT_EQ(texts.at("setting.all_density"), "Densidad (%)");
	EXPECT_EQ(texts.at("setting.all_distance"), "Distancia de dibujo (m)");
	// its own words first, and only the settings' words taken: not the library's name
	EXPECT_EQ(texts.at("setting.grass_enabled"), "Hierba");
	EXPECT_EQ(texts.at("name"), "Hierba");
	// with no mod required, its own alone
	EXPECT_EQ(WithRequiredTexts(grass, {}), grass);
}

TEST(ModsPage, AModsTextsAreReadOnceALanguageAndAgainOnlyWhenTheirFilesChange)
{
	TextsCache cache;
	int reads = 0;
	const auto read = [&reads]() {
		++reads;
		return TextsCache::Texts {{"name", "Hierba " + std::to_string(reads)}};
	};
	EXPECT_EQ(cache.Get("grass", "es", 1, read).at("name"), "Hierba 1");
	EXPECT_EQ(cache.Get("grass", "es", 1, read).at("name"), "Hierba 1");
	EXPECT_EQ(reads, 1);
	// another language or another mod: read for it
	EXPECT_EQ(cache.Get("grass", "en", 1, read).at("name"), "Hierba 2");
	EXPECT_EQ(cache.Get("plants", "es", 1, read).at("name"), "Hierba 3");
	// its files changed: read again
	EXPECT_EQ(cache.Get("grass", "es", 2, read).at("name"), "Hierba 4");
	EXPECT_EQ(reads, 4);
}
