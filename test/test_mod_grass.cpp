/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The mods' grass row read from the data stage's grass table: its fields in their units and ranges, the first row
// alone, errors one line each. docs/wiki/sdk/grass.md

#include <cmath>

#include <vector>

#include <gtest/gtest.h>

#include "ModGrass.h"

using namespace openblack;
using namespace openblack::mod_grass;

namespace
{
mod_data::Entry Field(std::string field, int64_t value, std::optional<std::string> text = std::nullopt,
                      std::string row = "meadow", std::string mod = "grass")
{
	return {.mod = std::move(mod),
	        .table = "grass",
	        .row = std::move(row),
	        .base = {},
	        .field = std::move(field),
	        .value = value,
	        .text = std::move(text)};
}
} // namespace

// 45 cm and 85 cm are 0.45 m and 0.85 m; 200 tufts per 100 m² are 2 a square metre; the names trimmed of spaces
TEST(ModGrass, ARowTakesItsFieldsInTheirUnits)
{
	const std::vector<mod_data::Entry> entries = {Field("pictures", 0, "a.png, b.png ,c.png"), Field("height_min", 45),
	                                              Field("height_max", 85), Field("density", 200)};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	const auto* row = &rows->catchAll;
	EXPECT_TRUE(errors.empty());
	EXPECT_TRUE(rows->liked.empty());
	EXPECT_EQ(row->mod, "grass");
	EXPECT_EQ(row->name, "meadow");
	EXPECT_EQ(row->pictures, (std::vector<std::string> {"a.png", "b.png", "c.png"}));
	EXPECT_FLOAT_EQ(row->leastHeight, 0.45f);
	EXPECT_FLOAT_EQ(row->mostHeight, 0.85f);
	EXPECT_FLOAT_EQ(row->density, 2.0f);
}

TEST(ModGrass, NoGrassRowOrNoPictureIsNoGrass)
{
	std::vector<std::string> errors;
	const std::vector<mod_data::Entry> none = {
	    {.mod = "m", .table = "animal", .row = "base:Cow", .base = {}, .field = "speed", .value = 3}};
	EXPECT_FALSE(RowsOf(none, errors).has_value());
	EXPECT_TRUE(errors.empty());
	const std::vector<mod_data::Entry> bare = {Field("density", 100)};
	EXPECT_FALSE(RowsOf(bare, errors).has_value());
	EXPECT_EQ(errors.size(), 1U);
}

// a fourth picture, a height of 4 cm, a density of 0, an unknown field and a second row with no likes (a second
// catch-all): five lines, each left out; the defaults kept
TEST(ModGrass, OutOfRangeAndUnknownFieldsAreReportedAndLeftOut)
{
	const std::vector<mod_data::Entry> entries = {Field("pictures", 0, "a.png,b.png,c.png,d.png"), Field("height_min", 4),
	                                              Field("density", 0), Field("colour", 3),
	                                              Field("pictures", 0, "e.png", "dry")};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	const auto* row = &rows->catchAll;
	EXPECT_EQ(errors.size(), 5U);
	EXPECT_TRUE(rows->liked.empty());
	EXPECT_EQ(row->pictures.size(), k_MostPictures);
	EXPECT_FLOAT_EQ(row->leastHeight, 0.45f);
	EXPECT_FLOAT_EQ(row->density, 2.0f);
}

// a most below the least: both the least
TEST(ModGrass, AMostBelowTheLeastTakesTheLeast)
{
	const std::vector<mod_data::Entry> entries = {Field("pictures", 0, "a.png"), Field("height_min", 60),
	                                              Field("height_max", 30)};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	const auto* row = &rows->catchAll;
	EXPECT_EQ(errors.size(), 1U);
	EXPECT_FLOAT_EQ(row->leastHeight, 0.6f);
	EXPECT_FLOAT_EQ(row->mostHeight, 0.6f);
}

// A row's likes in their units: metres and degrees as they are, the shares in percent (20 is 0.2); a row with likes is
// a liked row, whatever its place in the table, and the one without them the catch-all
TEST(ModGrass, ARowWithLikesIsALikedRowAndTheOneWithoutIsTheCatchAll)
{
	const std::vector<mod_data::Entry> entries = {
	    Field("pictures", 0, "tall.png", "reeds"),     Field("fresh_max", 4, std::nullopt, "reeds"),
	    Field("sea_min", 20, std::nullopt, "reeds"),   Field("sand_max", 20, std::nullopt, "reeds"),
	    Field("slope_max", 20, std::nullopt, "reeds"), Field("pictures", 0, "a.png")};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	EXPECT_TRUE(errors.empty());
	EXPECT_EQ(rows->catchAll.name, "meadow");
	ASSERT_EQ(rows->liked.size(), 1U);
	const auto& likes = rows->liked.front().likes;
	EXPECT_EQ(rows->liked.front().name, "reeds");
	EXPECT_FLOAT_EQ(likes.fresh.most, 4.0f);
	EXPECT_FLOAT_EQ(likes.sea.least, 20.0f);
	EXPECT_FLOAT_EQ(likes.sand.most, 0.2f);
	EXPECT_FLOAT_EQ(likes.slope.most, 20.0f);
	EXPECT_TRUE(likes.fertility.Open());
	EXPECT_TRUE(std::isinf(likes.fresh.least));
}

// Without a row with no likes the first row is the catch-all, its likes dropped, with one line; a like out of its range
// is left out with one line; past the most liked rows, one line each
TEST(ModGrass, TheCatchAllIsTheFirstRowWhenNoneHasNoLikes)
{
	const std::vector<mod_data::Entry> entries = {
	    Field("pictures", 0, "a.png", "one"), Field("fresh_max", 4, std::nullopt, "one"), Field("pictures", 0, "b.png", "two"),
	    Field("sand_max", 150, std::nullopt, "two"), Field("slope_max", 30, std::nullopt, "two")};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	EXPECT_EQ(errors.size(), 2U);
	EXPECT_EQ(rows->catchAll.name, "one");
	EXPECT_FALSE(rows->catchAll.likes.Any());
	ASSERT_EQ(rows->liked.size(), 1U);
	EXPECT_TRUE(rows->liked.front().likes.sand.Open());
	EXPECT_FLOAT_EQ(rows->liked.front().likes.slope.most, 30.0f);
}

// Each row has its own picture array, so a row's pictures never change another's layers: the catch-all's keeps the one
// name it always had
TEST(ModGrass, EachRowHasItsOwnPictureArray)
{
	EXPECT_EQ(ArrayNameOf(0), std::string(k_ArrayName));
	EXPECT_EQ(ArrayNameOf(1), "mods:grass:pictures:1");
	EXPECT_EQ(ArrayNameOf(3), "mods:grass:pictures:3");
}

TEST(ModGrass, OnlyTheGrassTableIsGrass)
{
	EXPECT_TRUE(IsGrassEntry(Field("density", 1)));
	EXPECT_FALSE(IsGrassEntry({.mod = "m", .table = "tree", .row = "base:Oak", .base = {}, .field = "f", .value = 1}));
}

// The density setting's value is 0 to 100, half of it the row's own density: 50 reads 1, 100 twice the row's, 0 none; a
// value out of it is clamped (the settings file already turns a value off its steps back to the default, logged; this
// is the last guard)
TEST(ModGrass, TheDensitySettingIsAClampedShareOfTheRows)
{
	EXPECT_EQ(k_DefaultDensityPercent, 50);
	EXPECT_FLOAT_EQ(DensityScaleOf(50), 1.0f);
	EXPECT_FLOAT_EQ(DensityScaleOf(100), 2.0f);
	EXPECT_FLOAT_EQ(DensityScaleOf(25), 0.5f);
	EXPECT_FLOAT_EQ(DensityScaleOf(0), 0.0f);
	EXPECT_FLOAT_EQ(DensityScaleOf(400), 2.0f);
	EXPECT_FLOAT_EQ(DensityScaleOf(-10), 0.0f);
}

// The size setting's value is a share of the row's heights, clamped to 25-200%, 100 by default
TEST(ModGrass, TheSizeSettingIsAClampedShareOfTheRowsHeights)
{
	EXPECT_FLOAT_EQ(SizeScaleOf(100), 1.0f);
	EXPECT_FLOAT_EQ(SizeScaleOf(25), 0.25f);
	EXPECT_FLOAT_EQ(SizeScaleOf(160), 1.6f);
	EXPECT_FLOAT_EQ(SizeScaleOf(200), 2.0f);
	EXPECT_FLOAT_EQ(SizeScaleOf(10), 0.25f);
	EXPECT_FLOAT_EQ(SizeScaleOf(900), 2.0f);
	EXPECT_FLOAT_EQ(Grass {}.sizeScale, 1.0f);
}

// The patches setting's value is their strength in percent, clamped to 0-100, 70 by default; setting it gives the grass
// its clumping, its gaps' size and the scale that holds the mean tuft area
TEST(ModGrass, ThePatchesSettingGivesTheGrassItsPatches)
{
	EXPECT_FLOAT_EQ(PatchesStrengthOf(30), 0.3f);
	EXPECT_FLOAT_EQ(PatchesStrengthOf(0), 0.0f);
	EXPECT_FLOAT_EQ(PatchesStrengthOf(100), 1.0f);
	EXPECT_FLOAT_EQ(PatchesStrengthOf(250), 1.0f);
	EXPECT_FLOAT_EQ(PatchesStrengthOf(-5), 0.0f);
	EXPECT_EQ(k_DefaultPatchesPercent, 70);
	Grass grass;
	SetPatches(grass, 0.8f);
	EXPECT_FLOAT_EQ(grass.clumping, 0.4f);
	EXPECT_FLOAT_EQ(grass.leastPatchSize, 0.6f);
	EXPECT_LT(grass.patchSizeScale, 1.0f);
	SetPatches(grass, 0.0f);
	EXPECT_FLOAT_EQ(grass.clumping, 0.0f);
	EXPECT_FLOAT_EQ(grass.leastPatchSize, 1.0f);
	EXPECT_FLOAT_EQ(grass.patchSizeScale, 1.0f);
	EXPECT_FLOAT_EQ(grass.pull, 0.0f);
}

// The draw distance setting's value is metres along the ground, clamped to 80-410 m, 250 by default
TEST(ModGrass, TheDrawDistanceSettingIsClampedMetres)
{
	EXPECT_FLOAT_EQ(DrawDistanceOf(160), 160.0f);
	EXPECT_FLOAT_EQ(DrawDistanceOf(80), 80.0f);
	EXPECT_FLOAT_EQ(DrawDistanceOf(410), 410.0f);
	EXPECT_FLOAT_EQ(DrawDistanceOf(40), 80.0f);
	EXPECT_FLOAT_EQ(DrawDistanceOf(900), 410.0f);
	EXPECT_EQ(k_DefaultDrawMetres, 250);
	EXPECT_FLOAT_EQ(Grass {}.drawDistance, 250.0f);
}

// A row's layers take the next fixed class height above its tallest picture, so rows of a little unlike pictures share
// an array; a picture past 256 texels is left out
TEST(ModGrass, APicturesHeightTakesItsClass)
{
	EXPECT_EQ(ClassHeightOf(1), 128);
	EXPECT_EQ(ClassHeightOf(64), 128);
	EXPECT_EQ(ClassHeightOf(128), 128);
	EXPECT_EQ(ClassHeightOf(129), 192);
	EXPECT_EQ(ClassHeightOf(192), 192);
	EXPECT_EQ(ClassHeightOf(256), 256);
	EXPECT_FALSE(ClassHeightOf(257).has_value());
}

// A row with over = 1 is an over row, with likes or without, drawn in its own draw (the catch-all and the liked rows
// stay); on_sand is an over row's alone; past seven over rows, and a value not 0 or 1, are reported and left out
TEST(ModGrass, OverRowsAreTheirOwn)
{
	std::vector<mod_data::Entry> entries = {Field("pictures", 0, "grass.png"),
	                                        Field("pictures", 0, "poppy.png", "poppies"),
	                                        Field("over", 1, std::nullopt, "poppies"),
	                                        Field("density", 40, std::nullopt, "poppies"),
	                                        Field("fertility_min", 70, std::nullopt, "poppies"),
	                                        Field("pictures", 0, "cactus.png", "cactus"),
	                                        Field("over", 1, std::nullopt, "cactus"),
	                                        Field("on_sand", 1, std::nullopt, "cactus"),
	                                        Field("pictures", 0, "reed.png", "reeds"),
	                                        Field("fresh_max", 4, std::nullopt, "reeds"),
	                                        Field("on_sand", 1, std::nullopt, "reeds"),
	                                        Field("over", 2, std::nullopt, "reeds")};
	std::vector<std::string> errors;
	const auto rows = RowsOf(entries, errors);
	ASSERT_TRUE(rows.has_value());
	EXPECT_EQ(rows->catchAll.name, "meadow");
	ASSERT_EQ(rows->liked.size(), 1U);
	EXPECT_EQ(rows->liked[0].name, "reeds");
	EXPECT_FALSE(rows->liked[0].onSand);
	ASSERT_EQ(rows->over.size(), 2U);
	EXPECT_EQ(rows->over[0].name, "poppies");
	EXPECT_TRUE(rows->over[0].over);
	EXPECT_FALSE(rows->over[0].onSand);
	EXPECT_FLOAT_EQ(rows->over[0].density, 0.4f);
	EXPECT_EQ(rows->over[1].name, "cactus");
	EXPECT_TRUE(rows->over[1].onSand);
	EXPECT_FALSE(rows->over[1].likes.Any());
	// the reeds' over 2 and their on_sand, each one line
	EXPECT_EQ(errors.size(), 2U);
	// an eighth over row
	entries.clear();
	entries.push_back(Field("pictures", 0, "grass.png"));
	for (int i = 0; i < 8; ++i)
	{
		const std::string name = "over" + std::to_string(i);
		entries.push_back(Field("pictures", 0, "f.png", name));
		entries.push_back(Field("over", 1, std::nullopt, name));
	}
	errors.clear();
	const auto many = RowsOf(entries, errors);
	ASSERT_TRUE(many.has_value());
	EXPECT_EQ(many->over.size(), k_MostOverRows);
	EXPECT_EQ(errors.size(), 1U);
}
