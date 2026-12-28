/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "AssetsCore.h"

using namespace openblack::assets_core;

TEST(AssetsCore, TheCatalogKeepsEachFilesOriginalKeyAndExportedStatUnderItsVersion)
{
	const std::vector<CatalogEntry> entries = {
	    {.name = "Water_1.png", .key = std::string(40, 'a'), .index = 0, .kind = "Water", .size = 1234, .mtime = 1700000000},
	    {.name = "Grass_1.png", .key = std::string(40, 'b'), .index = 3, .kind = "Grass", .size = 99, .mtime = -5}};
	const auto text = CatalogText(entries);
	EXPECT_TRUE(text.starts_with("# serapeum_library catalog 2\nname\tsha1\tindex\tkind\tsize\tmtime\n"));
	EXPECT_EQ(ParseCatalog(text), (Catalog {.version = k_CatalogVersion, .entries = entries}));
	// an older tool's catalog: no version line, no stat
	const auto old = ParseCatalog("name\tsha1\tindex\tkind\r\nWater_1.png\t" + std::string(40, 'a') + "\t0\tWater\r\n");
	EXPECT_EQ(old.version, 0);
	ASSERT_EQ(old.entries.size(), 1u);
	EXPECT_EQ(old.entries[0].size, 0u);
}

TEST(AssetsCore, TheExportWritesWhatIsMissingAndNeverOverAFileThatIsThere)
{
	const std::vector<std::string> names = {"Water_1.png", "Grass_1.png", "Water_1.png", "Rock_1.png"};
	// no folder yet: every texture once, and the catalog
	EXPECT_EQ(PlanExport(names, std::nullopt, {}),
	          (ExportPlan {.files = {"Water_1.png", "Grass_1.png", "Rock_1.png"}, .catalog = true}));
	// the user deleted one file: it comes back; the edited one stays
	const std::vector<std::string> present = {"Water_1.png", "Rock_1.png"};
	EXPECT_EQ(PlanExport(names, std::nullopt, present), (ExportPlan {.files = {"Grass_1.png"}, .catalog = true}));
	// an older catalog: exported again over the missing files only
	EXPECT_EQ(PlanExport(names, Catalog {.version = 1}, present), (ExportPlan {.files = {"Grass_1.png"}, .catalog = true}));
	// a current catalog: nothing
	EXPECT_EQ(PlanExport(names, Catalog {.version = k_CatalogVersion}, {}), ExportPlan {});
}

TEST(AssetsCore, AFileIsUsedOnlyOnceItDiffersFromTheOriginal)
{
	const CatalogEntry entry {.name = "Water_1.png", .key = "original", .size = 100, .mtime = 7};
	int hashed = 0;
	const auto hashOf = [&hashed](std::string hash) {
		return [&hashed, hash] {
			++hashed;
			return hash;
		};
	};
	// the untouched export: the original, with no hash taken
	EXPECT_EQ(CheckFile(entry, {.size = 100, .mtime = 7}, hashOf("original")), Use::Original);
	EXPECT_EQ(hashed, 0);
	// saved again unchanged: the original, the catalog to take the new stat
	EXPECT_EQ(CheckFile(entry, {.size = 100, .mtime = 9}, hashOf("original")), Use::OriginalNewStat);
	// edited: the replacement
	EXPECT_EQ(CheckFile(entry, {.size = 180, .mtime = 9}, hashOf("edited")), Use::Replacement);
	EXPECT_EQ(hashed, 2);
}

// A folder of the player's edited files with no catalog, or one of an older version (whose rows are not read), must find
// them replaced: a file the export did not write this start gets no stat in the catalog, so it is hashed
TEST(AssetsCore, AnEditedFileWithNoCatalogRowIsHashedAndFoundReplaced)
{
	const std::optional<FileStat> edited = FileStat {.size = 515178, .mtime = 1734279453};
	// no row kept, not exported now: no stat to keep
	EXPECT_EQ(StatToKeep(nullptr, false, edited), std::nullopt);
	CatalogEntry entry {.name = "Texture_16.png", .key = "original"};
	EXPECT_EQ(CheckFile(entry, *edited, [] { return std::string("edited"); }), Use::Replacement);
	// the same file left as exported: the original, its stat taken then
	EXPECT_EQ(CheckFile(entry, *edited, [] { return std::string("original"); }), Use::OriginalNewStat);
	// a file this start's export wrote: its stat at once, no hash next time
	EXPECT_EQ(StatToKeep(nullptr, true, edited), edited);
	// a kept row for the same picture: its own stat, whatever the file says now
	const CatalogEntry kept {.name = "Texture_16.png", .key = "original", .size = 100, .mtime = 7};
	EXPECT_EQ(StatToKeep(&kept, false, edited), (FileStat {.size = 100, .mtime = 7}));
	// an old catalog reads as version 0, so the export keeps no row of it: the same as no catalog
	EXPECT_EQ(ParseCatalog("# assets_core catalog 2\nname\tsha1\tindex\tkind\tsize\tmtime\n").version, 0);
}

// On a disk that ignores case, a player's texture_14.png is the export's Texture_14.png: it is never written over, and,
// with no stat of its own, it is hashed and found replaced
TEST(AssetsCore, AnEditedFileInAnotherCaseIsKeptAndFoundReplaced)
{
	EXPECT_TRUE(SameFileName("texture_14.png", "Texture_14.png"));
	EXPECT_TRUE(SameFileName("A.PNG", "a.png"));
	EXPECT_FALSE(SameFileName("Texture_14.png", "Texture_15.png"));
	EXPECT_FALSE(SameFileName("Texture_1.png", "Texture_14.png"));
	const std::vector<std::string> names = {"Texture_14.png", "Texture_15.png"};
	const std::vector<std::string> present = {"texture_14.png"};
	const auto plan = PlanExport(names, std::nullopt, present);
	EXPECT_EQ(plan.files, (std::vector<std::string> {"Texture_15.png"}));
	const bool exportedNow = std::ranges::find(plan.files, std::string("Texture_14.png")) != plan.files.end();
	const auto stat = StatToKeep(nullptr, exportedNow, FileStat {.size = 5000, .mtime = 9});
	EXPECT_EQ(stat, std::nullopt);
	const CatalogEntry entry {.name = "Texture_14.png", .key = "original"};
	EXPECT_EQ(CheckFile(entry, {.size = 5000, .mtime = 9}, [] { return std::string("edited"); }), Use::Replacement);
}

TEST(AssetsCore, APictureIsHalvedUntilItFitsTheCap)
{
	EXPECT_EQ(ScaledToCap(4096, 2048, 1024), (Size {.width = 1024, .height = 512}));
	EXPECT_EQ(ScaledToCap(512, 512, 1024), (Size {.width = 512, .height = 512}));
	EXPECT_EQ(ScaledToCap(4096, 1, 1024), (Size {.width = 1024, .height = 1}));
	// no cap: as it is
	EXPECT_EQ(ScaledToCap(8192, 8192, 0), (Size {.width = 8192, .height = 8192}));
}
