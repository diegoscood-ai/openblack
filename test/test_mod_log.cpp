/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModLog.h"

using namespace openblack::mod_log;

TEST(ModLog, ALinesSeverityIsReadFromItsWords)
{
	EXPECT_EQ(SeverityOf("refused: it requires grass, which is not switched on"), Severity::Error);
	EXPECT_EQ(SeverityOf("plants:data.lua:3: attempt to index a nil value"), Severity::Error);
	EXPECT_EQ(SeverityOf("stack traceback:\n\t[C]: in ?"), Severity::Error);
	EXPECT_EQ(SeverityOf("house:assets/house: warning: it is more than twice the original's size along x"), Severity::Warning);
	EXPECT_EQ(SeverityOf("house:assets/house: error: picture 1 is 100 x 64"), Severity::Error);
	EXPECT_EQ(SeverityOf("mod.txt line 4: unknown key colour, ignored"), Severity::Warning);
	EXPECT_EQ(SeverityOf("plants:fern: textures/fern is not found; the plant is left out"), Severity::Warning);
	EXPECT_EQ(SeverityOf("12 plant kinds"), Severity::Info);
	// a line that says it is a warning is one, whatever its error's words (a hook stopped alone)
	EXPECT_EQ(SeverityOf("plants: warning: control.lua:3: attempt to index a nil value"), Severity::Warning);
	EXPECT_EQ(SeverityOf("plants: warning: its turn hook 1 is stopped for the rest of the game"), Severity::Warning);
	EXPECT_EQ(SeverityOf("plants: error: stopped for the rest of the game (turn 4): warning: x"), Severity::Error);
	// by its leading word only: a warning's message that names an error, and words further in, read by the words
	EXPECT_EQ(SeverityOf("warning: an error: in its text"), Severity::Warning);
	EXPECT_EQ(SeverityOf("plants: the call fails: warning: x"), Severity::Error);
}

TEST(ModLog, ALineIsTheModsItNamesFirst)
{
	const std::vector<std::string> ids = {"plants", "plants_3d", "grass"};
	EXPECT_EQ(ModOf("plants_3d:fern: left out", ids), "plants_3d");
	EXPECT_EQ(ModOf("plants:fern: left out", ids), "plants");
	EXPECT_EQ(ModOf("grass has no setting x", ids), "grass");
	EXPECT_EQ(ModOf("grassy: none", ids), "");
	EXPECT_EQ(ModOf("12 data entries applied", ids), "");
}

TEST(ModLog, EachModKeepsItsLastLinesAndCountsTheOlderOnes)
{
	Buffer log;
	for (size_t i = 0; i < Buffer::k_MostPerMod + 3; ++i)
	{
		log.Add("plants", i % 2 == 0 ? Severity::Error : Severity::Info, "line " + std::to_string(i));
	}
	log.Add("grass", Severity::Warning, "a warning");
	EXPECT_EQ(log.Of("plants").size(), Buffer::k_MostPerMod);
	EXPECT_EQ(log.Of("plants").front().text, "line 3");
	EXPECT_EQ(log.DroppedOf("plants"), 3u);
	EXPECT_EQ(log.Of("plants", true).size(), Buffer::k_MostPerMod / 2);
	EXPECT_EQ(log.ErrorsOf("plants"), Buffer::k_MostPerMod / 2);
	EXPECT_EQ(log.Of("grass"), (std::vector<Line> {{.severity = Severity::Warning, .text = "a warning"}}));
	EXPECT_TRUE(log.Of("nobody").empty());
	EXPECT_EQ(log.DroppedOf("nobody"), 0u);
}

TEST(ModLog, TheReportSaysEachModsStateSettingsThingsCostAndLines)
{
	Buffer log;
	log.Add("plants", Severity::Info, "12 plant kinds");
	log.Add("plants", Severity::Error, "data.lua:3: attempt to call a nil value");
	log.Add("", Severity::Info, "ModLoader 2: version.txt matches");
	const std::vector<ModReport> mods = {{.id = "plants",
	                                      .name = "Plants",
	                                      .version = "1.0",
	                                      .state = "on",
	                                      .settings = {"density = 100"},
	                                      .things = {"plant kind plants:fern"},
	                                      .hasStats = true,
	                                      .averageMicros = 12.25,
	                                      .mostMicros = 40.0,
	                                      .memoryKiB = 128.5},
	                                     {.id = "beach", .name = "Beach", .version = "", .state = "off"}};
	EXPECT_EQ(ReportText(mods, log, false), "== Plants 1.0 (plants): on\n"
	                                        "  setting density = 100\n"
	                                        "  has plant kind plants:fern\n"
	                                        "  scripts 12.2 us a turn on average, 40.0 at most; Lua memory 128.5 KiB\n"
	                                        "  [info] 12 plant kinds\n"
	                                        "  [error] data.lua:3: attempt to call a nil value\n"
	                                        "== Beach  (beach): off\n"
	                                        "== the mod loader\n"
	                                        "  [info] ModLoader 2: version.txt matches\n");
	EXPECT_EQ(ReportText(mods, log, true), "== Plants 1.0 (plants): on\n"
	                                       "  setting density = 100\n"
	                                       "  has plant kind plants:fern\n"
	                                       "  scripts 12.2 us a turn on average, 40.0 at most; Lua memory 128.5 KiB\n"
	                                       "  [error] data.lua:3: attempt to call a nil value\n"
	                                       "== Beach  (beach): off\n");
}

TEST(ModLog, TheCostRowsPutTheCostliestFirstAndFlagAModOverAMillisecondATurn)
{
	// a slow script mod, a cheap one, and a data mod with no scripts (left out)
	const std::vector<ModReport> mods = {
	    {.id = "cheap", .hasStats = true, .averageMicros = 20.0, .mostMicros = 50.0, .memoryKiB = 64.0},
	    {.id = "data"},
	    {.id = "slow", .hasStats = true, .averageMicros = 1500.0, .mostMicros = 4000.0, .memoryKiB = 512.0}};
	const auto rows = CostRows(mods);
	ASSERT_EQ(rows.size(), 2u);
	EXPECT_EQ(rows[0],
	          (CostRow {.id = "slow", .averageMicros = 1500.0, .mostMicros = 4000.0, .memoryKiB = 512.0, .slow = true}));
	EXPECT_EQ(rows[1].id, "cheap");
	EXPECT_FALSE(rows[1].slow);
	// at the threshold itself, not slow
	const std::vector<ModReport> edge = {{.id = "edge", .hasStats = true, .averageMicros = k_SlowMicros}};
	EXPECT_FALSE(CostRows(edge).front().slow);
	EXPECT_EQ(CostText(rows), "== cost, the costliest first (ms a turn: the mods' scripts run on the game's turns)\n"
	                          "  slow: 1.500 ms a turn on average, 4.000 at most; Lua 512.0 KiB\n"
	                          "  cheap: 0.020 ms a turn on average, 0.050 at most; Lua 64.0 KiB\n"
	                          "slow: slow 1.500 ms a turn on average, over 1.000\n");
	EXPECT_TRUE(CostText({}).empty());
}

TEST(ModLog, TheReportIsBesideTheLog)
{
	EXPECT_EQ(ReportPathBeside("logs/openblack.log"), std::filesystem::path("logs") / "mods_report.txt");
	EXPECT_EQ(ReportPathBeside("openblack.log"), std::filesystem::path("mods_report.txt"));
	EXPECT_EQ(ReportPathBeside("stdout"), std::filesystem::path("mods_report.txt"));
	EXPECT_EQ(ReportPathBeside(""), std::filesystem::path("mods_report.txt"));
}

// a mod's status from its switch, whether it runs and what it said: off, running, a restart to come, or an error with
// its reason
TEST(ModLog, AModsStatusSaysWhyItCannotLoad)
{
	using openblack::mod_log::Line;
	using openblack::mod_log::Severity;
	using openblack::mod_log::Status;
	using openblack::mod_log::StatusOf;
	const std::vector<Line> quiet {{.severity = Severity::Info, .text = "kinds: 3"}};
	const std::vector<Line> broken {{.severity = Severity::Info, .text = "kinds: 3"},
	                                {.severity = Severity::Error, .text = "settings.lua:12: attempt to index a nil value"}};
	EXPECT_EQ(StatusOf(false, false, "", quiet).status, Status::Off);
	EXPECT_EQ(StatusOf(true, true, "", quiet).status, Status::Ok);
	EXPECT_EQ(StatusOf(true, false, "", quiet),
	          (openblack::mod_log::StatusOfMod {.status = Status::Restart, .reason = "Restart to apply (switched on)"}));
	EXPECT_EQ(StatusOf(false, true, "", quiet).reason, "Restart to apply (switched off)");
	EXPECT_EQ(
	    StatusOf(true, true, "", broken),
	    (openblack::mod_log::StatusOfMod {.status = Status::Error, .reason = "settings.lua:12: attempt to index a nil value"}));
	EXPECT_EQ(StatusOf(true, false, "it requires grass, which is not switched on", quiet).reason, "Missing: grass");
	EXPECT_EQ(StatusOf(true, false, "it requires grass >= 1.0, and grass is 0.9", quiet).reason,
	          "Refused: it requires grass >= 1.0, and grass is 0.9");
	EXPECT_EQ(openblack::mod_log::WordOf(Status::Restart), "RESTART");
	EXPECT_EQ(openblack::mod_log::MarkOf(Status::Error), "\xE2\x9B\x94");
}

// the profile's report: one line when all is well; else every mod's status, its errors and warnings, and the loader's
// last lines
TEST(ModLog, TheProfilesReportIsOneLineWhenAllIsWell)
{
	using namespace openblack::mod_log;
	Buffer log;
	log.Add("", Severity::Info, "mods folder read");
	std::vector<ProfileMod> mods {
	    {.id = "serapeum_library", .version = "1.0.0", .enabled = true, .status = {.status = Status::Ok}},
	    {.id = "template", .version = "1.0.0", .enabled = false, .status = {}}};
	EXPECT_EQ(ProfileReportText("2026-12-17 03:00", "openblack, sdk x", mods, log), "all mods OK\n");
	log.Add("grass", Severity::Error, "grass: refused: it requires serapeum_library >= 2.0");
	mods.push_back({.id = "grass",
	                .version = "0.1.0",
	                .enabled = true,
	                .status = {.status = Status::Error, .reason = "Refused: it requires serapeum_library >= 2.0"}});
	const auto text = ProfileReportText("2026-12-17 03:00", "openblack, sdk x", mods, log);
	EXPECT_TRUE(text.starts_with("openblack mods report 2026-12-17 03:00\nopenblack, sdk x\nmods: 3, 2 on\n"));
	EXPECT_NE(text.find("ERROR    grass 0.1.0 on   Refused: it requires serapeum_library >= 2.0\n"), std::string::npos);
	EXPECT_NE(text.find("OFF      template 1.0.0 off\n"), std::string::npos);
	EXPECT_NE(text.find("errors and warnings:\n  grass error grass: refused: it requires serapeum_library >= 2.0\n"),
	          std::string::npos);
	EXPECT_NE(text.find("loader log, last 40 lines:\n  mods folder read\n"), std::string::npos);
}

TEST(ModLog, TheProfileKeepsItsLastFiveDatedReports)
{
	using openblack::mod_log::CopiesToDelete;
	const std::vector<std::string> existing {"mods_report_20261215_100000.txt", "mods_report_20261217_010000.txt",
	                                         "mods_report_20261216_090000.txt", "mods_report_20261214_080000.txt",
	                                         "mods_report_20261213_070000.txt"};
	EXPECT_EQ(CopiesToDelete(existing, "mods_report_20261217_030000.txt"),
	          (std::vector<std::string> {"mods_report_20261213_070000.txt"}));
	EXPECT_TRUE(CopiesToDelete({}, "mods_report_20261217_030000.txt").empty());
}

// A mod one of whose hooks stopped alone is running with a warning, its line the reason; an error wins over it
TEST(ModLog, AModWithAHookStoppedAloneIsAWarning)
{
	const std::vector<Line> stopped {
	    {.severity = Severity::Warning, .text = "plants: warning: attempt to index a nil value"},
	    {.severity = Severity::Warning, .text = "plants: warning: its turn hook 1 is stopped for the rest of the game"}};
	const auto warned = StatusOf(true, true, "", stopped);
	EXPECT_EQ(warned.status, Status::Warning);
	EXPECT_EQ(warned.reason, "plants: warning: its turn hook 1 is stopped for the rest of the game");
	auto both = stopped;
	both.push_back({.severity = Severity::Error, .text = "plants: error: stopped for the rest of the game (turn 4): x"});
	EXPECT_EQ(StatusOf(true, true, "", both).status, Status::Error);
	EXPECT_EQ(WordOf(Status::Warning), "WARNING");
}
