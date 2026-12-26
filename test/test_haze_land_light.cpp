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
#include <array>
#include <memory>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "3D/LandColourStamps.h"
#include "3D/LandLight.h"
#include "3D/LandLightTable.h"
#include "3D/NightLights.h"
#include "Common/WorkerPool.h"
#include "Graphics/Haze.h"
#include "Graphics/UniformsMustSet.h"
#include "Particles/Creators/LightMap.h"
#include "Particles/ParticleManager.h"

using namespace openblack;
using namespace openblack::graphics;

namespace
{
haze::Params Noon()
{
	LandLightTable::Haze h;
	h.nearDistance = 400.0f;
	h.farDistance = 900.0f;
	h.k = 211.0f;
	h.colour = glm::vec3(63.0f, 70.0f, 65.0f);
	return haze::FromTable(h, true);
}
} // namespace

// ApplyObject: off or closer than near leaves everything; the diffuse (c f) >> 8 keeps its alpha; the colour is
// rounded to nearest even
TEST(Haze, ObjectFormula)
{
	const auto params = Noon();
	uint32_t diffuse = 0x80FF8040u;
	EXPECT_EQ(haze::ApplyObject(params, 399.0f, 0x12345678u, &diffuse), 0x12345678u);
	EXPECT_EQ(diffuse, 0x80FF8040u);
	auto off = params;
	off.on = false;
	EXPECT_EQ(haze::ApplyObject(off, 2000.0f, 7u, &diffuse), 7u);
	// past far: t = 1, f = k = 211, colour (63, 70, 65), alpha 0xFF
	EXPECT_EQ(haze::ApplyObject(params, 5000.0f, 0u, &diffuse), 0xFF3F4641u);
	EXPECT_EQ(diffuse, 0x80000000u | ((0xFFu * 211u) >> 8) << 16 | ((0x80u * 211u) >> 8) << 8 | ((0x40u * 211u) >> 8));
	// saturated sum with a specular
	EXPECT_EQ(haze::ApplyObject(params, 5000.0f, 0x00F00000u, nullptr), 0xFFFF4641u);
}

// LitAndHazed: the land's light at the origin with alpha 0xFF, then the object's haze at its depth
TEST(Haze, LitAndHazed)
{
	const auto params = Noon();
	const auto close = haze::LitAndHazed(params, 399.0f, 0x00FF8040u, 0xFF102030u);
	EXPECT_EQ(close.colour, 0xFFFF8040u);
	EXPECT_EQ(close.specular, 0xFF102030u);
	const auto distant = haze::LitAndHazed(params, 5000.0f, 0x00FF8040u, 0u);
	EXPECT_EQ(distant.colour, 0xFF000000u | ((0xFFu * 211u) >> 8) << 16 | ((0x80u * 211u) >> 8) << 8 | ((0x40u * 211u) >> 8));
	EXPECT_EQ(distant.specular, 0xFF3F4641u);
}

// A model drawn with another's colours takes what the other's last draw left, and before the other has been drawn
// what a new model has: white, with no specular
TEST(Haze, ColoursTakenFromAnotherModel)
{
	const haze::ObjectColours drawn {.colour = 0xFF808080u, .specular = 0xFF102030u};
	EXPECT_EQ(haze::TakenFrom(drawn).colour, drawn.colour);
	EXPECT_EQ(haze::TakenFrom(drawn).specular, drawn.specular);
	EXPECT_EQ(haze::TakenFrom(std::nullopt).colour, 0xFFFFFFFFu);
	EXPECT_EQ(haze::TakenFrom(std::nullopt).specular, 0u);
}

TEST(Haze, RoundHalfEvenAndClasses)
{
	EXPECT_EQ(haze::RoundHalfEven(2.5f), 2);
	EXPECT_EQ(haze::RoundHalfEven(3.5f), 4);
	const auto params = Noon();
	EXPECT_EQ(haze::BlockClass(params, {100, 100, 100, 100, 100, 100, 100, 100}), 0);
	EXPECT_EQ(haze::BlockClass(params, {100, 500, 100, 100, 100, 100, 100, 100}), 1);
	EXPECT_EQ(haze::BlockClass(params, {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000}), 2);
	// class 2: the packed (truncated) colour and f = k; the specular keeps its alpha
	uint32_t diffuse = 0xFF808080u;
	uint32_t specular = 0x10000000u | 0x010101u;
	haze::ApplyVertex(params, 2, 0.0f, diffuse, specular);
	EXPECT_EQ(specular, 0x10404742u);
	EXPECT_EQ(diffuse, 0xFF000000u | 0x696969u);
}

// BlockCorners: x / z centre + 80 +- 80; y 0..h x 0.67, or -h..h x 0.67 with LandRef
TEST(Haze, BlockCorners)
{
	const auto corners = haze::BlockCorners(glm::vec2(160.0f, 320.0f), 100.0f, false);
	float minY = 1e9f;
	float maxY = -1e9f;
	for (const auto& corner : corners)
	{
		EXPECT_TRUE(corner.x == 160.0f || corner.x == 320.0f);
		EXPECT_TRUE(corner.z == 320.0f || corner.z == 480.0f);
		minY = std::min(minY, corner.y);
		maxY = std::max(maxY, corner.y);
	}
	EXPECT_FLOAT_EQ(minY, 0.0f);
	EXPECT_FLOAT_EQ(maxY, 67.0f);
	const auto mirrored = haze::BlockCorners(glm::vec2(0.0f), 100.0f, true);
	EXPECT_FLOAT_EQ(mirrored[0].y, -67.0f);
	EXPECT_FLOAT_EQ(mirrored[2].y, 67.0f);
	// all 8 sign combinations, each once
	for (size_t i = 0; i < corners.size(); ++i)
	{
		for (size_t j = i + 1; j < corners.size(); ++j)
		{
			EXPECT_NE(corners[i], corners[j]);
		}
	}
}

// At is bilinear in bytes (z then x) with weights cell >> 8, AtCell the cell alone, off the map table[255]
TEST(LandLight, Samplers)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(17);
	cells.cells.assign(17 * 17, 0);
	cells.covered.assign(17 * 17, 1);
	cells.blocks[0] = 1;
	// cell (0, 0) colour 0 luminosity 0; (0, 1) colour 0x000100 luminosity 255
	cells.cells[0] = 0x00000000u;
	cells.cells[17] = 0xFF000100u; // index z * size.x + x: (x 0, z 1)
	LandLightTable table;          // every entry 0 before a Build
	const auto mid = land_light::At(cells, table, glm::vec2(0.0f, 5.0f));
	EXPECT_EQ(mid.specular, 0xFF000000u); // 0 + (1 x 128 >> 8) = 0
	const auto cell = land_light::AtCell(cells, table, glm::ivec2(0, 1));
	EXPECT_EQ(cell.specular, 0xFF000100u);
	const auto off = land_light::At(cells, table, glm::vec2(-5.0f, 5.0f));
	EXPECT_EQ(off.specular, 0xFF000000u);
	EXPECT_EQ(land_light::LerpBytes(0x000000u, 0x0000FFu, 128), 0x00007Fu);
	EXPECT_EQ(land_light::LerpBytes(0x0000FFu, 0x000000u, 128), 0x00007Fu); // 255 + floor(-255 x 128 / 256) = 127
}

// Each class's draw takes the land's light its own way: the tree's cell almost unmixed with the haze, the partly
// built draws bilinear with no haze, a worship site or a totem (unless burning), a spell icon and a seed their cell alone with
// no haze, a flying animal the full light, and every other model the bilinear with the haze
TEST(LandLight, EachClassTakesTheLightItsOwnWay)
{
	using land_light::ObjectMode;
	const auto expect = [](const land_light::ObjectLightClass& object, ObjectMode mode, bool haze) {
		const auto light = land_light::ObjectLightOf(object);
		EXPECT_EQ(light.mode, mode);
		EXPECT_EQ(light.haze, haze);
	};
	expect({}, ObjectMode::Bilinear, true);
	expect({.tree = true}, ObjectMode::CellShift, true);
	// a burning tree is still drawn as a tree
	expect({.tree = true, .burning = true}, ObjectMode::CellShift, true);
	expect({.bilinearWithoutHaze = true}, ObjectMode::Bilinear, false);
	expect({.worshipSite = true}, ObjectMode::Cell, false);
	// a burning worship site is drawn as anything on fire
	expect({.worshipSite = true, .burning = true}, ObjectMode::Bilinear, true);
	// a totem building (Totem's draw: its cell alone, no haze), unless burning
	expect({.totem = true}, ObjectMode::Cell, false);
	expect({.totem = true, .burning = true}, ObjectMode::Bilinear, true);
	// a totem not built yet is drawn as a building site
	expect({.bilinearWithoutHaze = true, .totem = true}, ObjectMode::Bilinear, false);
	expect({.spellIcon = true}, ObjectMode::Cell, false);
	expect({.spellIcon = true, .burning = true}, ObjectMode::Cell, false);
	// a town centre's icon, or one with a specular colour of its own (charging), drawn with a colour at its place: the
	// bilinear light with the haze
	expect({.spellIcon = true, .iconColouredAtPlace = true}, ObjectMode::Bilinear, true);
	expect({.cellSeed = true}, ObjectMode::Cell, false);
	expect({.flyingAnimal = true}, ObjectMode::Full, false);
	// the partly built draw comes first: a worship site not built yet, burning or not
	expect({.bilinearWithoutHaze = true, .worshipSite = true}, ObjectMode::Bilinear, false);
	expect({.bilinearWithoutHaze = true, .worshipSite = true, .burning = true}, ObjectMode::Bilinear, false);
}

// Each row carries its own light, so that two things drawn with one mesh each take theirs; a row with none takes its
// draw's, as the draw's field always gave it; with no haze for the whole draw (the hand) no row takes the haze
TEST(LandLight, EachRowTakesItsOwnLight)
{
	using land_light::ObjectLight;
	using land_light::ObjectMode;
	const auto expect = [](ObjectLight light, ObjectMode mode, bool haze) {
		EXPECT_EQ(light.mode, mode);
		EXPECT_EQ(light.haze, haze);
	};
	// the draw's field: 1 = no haze for the draw, 2 x the mode, 8 = no haze for the mode
	EXPECT_EQ(land_light::DrawLightField(false, {}), 0.0f);
	EXPECT_EQ(land_light::DrawLightField(true, {}), 1.0f);
	EXPECT_EQ(land_light::DrawLightField(false, {ObjectMode::Cell, false}), 12.0f);
	EXPECT_EQ(land_light::DrawLightField(true, {ObjectMode::Full, false}), 15.0f);
	// a row's code: 1 + no haze + 2 x the mode, never 0
	EXPECT_EQ(land_light::RowLightCode({}), 1u);
	EXPECT_EQ(land_light::RowLightCode({ObjectMode::CellShift, true}), 3u);
	EXPECT_EQ(land_light::RowLightCode({ObjectMode::Full, false}), 8u);
	for (const auto drawNoHaze : {false, true})
	{
		for (const auto mode : {ObjectMode::Bilinear, ObjectMode::CellShift, ObjectMode::Cell, ObjectMode::Full})
		{
			for (const auto haze : {false, true})
			{
				const ObjectLight light {mode, haze};
				// a row with none: the draw's mode, the haze off by either
				expect(land_light::ResolveObjectLight(land_light::DrawLightField(drawNoHaze, light), 0), mode,
				       haze && !drawNoHaze);
				// a row of its own on a draw whose mesh says the other thing: its own
				const ObjectLight other {ObjectMode::Cell, !haze};
				expect(land_light::ResolveObjectLight(land_light::DrawLightField(drawNoHaze, other),
				                                      land_light::RowLightCode(light)),
				       mode, haze && !drawNoHaze);
			}
		}
	}
	// a dead tree (the bilinear with the haze) and a living tree on one mesh, whose draw took the tree's
	const float treeMesh = land_light::DrawLightField(false, {ObjectMode::CellShift, true});
	expect(land_light::ResolveObjectLight(treeMesh, land_light::RowLightCode({})), ObjectMode::Bilinear, true);
	expect(land_light::ResolveObjectLight(treeMesh, land_light::RowLightCode({ObjectMode::CellShift, true})),
	       ObjectMode::CellShift, true);
}

// Only the blocks drawn this frame are stamped: each drawn block's 17 x 17 cells, the edge it shares with a block that is
// not drawn included; no drawn blocks given, every block
TEST(LandLight, StampsOnlyTheDrawnBlocks)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(33, 17);
	cells.cells.assign(33 * 17, 0xC8000000u);
	cells.covered.assign(33 * 17, 1);
	cells.blocks[0] = 1;  // block (0, 0): cells x 0..16
	cells.blocks[32] = 1; // block (1, 0): cells x 16..32
	std::array<uint8_t, 32 * 32> drawn {};
	drawn[32] = 1;
	const auto stampedOf = [&cells](std::span<const uint8_t> blocks) {
		std::vector<uint8_t> into;
		land_light::StampedCellsInto(cells, blocks, into);
		return into;
	};
	const auto stamped = stampedOf(drawn);
	const auto at = [&](int x, int z) { return stamped.at(static_cast<size_t>(z) * 33 + static_cast<size_t>(x)); };
	EXPECT_EQ(at(0, 0), 0);
	EXPECT_EQ(at(15, 8), 0);
	EXPECT_EQ(at(16, 8), 1); // the shared edge: the drawn block's copy
	EXPECT_EQ(at(32, 16), 1);
	// a drawn block that does not exist marks nothing
	std::array<uint8_t, 32 * 32> missing {};
	missing[64] = 1;
	EXPECT_EQ(std::ranges::count(stampedOf(missing), uint8_t {1}), 0);
	EXPECT_EQ(stampedOf({}), cells.covered);
	// a full shadow over both blocks darkens only the drawn one's cells
	std::vector<uint8_t> black(40 * 40, 0);
	land_light::Stamp shadow;
	shadow.position = glm::vec3(0.0f);
	shadow.texels = black.data();
	shadow.pitch = 40;
	shadow.alpha = 255;
	shadow.mode = 2;
	land_light::ApplyStamp(shadow, cells.firstCell, cells.size, stamped, cells.cells);
	EXPECT_EQ(cells.cells.at(8 * 33 + 15) >> 24u, 0xC8u);
	EXPECT_EQ(cells.cells.at(8 * 33 + 16) >> 24u, 0x30u);
	EXPECT_EQ(cells.cells.at(8 * 33 + 32) >> 24u, 0x30u);
}

// The stamped marks kept from frame to frame, clearing only the last frame's blocks, are the marks made afresh
TEST(LandLight, TheKeptStampedMarksAreTheMarksMadeAfresh)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(129, 129);
	cells.cells.assign(129 * 129, 0xC8000000u);
	cells.covered.assign(129 * 129, 1);
	std::mt19937 random(20261218u); // the test's own sequence, not the game's
	for (int x = 0; x < 8; ++x)
	{
		for (int z = 0; z < 8; ++z)
		{
			cells.blocks.at(static_cast<size_t>(x) * 32 + static_cast<size_t>(z)) = (random() % 5 != 0) ? 1 : 0;
		}
	}
	std::vector<uint8_t> kept;
	std::vector<uint16_t> marked;
	bool whole = true;
	// the same marks kept with the drawn entries given as a list (ObjectDrawListSystemInterface::DrawnSlots)
	std::vector<uint8_t> keptBySlots;
	std::vector<uint16_t> markedBySlots;
	bool wholeBySlots = true;
	for (int frame = 0; frame < 200; ++frame)
	{
		std::array<uint8_t, 32 * 32> drawn {};
		for (int x = 0; x < 8; ++x)
		{
			for (int z = 0; z < 8; ++z)
			{
				drawn.at(static_cast<size_t>(x) * 32 + static_cast<size_t>(z)) = (random() % 3 == 0) ? 1 : 0;
			}
		}
		// now and then no drawn list (every cell), or another land of another size
		const bool none = random() % 17 == 0;
		if (random() % 29 == 0)
		{
			const int side = (random() % 2 == 0) ? 129 : 97;
			cells.size = glm::ivec2(side, side);
			cells.covered.assign(static_cast<size_t>(side) * side, 1);
		}
		const std::span<const uint8_t> blocks = none ? std::span<const uint8_t> {} : std::span<const uint8_t>(drawn);
		land_light::StampedCellsKept(cells, blocks, kept, marked, whole);
		std::vector<uint8_t> fresh;
		land_light::StampedCellsInto(cells, blocks, fresh);
		ASSERT_EQ(kept, fresh) << "frame " << frame;
		// the drawn entries in entry order: the same marks, and only those entries walked
		std::vector<uint16_t> slots;
		for (size_t slot = 0; slot < blocks.size(); ++slot)
		{
			if (blocks[slot] != 0)
			{
				slots.push_back(static_cast<uint16_t>(slot));
			}
		}
		size_t walked = 0;
		land_light::StampedCellsKept(cells, blocks, keptBySlots, markedBySlots, wholeBySlots, slots, &walked);
		ASSERT_EQ(keptBySlots, fresh) << "frame " << frame;
		if (!blocks.empty() && !slots.empty())
		{
			EXPECT_EQ(walked, slots.size()) << "frame " << frame;
		}
	}
}

// A stamp over undrawn blocks only writes no cell: the stamps skipped by StampMeetsDrawnBlocks leave the cells as every
// stamp applied leaves them
TEST(LandLight, AStampOverUndrawnBlocksOnlyIsSkippedWithTheSameCells)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(129, 129); // blocks 0..7 each way
	cells.cells.assign(129 * 129, 0xC8000000u);
	cells.covered.assign(129 * 129, 1);
	std::array<uint8_t, 32 * 32> drawn {};
	std::mt19937 random(20261217u); // the test's own sequence, not the game's
	for (int x = 0; x < 8; ++x)
	{
		for (int z = 0; z < 8; ++z)
		{
			const auto slot = static_cast<size_t>(x) * 32 + static_cast<size_t>(z);
			cells.blocks.at(slot) = 1;
			drawn.at(slot) = (random() % 4 == 0) ? 1 : 0;
		}
	}
	std::vector<uint8_t> stamped;
	land_light::StampedCellsInto(cells, drawn, stamped);
	std::vector<uint8_t> texels(40 * 40);
	for (auto& texel : texels)
	{
		texel = static_cast<uint8_t>(random() % 256);
	}
	auto every = cells.cells;
	auto skipping = cells.cells;
	int skipped = 0;
	for (int i = 0; i < 400; ++i)
	{
		land_light::Stamp shadow;
		shadow.position =
		    glm::vec3(static_cast<float>(random() % 1500) - 100.0f, 0.0f, static_cast<float>(random() % 1500) - 100.0f);
		shadow.texels = texels.data();
		shadow.pitch = 40;
		shadow.alpha = static_cast<int>(random() % 256);
		shadow.mode = 2;
		land_light::ApplyStamp(shadow, cells.firstCell, cells.size, stamped, every);
		if (land_light::StampMeetsDrawnBlocks(shadow, cells, drawn))
		{
			land_light::ApplyStamp(shadow, cells.firstCell, cells.size, stamped, skipping);
		}
		else
		{
			++skipped;
		}
	}
	EXPECT_EQ(skipping, every);
	EXPECT_GT(skipped, 0);
	// no drawn list: every stamp may write
	land_light::Stamp any;
	any.position = glm::vec3(5000.0f, 0.0f, 5000.0f);
	any.texels = texels.data();
	any.pitch = 40;
	EXPECT_TRUE(land_light::StampMeetsDrawnBlocks(any, cells, {}));
}

// Off the map or with its first cell in a missing block a row takes the full light, as land_light::At gives it, not the
// neighbouring blocks' cells: its bilinear or cell-shifted mode becomes the full light, its haze kept
TEST(LandLight, OffTheLandARowTakesTheFullLight)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(40, 40);
	cells.cells.assign(40 * 40, 0x10000000u);
	cells.covered.assign(40 * 40, 0);
	for (int x = 0; x <= 16; ++x)
	{
		for (int z = 0; z <= 16; ++z)
		{
			cells.covered.at(static_cast<size_t>(z) * 40 + static_cast<size_t>(x)) = 1;
		}
	}
	cells.blocks[0] = 1; // block (0, 0) alone
	for (const auto xz : {glm::vec2(5.0f, 5.0f), glm::vec2(-5.0f, 5.0f), glm::vec2(159.0f, 100.0f), glm::vec2(165.0f, 5.0f),
	                      glm::vec2(5.0f, 170.0f), glm::vec2(-15.0f, 5.0f), glm::vec2(5200.0f, 5.0f)})
	{
		EXPECT_EQ(land_light::FullLightAt(cells.blocksASide, cells.blocks, xz), !land_light::OnTheMap(cells, xz))
		    << xz.x << ", " << xz.y;
	}
	EXPECT_FALSE(land_light::FullLightAt(cells.blocksASide, cells.blocks, glm::vec2(5.0f, 5.0f)));
	EXPECT_TRUE(land_light::FullLightAt(cells.blocksASide, cells.blocks, glm::vec2(165.0f, 5.0f)));
	EXPECT_TRUE(land_light::FullLightAt(cells.blocksASide, cells.blocks, glm::vec2(5200.0f, 5.0f)));
	// with no table, the full light everywhere
	EXPECT_TRUE(land_light::FullLightAt(32, {}, glm::vec2(5.0f, 5.0f)));
	// where it is the full light, At gives table[255] and specular 0xFF000000: the Full mode's
	LandLightTable table;
	const auto off = land_light::At(cells, table, glm::vec2(165.0f, 5.0f));
	EXPECT_EQ(off.diffuse, land_light::FullLight(table));
	EXPECT_EQ(off.specular, 0xFF000000u);
	using land_light::ObjectMode;
	const auto expect = [](land_light::ObjectLight light, ObjectMode mode, bool haze) {
		EXPECT_EQ(light.mode, mode);
		EXPECT_EQ(light.haze, haze);
	};
	expect(land_light::AtItsPlace({ObjectMode::Bilinear, true}, true), ObjectMode::Full, true);
	expect(land_light::AtItsPlace({ObjectMode::Bilinear, false}, true), ObjectMode::Full, false);
	expect(land_light::AtItsPlace({ObjectMode::CellShift, true}, true), ObjectMode::Full, true);
	// the cell alone already reads no block there as the full light
	expect(land_light::AtItsPlace({ObjectMode::Cell, false}, true), ObjectMode::Cell, false);
	expect(land_light::AtItsPlace({ObjectMode::Full, false}, true), ObjectMode::Full, false);
	expect(land_light::AtItsPlace({ObjectMode::Bilinear, true}, false), ObjectMode::Bilinear, true);
}

// A mesh atom drawn with the land's colour takes its own light, whatever else its mesh draws: a particle's the bilinear
// light with the haze, as its own draw combines its colour with the land's at its place, and an object's ghost the light
// its object was drawn with; off the map or with its first cell in a missing block the full light, as the original's
// sampler gives it, the haze kept. Drawn with a colour of its own, it takes no land light
TEST(LandLight, ALandColouredAtomTakesItsOwnLight)
{
	using land_light::ObjectMode;
	const auto on = land_light::AtomRowLight(true, false, 0);
	ASSERT_TRUE(on.has_value());
	EXPECT_EQ(on->mode, ObjectMode::Bilinear);
	EXPECT_TRUE(on->haze);
	EXPECT_EQ(land_light::RowLightCode(*on), 1u);
	const auto off = land_light::AtomRowLight(true, true, 0);
	ASSERT_TRUE(off.has_value());
	EXPECT_EQ(off->mode, ObjectMode::Full);
	EXPECT_TRUE(off->haze);
	EXPECT_EQ(land_light::RowLightCode(*off), 7u);
	// a ghost of a tree (the cell-shifted light with the haze) and of a worship site (its cell, no haze)
	const auto tree = land_light::AtomRowLight(true, false, land_light::RowLightCode({ObjectMode::CellShift, true}));
	ASSERT_TRUE(tree.has_value());
	EXPECT_EQ(tree->mode, ObjectMode::CellShift);
	EXPECT_TRUE(tree->haze);
	const auto site = land_light::AtomRowLight(true, true, land_light::RowLightCode({ObjectMode::Cell, false}));
	ASSERT_TRUE(site.has_value());
	EXPECT_EQ(site->mode, ObjectMode::Cell);
	EXPECT_FALSE(site->haze);
	// what vs_object then takes for the row: its own light, whatever the draw's
	const auto resolved = land_light::ResolveObjectLight(land_light::DrawLightField(false, {ObjectMode::Cell, false}),
	                                                     land_light::RowLightCode(*on));
	EXPECT_EQ(resolved.mode, ObjectMode::Bilinear);
	EXPECT_TRUE(resolved.haze);
	// with its own colour, nothing
	EXPECT_FALSE(land_light::AtomRowLight(false, true, 0).has_value());
	EXPECT_FALSE(land_light::AtomRowLight(false, false, 0).has_value());
}

// a shadow stamp: luminosity = min(luminosity, max(0x30, 255 - (255 - r) alpha / 255)); a light stamp adds, capped
TEST(LandLight, Stamps)
{
	std::vector<uint8_t> covered(16 * 16, 1);
	std::vector<uint32_t> dwords(16 * 16, 0xC8000000u);
	std::vector<uint8_t> black(4 * 4, 0);
	land_light::Stamp shadow;
	shadow.position = glm::vec3(0.0f);
	shadow.texels = black.data();
	shadow.pitch = 4;
	shadow.alpha = 255;
	shadow.mode = 2;
	land_light::ApplyStamp(shadow, glm::ivec2(0), glm::ivec2(16), covered, dwords);
	EXPECT_EQ(dwords[0] >> 24, 0x30u);
	EXPECT_EQ(dwords[3] >> 24, 0xC8u); // only pitch - 1 cells along each axis
	std::vector<uint8_t> red(4 * 4 * 3, 0);
	for (size_t i = 0; i < red.size(); i += 3)
	{
		red[i] = 200;
	}
	land_light::Stamp light = shadow;
	light.texels = red.data();
	light.mode = 1;
	land_light::ApplyStamp(light, glm::ivec2(0), glm::ivec2(16), covered, dwords);
	land_light::ApplyStamp(light, glm::ivec2(0), glm::ivec2(16), covered, dwords);
	EXPECT_EQ((dwords[0] >> 16) & 0xFFu, 0xFFu); // texel R into the D3DCOLOR's red, 200 + 200 capped
	EXPECT_EQ(dwords[0] & 0xFFFFu, 0u);
	// AddStamp: centred by (pitch - 1) x 5, alpha x 255 clamped
	land_light::ClearStamps();
	ASSERT_TRUE(land_light::AddStamp(glm::vec3(100.0f, 0.0f, 100.0f), red.data(), 4, true, 2.0f, 1));
	EXPECT_FLOAT_EQ(land_light::GetStamps()[0].position.x, 85.0f);
	EXPECT_EQ(land_light::GetStamps()[0].alpha, 255);
	land_light::ClearStamps();
}

// The stamps applied in bands of the cells' rows on a pool leave every cell's bytes as one pass over the stamps in
// their order does, with 1, 2 or 3 lanes: light (added or kept brighter) and shadow stamps of many sizes overlapping
// across the bands' edges, over cells some not stamped this frame
TEST(LandLight, StampsInBandsAreTheOnePass)
{
	std::mt19937 random(20261218u);
	const glm::ivec2 first(3, 5);
	const glm::ivec2 size(40, 70);
	const auto cellCount = static_cast<size_t>(size.x) * static_cast<size_t>(size.y);
	std::vector<uint8_t> covered(cellCount);
	std::vector<uint32_t> start(cellCount);
	for (size_t i = 0; i < cellCount; ++i)
	{
		covered[i] = random() % 5 != 0 ? 1 : 0;
		start[i] = random();
	}
	std::vector<std::vector<uint8_t>> texels;
	std::vector<land_light::Stamp> stamps;
	for (int n = 0; n < 60; ++n)
	{
		land_light::Stamp stamp;
		stamp.mode = random() % 2 == 0 ? 1 : 2;
		stamp.pitch = 2 + static_cast<int>(random() % 40);
		const size_t bpp = stamp.mode == 1 ? 3 : 1;
		auto& bytes = texels.emplace_back(static_cast<size_t>(stamp.pitch) * static_cast<size_t>(stamp.pitch) * bpp);
		std::ranges::generate(bytes, [&random]() { return static_cast<uint8_t>(random()); });
		stamp.texels = bytes.data();
		stamp.alpha = static_cast<int>(random() % 256);
		stamp.keepBrighter = static_cast<int>(random() % 2);
		// over the window and past its edges, at a fraction of a cell
		stamp.position = glm::vec3(static_cast<float>(random() % 520) - 30.0f + 0.37f, 0.0f,
		                           static_cast<float>(random() % 820) - 30.0f + 0.81f);
		stamps.push_back(stamp);
	}
	std::vector<const land_light::Stamp*> order;
	for (const auto& stamp : stamps)
	{
		order.push_back(&stamp);
	}
	auto onePass = start;
	for (const auto& stamp : stamps)
	{
		land_light::ApplyStamp(stamp, first, size, covered, onePass);
	}
	ASSERT_NE(onePass, start);
	for (const size_t threads : {0u, 1u, 2u})
	{
		WorkerPool pool(threads);
		auto banded = start;
		land_light::ApplyStampsInBands(order, first, size, covered, banded, &pool);
		EXPECT_EQ(banded, onePass) << pool.GetLaneCount() << " lanes";
	}
	auto serial = start;
	land_light::ApplyStampsInBands(order, first, size, covered, serial, nullptr);
	EXPECT_EQ(serial, onePass);
}

// the texel rows run along x and the bytes along z (sclouds.raw is read
// transposed against an image[z][x] layout); with the weights 0 (frac just under 1) each cell takes its own texel
TEST(LandLight, StampLayout)
{
	std::vector<uint8_t> covered(16 * 16, 1);
	std::vector<uint32_t> dwords(16 * 16, 0xFF000000u);
	// 3 x 3 grey, t(i, j) at i x 3 + j: t(1, 0) = 100 (one step along x), t(0, 1) = 200 (one step along z)
	std::vector<uint8_t> texels(3 * 3, 255);
	texels[1 * 3 + 0] = 100;
	texels[0 * 3 + 1] = 200;
	land_light::Stamp stamp;
	stamp.position = glm::vec3(9.99f, 0.0f, 9.99f); // cell 0, rounded(255 - 0.999 x 255) = 0
	stamp.texels = texels.data();
	stamp.pitch = 3;
	stamp.alpha = 255;
	stamp.mode = 2;
	land_light::ApplyStamp(stamp, glm::ivec2(0), glm::ivec2(16), covered, dwords);
	// index z x 16 + x
	EXPECT_EQ(dwords[0 * 16 + 1] >> 24, 100u); // cell (x 1, z 0) takes t(1, 0)
	EXPECT_EQ(dwords[1 * 16 + 0] >> 24, 200u); // cell (x 0, z 1) takes t(0, 1)
	EXPECT_EQ(dwords[0] >> 24, 255u);
	EXPECT_EQ(dwords[2] >> 24, 255u); // pitch - 1 = 2 cells
}

// the stamp's cells by the per-cell tests it was written with (each cell checked against the map and the window): the
// clipped ranges give the same cells, bit for bit, over random stamps, windows and coverings
namespace
{
void StampByCellTests(const land_light::Stamp& stamp, glm::ivec2 firstCell, glm::ivec2 size,
                      const std::vector<uint8_t>& covered, std::vector<uint32_t>& cells)
{
	const int bpp = stamp.mode == 1 ? 3 : 1;
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int count = stamp.pitch - 1;
	const auto texel = [&](int i, int j, int c) { return static_cast<int>(stamp.texels[((i * stamp.pitch) + j) * bpp + c]); };
	const auto lerp = [](int a, int b, int w) { return a + (((b - a) * w) >> 8); };
	for (int i = 0; i < count; ++i)
	{
		for (int j = 0; j < count; ++j)
		{
			const int cx = placement.cell.x + i;
			const int cz = placement.cell.y + j;
			if (cx < 0 || cx >= 0x200 || cz < 0 || cz >= 0x200)
			{
				continue;
			}
			const glm::ivec2 local = glm::ivec2(cx, cz) - firstCell;
			if (local.x < 0 || local.y < 0 || local.x >= size.x || local.y >= size.y)
			{
				continue;
			}
			const auto index = static_cast<size_t>(local.y) * static_cast<size_t>(size.x) + static_cast<size_t>(local.x);
			if (covered.at(index) == 0)
			{
				continue;
			}
			auto& cell = cells.at(index);
			const auto bilinear = [&](int c) {
				const int r1 = lerp(texel(i, j, c), texel(i, j + 1, c), placement.weight.y);
				const int r2 = lerp(texel(i + 1, j, c), texel(i + 1, j + 1, c), placement.weight.y);
				return lerp(r1, r2, placement.weight.x) & 0xFF;
			};
			if (stamp.mode == 2)
			{
				int v = 255 - static_cast<int>((static_cast<uint32_t>(255 - bilinear(0)) * static_cast<uint32_t>(stamp.alpha)) /
				                               255u);
				v = std::max(v, 0x30);
				if (v < static_cast<int>(cell >> 24u))
				{
					cell = (cell & 0x00FFFFFFu) | static_cast<uint32_t>(v) << 24u;
				}
				continue;
			}
			for (int c = 0; c < 3; ++c)
			{
				const auto v =
				    static_cast<int>((static_cast<uint32_t>(bilinear(c)) * static_cast<uint32_t>(stamp.alpha)) / 255u);
				const uint32_t shift = static_cast<uint32_t>(2 - c) * 8u;
				const auto old = static_cast<int>((cell >> shift) & 0xFFu);
				const int value = stamp.keepBrighter != 0 ? std::max(old, v) : std::min(old + v, 255);
				cell = (cell & ~(0xFFu << shift)) | static_cast<uint32_t>(value) << shift;
			}
		}
	}
}
} // namespace

TEST(LandLight, StampRangesMatchCellTests)
{
	std::mt19937 random(20261215u);
	const auto in = [&random](int low, int high) { return std::uniform_int_distribution<int>(low, high)(random); };
	for (int run = 0; run < 400; ++run)
	{
		const glm::ivec2 firstCell(in(-8, 0x200), in(-8, 0x200));
		const glm::ivec2 size(in(1, 48), in(1, 48));
		std::vector<uint8_t> covered(static_cast<size_t>(size.x * size.y));
		std::vector<uint32_t> cells(covered.size());
		for (size_t k = 0; k < covered.size(); ++k)
		{
			covered[k] = static_cast<uint8_t>(in(0, 3) != 0 ? 1 : 0);
			cells[k] = static_cast<uint32_t>(random());
		}
		land_light::Stamp stamp;
		stamp.mode = in(1, 2);
		stamp.pitch = in(2, 20);
		stamp.alpha = in(0, 255);
		stamp.keepBrighter = in(0, 1);
		// anywhere around the window, the map's edges included
		stamp.position = glm::vec3(
		    static_cast<float>(firstCell.x + in(-24, size.x + 4)) * 10.0f + static_cast<float>(in(0, 99)) / 10.0f, 0.0f,
		    static_cast<float>(firstCell.y + in(-24, size.y + 4)) * 10.0f + static_cast<float>(in(0, 99)) / 10.0f);
		std::vector<uint8_t> texels(static_cast<size_t>(stamp.pitch * stamp.pitch * (stamp.mode == 1 ? 3 : 1)));
		for (auto& t : texels)
		{
			t = static_cast<uint8_t>(in(0, 255));
		}
		stamp.texels = texels.data();
		auto expected = cells;
		StampByCellTests(stamp, firstCell, size, covered, expected);
		land_light::ApplyStamp(stamp, firstCell, size, covered, cells);
		ASSERT_EQ(cells, expected) << "run " << run;
	}
}

// one stamp per light map atom and frame (+ (10, 0, 10), centred,
// mode 1 for 3 bytes per texel); other atoms none
TEST(LandLight, LightMapAtomsStampOnce)
{
	land_light::ClearStamps();
	particles::LightMapCreator lightMap;
	auto bitmap = std::make_shared<psys::StackedBitmap>();
	bitmap->pitch = 5;
	bitmap->frames = 1;
	bitmap->channels = 3;
	bitmap->data.assign(5 * 5 * 3, 100);
	lightMap.bitmap = bitmap;
	lightMap.numFrames = 1;
	particles::LightMapCreator noBitmap;
	particles::manager::Drawable drawable;
	drawable.atoms.push_back(
	    {&lightMap, glm::vec3(100.0f, 5.0f, 200.0f), glm::mat3(1.0f), 1.0f, 1.0f, 255.0f, 0.0f, {}, 0, nullptr});
	drawable.atoms.push_back(
	    {&lightMap, glm::vec3(300.0f, 5.0f, 200.0f), glm::mat3(1.0f), 1.0f, 1.0f, 51.0f, 0.0f, {}, 0, nullptr});
	drawable.atoms.push_back({&noBitmap, glm::vec3(0.0f), glm::mat3(1.0f), 1.0f, 1.0f, 255.0f, 0.0f, {}, 0, nullptr});
	EXPECT_EQ(particles::light_map_atoms::Stamp({drawable}), 2);
	const auto& stamps = land_light::GetStamps();
	ASSERT_EQ(stamps.size(), 2u);
	EXPECT_FLOAT_EQ(stamps[0].position.x, 100.0f + 10.0f - 20.0f);
	EXPECT_FLOAT_EQ(stamps[0].position.z, 200.0f + 10.0f - 20.0f);
	EXPECT_EQ(stamps[0].mode, 1);
	EXPECT_EQ(stamps[0].alpha, 255);
	EXPECT_EQ(stamps[1].alpha, 51);
	// once a frame: a second SubmitFrame before ClearStamps adds nothing (no effects run here either way)
	const auto frame = land_light::StampFrame();
	particles::light_map_atoms::SubmitFrame();
	particles::light_map_atoms::SubmitFrame();
	EXPECT_EQ(land_light::GetStamps().size(), 2u);
	land_light::ClearStamps();
	EXPECT_EQ(land_light::StampFrame(), frame + 1);
}

// The hand's rows go to the GPU with no place of their own: its draw names its CPU row's place for the land light, the
// haze and the snow (w 1); any other draw names none (w 0), and its rows' own places are taken
TEST(LandLightOrigin, TheHandTakesItsRowsPlaceAndEveryOtherDrawNone)
{
	glm::mat4 row(2.0f);
	row[3] = glm::vec4(1234.5f, 67.25f, 2345.75f, 1.0f);
	EXPECT_EQ(land_light::LandLightOrigin(row, true), glm::vec4(1234.5f, 67.25f, 2345.75f, 1.0f));
	EXPECT_EQ(land_light::LandLightOrigin(row, false), glm::vec4(0.0f));
	EXPECT_EQ(land_light::LandLightOrigin(glm::mat4(1.0f), false), glm::vec4(0.0f));
}

// The one-shot orb's draw moves its matrix to its box centre pulled towards the camera by its radius, and takes its
// land light and haze there: a draw with a point of its own names it (w 1), whatever its row's place
TEST(LandLightOrigin, ADrawWithALightPointOfItsOwnTakesItThere)
{
	glm::mat4 row(1.0f);
	row[3] = glm::vec4(100.0f, 20.0f, 300.0f, 1.0f);
	const glm::vec3 point(101.5f, 22.25f, 298.75f);
	EXPECT_EQ(land_light::LandLightOrigin(row, false, point), glm::vec4(101.5f, 22.25f, 298.75f, 1.0f));
	EXPECT_EQ(land_light::LandLightOrigin(row, false, std::nullopt), glm::vec4(0.0f));
}

namespace
{
/// Blocks (0, 0) and (1, 0): cells x 0..32, z 0..16, the edge x 16 held by both; the drawn copies luminosity 100, the
/// undrawn ones 200, the blue of their colour the same, block (0, 0) drawn
land_light::Cells TwoBlocksApart()
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(33, 17);
	cells.cells.assign(33 * 17, 100u << 24u | 100u);
	cells.undrawn.assign(33 * 17, 200u << 24u | 200u);
	cells.covered.assign(33 * 17, 1);
	cells.blocks[0] = 1;
	cells.blocks[32] = 1;
	cells.drawn.assign(32 * 32, 0);
	cells.drawn[0] = 1;
	return cells;
}
} // namespace

// A model's light reads its four cells through the block of the first one: from the drawn block (0, 0) the edge x 16
// is that block's stamped copy, from the undrawn block (1, 0) the same cell is that block's own copy
TEST(LandLight, AModelReadsTheEdgeCellsThroughItsFirstCellsBlock)
{
	const auto cells = TwoBlocksApart();
	uint32_t dword = 0;
	ASSERT_TRUE(land_light::CellIn(cells, {0, 0}, {16, 4}, dword));
	EXPECT_EQ(dword >> 24u, 100u);
	ASSERT_TRUE(land_light::CellIn(cells, {1, 0}, {16, 4}, dword));
	EXPECT_EQ(dword >> 24u, 200u);
	// a cell outside the block's 17 x 17 is not its
	EXPECT_FALSE(land_light::CellIn(cells, {0, 0}, {17, 4}, dword));
	EXPECT_FALSE(land_light::CellIn(cells, {1, 0}, {15, 4}, dword));
	// the cell's own read is its own block's, (1, 0)
	ASSERT_TRUE(land_light::CellAt(cells, {16, 4}, dword));
	EXPECT_EQ(dword >> 24u, 200u);
	// the specular is the lerp of the four colours: x 159.99 in cell 15 (block 0, drawn) reads its copy of the edge,
	// 100 throughout; x 160.5 in cell 16 (block 1, not drawn) reads block 1's, 200
	LandLightTable table;
	EXPECT_EQ(land_light::At(cells, table, {159.99f, 45.0f}).specular & 0xFFu, 100u);
	EXPECT_EQ(land_light::At(cells, table, {160.5f, 45.0f}).specular & 0xFFu, 200u);
	EXPECT_EQ(land_light::AtCell(cells, table, {16, 4}).specular & 0xFFu, 200u);
	EXPECT_EQ(land_light::AtCell(cells, table, {15, 4}).specular & 0xFFu, 100u);
	// no drawn blocks given: every block is drawn
	auto all = cells;
	all.drawn.clear();
	EXPECT_EQ(land_light::At(all, table, {160.5f, 45.0f}).specular & 0xFFu, 100u);
}

// A cell's copies: its own block's first, then the block before it along z, along x and both; the readout counts the
// cells whose drawn and undrawn copies differ
TEST(LandLight, ACellOnTheEdgeHasACopyInEachBlockAroundIt)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(0);
	cells.size = glm::ivec2(33, 33);
	cells.cells.assign(33 * 33, 100u << 24u);
	cells.undrawn = cells.cells;
	cells.covered.assign(33 * 33, 1);
	for (const size_t slot : {0u, 1u, 32u, 33u})
	{
		cells.blocks.at(slot) = 1;
	}
	cells.drawn.assign(32 * 32, 0);
	cells.drawn[33] = 1; // block (1, 1)
	const auto copies = land_light::CopiesOf(cells, {16, 16});
	ASSERT_EQ(copies.size(), 4u);
	EXPECT_EQ(copies[0].block, glm::ivec2(1, 1));
	EXPECT_TRUE(copies[0].drawn);
	EXPECT_EQ(copies[1].block, glm::ivec2(1, 0));
	EXPECT_EQ(copies[2].block, glm::ivec2(0, 1));
	EXPECT_EQ(copies[3].block, glm::ivec2(0, 0));
	EXPECT_FALSE(copies[3].drawn);
	EXPECT_EQ(land_light::CopiesOf(cells, {5, 5}).size(), 1u);
	EXPECT_EQ(land_light::CopiesOf(cells, {16, 5}).size(), 2u);
	EXPECT_EQ(land_light::SplitCells(cells), 0u);
	// a stamp in the drawn copies of the corner and of an inner cell of the drawn block
	cells.cells.at(16 * 33 + 16) = 50u << 24u;
	cells.cells.at(20 * 33 + 20) = 50u << 24u;
	EXPECT_EQ(land_light::SplitCells(cells), 1u);
}

// The shaders' cells: each block's 17 x 17 copies side by side, block (x, z) from texel (17 x, 17 z), rows along z,
// each copy of its block's kind; a missing block's colour 0 and luminosity 255
TEST(LandLight, TheShadersCellsAreEachBlocksOwnCopies)
{
	const auto cells = TwoBlocksApart();
	const auto texels = land_light::TexelsOf(cells);
	constexpr auto k_Side = static_cast<size_t>(land_light::k_BlockCopiesSide);
	ASSERT_EQ(texels.size(), k_Side * k_Side * 4);
	const auto luminosity = [&texels](size_t u, size_t v) { return texels.at((v * k_Side + u) * 4 + 3); };
	EXPECT_EQ(luminosity(16, 4), 100u); // block (0, 0)'s copy of the edge x 16
	EXPECT_EQ(luminosity(17, 4), 200u); // block (1, 0)'s copy of the same cell
	EXPECT_EQ(luminosity(17 + 16, 4), 200u);
	EXPECT_EQ(luminosity(2 * 17, 4), 255u); // block (2, 0) does not exist
}

// The texels written into a buffer kept between frames are TexelsOf's, byte for byte: blocks drawn and not, missing
// blocks, cells off the map and cells no block covers, whatever the buffer held before
TEST(LandLight, TheTexelsWrittenInPlaceAreTheShadersCells)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(-3, 5);
	cells.size = glm::ivec2(300, 260);
	const auto count = static_cast<size_t>(cells.size.x) * static_cast<size_t>(cells.size.y);
	cells.cells.resize(count);
	cells.undrawn.resize(count);
	cells.covered.resize(count);
	uint32_t hash = 2166136261U;
	const auto next = [&hash]() {
		hash = (hash ^ 0x9E3779B9U) * 16777619U;
		hash ^= hash >> 15U;
		return hash;
	};
	for (size_t i = 0; i < count; ++i)
	{
		cells.cells[i] = next();
		cells.undrawn[i] = (i % 7) == 0 ? next() : cells.cells[i];
		cells.covered[i] = static_cast<uint8_t>((next() % 11) == 0 ? 0 : 1);
	}
	for (size_t slot = 0; slot < cells.blocks.size(); ++slot)
	{
		cells.blocks.at(slot) = static_cast<uint8_t>((slot % 5) == 3 ? 0 : 1);
	}
	cells.drawn.assign(32 * 32, 0);
	for (size_t slot = 0; slot < cells.drawn.size(); slot += 3)
	{
		cells.drawn[slot] = 1;
	}
	std::vector<uint8_t> written(17, 0xAB);
	land_light::WriteTexels(cells, written);
	EXPECT_EQ(written, land_light::TexelsOf(cells));
	// again into the same buffer, with every block drawn and fewer undrawn copies than cells
	cells.drawn.clear();
	cells.undrawn.resize(count / 2);
	land_light::WriteTexels(cells, written);
	EXPECT_EQ(written, land_light::TexelsOf(cells));
	cells.drawn.assign(32 * 32, 0);
	land_light::WriteTexels(cells, written);
	EXPECT_EQ(written, land_light::TexelsOf(cells));
}

// The texels written on any number of worker threads are the one thread's, byte for byte, and so is whether they
// differ from the previous ones: the same cells, and a cell changed in a row of each run
TEST(LandLight, TheTexelsWrittenOnAnyNumberOfThreadsAreTheOneThreads)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(-3, 5);
	cells.size = glm::ivec2(300, 260);
	const auto count = static_cast<size_t>(cells.size.x) * static_cast<size_t>(cells.size.y);
	cells.cells.resize(count);
	cells.undrawn.resize(count);
	cells.covered.resize(count);
	for (size_t i = 0; i < count; ++i)
	{
		cells.cells[i] = static_cast<uint32_t>(i * 2654435761U);
		cells.undrawn[i] = (i % 5) == 0 ? ~cells.cells[i] : cells.cells[i];
		cells.covered[i] = static_cast<uint8_t>((i % 13) == 0 ? 0 : 1);
	}
	for (size_t slot = 0; slot < cells.blocks.size(); ++slot)
	{
		cells.blocks.at(slot) = static_cast<uint8_t>((slot % 7) == 4 ? 0 : 1);
	}
	cells.drawn.assign(32 * 32, 0);
	for (size_t slot = 0; slot < cells.drawn.size(); slot += 2)
	{
		cells.drawn[slot] = 1;
	}
	std::vector<uint8_t> reference;
	EXPECT_TRUE(land_light::WriteTexels(cells, reference, {}, nullptr));
	// a pool with no thread of its own (the caller's alone), and with 1, 2 and 7 more
	for (const size_t threads : {size_t {0}, size_t {1}, size_t {2}, size_t {7}})
	{
		WorkerPool pool(threads);
		std::vector<uint8_t> written(5, 0xCD);
		EXPECT_TRUE(land_light::WriteTexels(cells, written, {}, &pool)) << threads;
		EXPECT_EQ(written, reference) << threads;
		EXPECT_FALSE(land_light::WriteTexels(cells, written, reference, &pool)) << threads;
		// a cell in each 32-row run of the window changed, one at a time
		for (int z = 0; z < cells.size.y; z += 29)
		{
			const auto index = (static_cast<size_t>(z) * static_cast<size_t>(cells.size.x)) + 120;
			cells.cells[index] ^= 0x00FF00FFU;
			std::vector<uint8_t> one;
			const bool oneDiffers = land_light::WriteTexels(cells, one, reference, nullptr);
			const bool manyDiffer = land_light::WriteTexels(cells, written, reference, &pool);
			EXPECT_EQ(written, one) << threads << " " << z;
			EXPECT_EQ(manyDiffer, oneDiffers) << threads << " " << z;
			cells.cells[index] ^= 0x00FF00FFU;
		}
	}
}

// Whether the texels written differ from the previous ones, found row by row as they are written, is whether the
// whole buffers differ: none before, the same cells again, one cell changed in the first, a middle and the last row,
// and a buffer of another size
TEST(LandLight, TheTexelsWrittenTellWhetherTheyDifferFromThePreviousOnes)
{
	land_light::Cells cells;
	cells.firstCell = glm::ivec2(-3, 5);
	cells.size = glm::ivec2(300, 260);
	const auto count = static_cast<size_t>(cells.size.x) * static_cast<size_t>(cells.size.y);
	cells.cells.resize(count);
	cells.undrawn.resize(count);
	cells.covered.assign(count, 1);
	for (size_t i = 0; i < count; ++i)
	{
		cells.cells[i] = static_cast<uint32_t>(i * 2654435761U);
		cells.undrawn[i] = cells.cells[i];
	}
	std::ranges::fill(cells.blocks, uint8_t {1});
	std::vector<uint8_t> previous;
	std::vector<uint8_t> written;
	EXPECT_TRUE(land_light::WriteTexels(cells, written, previous));
	previous = written;
	EXPECT_FALSE(land_light::WriteTexels(cells, written, previous));
	EXPECT_EQ(written, previous);
	// a cell of the first, a middle and the last texel row the window reaches (window z 0, 130 and 259)
	for (const int z : {0, 130, 259})
	{
		const auto index = (static_cast<size_t>(z) * static_cast<size_t>(cells.size.x)) + 50;
		cells.cells[index] ^= 0x01000000U;
		const bool differs = land_light::WriteTexels(cells, written, previous);
		EXPECT_EQ(differs, written != previous) << z;
		EXPECT_TRUE(differs) << z;
		cells.cells[index] ^= 0x01000000U;
		EXPECT_FALSE(land_light::WriteTexels(cells, written, previous)) << z;
	}
	const std::vector<uint8_t> shorter(previous.begin(), previous.end() - 4);
	EXPECT_TRUE(land_light::WriteTexels(cells, written, shorter));
}

// The night lights write every copy of a cell: the own block's decides the value, and each other copy takes it by its
// own test, so copies that agree keep agreeing and a dim light sets an unlit copy back to its own block's
TEST(NightLights, ALightWritesEveryCopyOfACellByItsOwnTest)
{
	// a bright light over lit land: both copies take it
	uint8_t own = 200;
	uint8_t other = 200;
	night_lights::LightCell(40, 255, 48, own, &other);
	EXPECT_EQ(own, 40);
	EXPECT_EQ(other, 40);
	// too dim for the own copy (40 <= 200 x 255 >> 8): the value is the own copy's byte, which a darker other copy
	// (a stamp's shadow in it, but lit land) takes
	own = 200;
	other = 60;
	night_lights::LightCell(40, 255, 255, own, &other);
	EXPECT_EQ(own, 200);
	EXPECT_EQ(other, 200);
	// an other copy already lit by a brighter light (under 48 and above the value) keeps its own
	own = 200;
	other = 45;
	night_lights::LightCell(40, 255, 48, own, &other);
	EXPECT_EQ(own, 40);
	EXPECT_EQ(other, 45);
	// agreeing copies under a dim light stay as they were
	own = 200;
	other = 200;
	night_lights::LightCell(10, 255, 255, own, &other);
	EXPECT_EQ(own, 200);
	EXPECT_EQ(other, 200);
}

namespace
{
// The stamps as the game applied them before it walked the cells along their rows (x outer, z inner), kept as the
// reference: the same placement, clipping and texel arithmetic, in the old order
void ReferenceApplyStamp(const land_light::Stamp& stamp, glm::ivec2 firstCell, glm::ivec2 size,
                         const std::vector<uint8_t>& covered, std::vector<uint32_t>& cells)
{
	constexpr int k_MapCells = 0x200;
	constexpr int k_ShadowFloor = 0x30;
	if ((stamp.mode != 1 && stamp.mode != 2) || stamp.texels == nullptr || stamp.pitch < 2)
	{
		return;
	}
	const auto placement = land_colour_stamps::Place(glm::vec2(stamp.position.x, stamp.position.z));
	const int ix = placement.cell.x;
	const int iz = placement.cell.y;
	const int count = stamp.pitch - 1;
	const int iFirst = std::max({0, -ix, firstCell.x - ix});
	const int iEnd = std::min({count, k_MapCells - ix, firstCell.x + size.x - ix});
	const int jFirst = std::max({0, -iz, firstCell.y - iz});
	const int jEnd = std::min({count, k_MapCells - iz, firstCell.y + size.y - iz});
	const glm::ivec2 origin = glm::ivec2(ix, iz) - firstCell;
	const glm::ivec2 weight = placement.weight;
	const size_t bpp = stamp.mode == 1 ? 3 : 1;
	const auto row = static_cast<size_t>(stamp.pitch) * bpp;
	const auto lerp = [](int a, int b, int w) { return a + (((b - a) * w) >> 8); };
	const auto alpha = static_cast<uint32_t>(stamp.alpha);
	for (int i = iFirst; i < iEnd; ++i)
	{
		const uint8_t* rowAt = stamp.texels + static_cast<size_t>(i) * row;
		const uint8_t* rowNext = rowAt + row;
		for (int j = jFirst; j < jEnd; ++j)
		{
			const auto index =
			    static_cast<size_t>(origin.y + j) * static_cast<size_t>(size.x) + static_cast<size_t>(origin.x + i);
			if (index >= cells.size() || index >= covered.size() || covered[index] == 0)
			{
				continue;
			}
			auto& cell = cells[index];
			const auto at = static_cast<size_t>(j) * bpp;
			const auto bilinear = [&](size_t c) {
				const int r1 = lerp(rowAt[at + c], rowAt[at + bpp + c], weight.y);
				const int r2 = lerp(rowNext[at + c], rowNext[at + bpp + c], weight.y);
				return lerp(r1, r2, weight.x) & 0xFF;
			};
			if (stamp.mode == 2)
			{
				const int r = bilinear(0);
				int v = 255 - static_cast<int>((static_cast<uint32_t>(255 - r) * alpha) / 255u);
				v = std::max(v, k_ShadowFloor);
				if (v < static_cast<int>(cell >> 24u))
				{
					cell = (cell & 0x00FFFFFFu) | static_cast<uint32_t>(v) << 24u;
				}
			}
			else
			{
				for (size_t c = 0; c < 3; ++c)
				{
					const int r = bilinear(c);
					const auto v = static_cast<int>((static_cast<uint32_t>(r) * alpha) / 255u);
					const uint32_t shift = static_cast<uint32_t>(2 - c) * 8u;
					const auto old = static_cast<int>((cell >> shift) & 0xFFu);
					const int value = stamp.keepBrighter != 0 ? std::max(old, v) : std::min(old + v, 255);
					cell = (cell & ~(0xFFu << shift)) | static_cast<uint32_t>(value) << shift;
				}
			}
		}
	}
}
} // namespace

// Each texel of a stamp's clipped range is a cell of its own (x = its first cell + i, z = its first cell + j, both
// inside the copies' window), so walking the cells along their rows gives every cell as the old order did: random
// light and shadow stamps, of the game's pitches from the smallest stamp it takes (2) to its largest (the lightning's
// 64, the clouds' 40) and larger, overlapping and clipped at every edge of the window and of the map, applied one
// after another to the same cells, leave them byte for byte as the reference's
TEST(LandLight, StampsWalkedAlongTheCellsRowsLeaveTheCellsAsTheOldOrder)
{
	std::mt19937 random(1216U);
	const auto upTo = [&random](int most) { return std::uniform_int_distribution<int>(0, most)(random); };
	for (const glm::ivec2 firstCell : {glm::ivec2(0), glm::ivec2(100, 37), glm::ivec2(480, 470)})
	{
		const glm::ivec2 size {upTo(60) + 20, upTo(60) + 20};
		std::vector<uint8_t> covered(static_cast<size_t>(size.x * size.y));
		std::vector<uint32_t> cells(covered.size());
		for (size_t i = 0; i < cells.size(); ++i)
		{
			covered[i] = static_cast<uint8_t>(upTo(5) != 0 ? 1 : 0);
			cells[i] = (static_cast<uint32_t>(upTo(255)) << 24u) | static_cast<uint32_t>(upTo(0xFFFFFF));
		}
		auto expected = cells;
		std::vector<std::vector<uint8_t>> texels;
		for (int s = 0; s < 60; ++s)
		{
			constexpr std::array k_Pitches {2, 3, 16, 40, 64, 128};
			land_light::Stamp stamp;
			stamp.pitch = k_Pitches.at(static_cast<size_t>(upTo(static_cast<int>(k_Pitches.size()) - 1)));
			stamp.mode = upTo(1) != 0 ? 1 : 2;
			stamp.keepBrighter = upTo(1);
			stamp.alpha = upTo(255);
			const size_t bpp = stamp.mode == 1 ? 3 : 1;
			auto& bytes = texels.emplace_back(static_cast<size_t>(stamp.pitch * stamp.pitch) * bpp);
			for (auto& byte : bytes)
			{
				byte = static_cast<uint8_t>(upTo(255));
			}
			stamp.texels = bytes.data();
			// anywhere about the window, its edges and the map's included, at any fraction of a cell
			const auto cellsAt = [&](int first, int span) {
				return static_cast<float>(first - stamp.pitch + upTo(span + 2 * stamp.pitch)) * 10.0f +
				       static_cast<float>(upTo(99)) * 0.1f;
			};
			stamp.position = glm::vec3(cellsAt(firstCell.x, size.x), 0.0f, cellsAt(firstCell.y, size.y));
			land_light::ApplyStamp(stamp, firstCell, size, covered, cells);
			ReferenceApplyStamp(stamp, firstCell, size, covered, expected);
			ASSERT_EQ(cells, expected) << "stamp " << s << " pitch " << stamp.pitch << " mode " << stamp.mode;
		}
	}
}

// On a land of 64 blocks a side the cells of a block past the 32nd are read and laid in the copies' texels as a block
// within 32 is: CellAt finds them, the texels are 64 x 17 a side with the block's at 17 x + i, 17 z + j, and the model
// light there is not the full light; on the original's 32-block table the same cells are off the map
TEST(LandLight, ABlockPastTheOriginals32IsReadOnABiggerLand)
{
	land_light::Cells cells;
	// the window of the block 40, 50 alone: cells 640..656 along x and 800..816 along z
	cells.firstCell = glm::ivec2(640, 800);
	cells.size = glm::ivec2(17, 17);
	cells.cells.assign(17 * 17, 0x80112233u);
	cells.covered.assign(17 * 17, 1);
	cells.blocksASide = 64;
	cells.blocks.assign(64 * 64, 0);
	cells.blocks.at(40 * 64 + 50) = 1;
	uint32_t dword = 0;
	ASSERT_TRUE(land_light::CellAt(cells, {645, 805}, dword));
	EXPECT_EQ(dword, 0x80112233u);
	// the texels: 1,088 a side, the block's copy of cell (645, 805) at texel (17 x 40 + 5, 17 x 50 + 5)
	const auto texels = land_light::TexelsOf(cells);
	constexpr size_t k_Side = 64 * 17;
	ASSERT_EQ(texels.size(), k_Side * k_Side * 4);
	const size_t at = ((static_cast<size_t>(17 * 50 + 5) * k_Side) + static_cast<size_t>(17 * 40 + 5)) * 4;
	EXPECT_EQ(texels[at + 0], 0x11);
	EXPECT_EQ(texels[at + 1], 0x22);
	EXPECT_EQ(texels[at + 2], 0x33);
	EXPECT_EQ(texels[at + 3], 0x80);
	// the texels written in place are the same bytes
	std::vector<uint8_t> written;
	land_light::WriteTexels(cells, written);
	EXPECT_EQ(written, texels);
	// the model light: there, not the full light; a block further along x (none): the full light
	EXPECT_FALSE(land_light::FullLightAt(cells.blocksASide, cells.blocks, glm::vec2(6455.0f, 8055.0f)));
	EXPECT_TRUE(land_light::FullLightAt(cells.blocksASide, cells.blocks, glm::vec2(6455.0f + 480.0f, 8055.0f)));
	// on the original's 32 x 32 table the cell is off the map
	land_light::Cells original = cells;
	original.blocksASide = 32;
	original.blocks.assign(32 * 32, 0);
	EXPECT_FALSE(land_light::CellAt(original, {645, 805}, dword));
	EXPECT_TRUE(land_light::FullLightAt(original.blocksASide, original.blocks, glm::vec2(6455.0f, 8055.0f)));
	EXPECT_EQ(land_light::TexelsOf(original).size(),
	          static_cast<size_t>(land_light::k_BlockCopiesSide) * land_light::k_BlockCopiesSide * 4);
}

// A program with u_landCellsSide that draws without having set it is told once (the shaders' default is the
// original's 32 blocks a side and 544 copies, wrong on a bigger land); one that sets it, or has none, is never told
TEST(LandLight, AProgramThatNeverSetsTheCellsSideIsToldOnce)
{
	using openblack::graphics::uniforms_must_set::Watch;
	std::vector<std::string_view> told;
	const auto tell = [&told](std::string_view name) { told.push_back(name); };
	Watch forgets;
	forgets.Has("u_cellMap", 3);
	forgets.Has("u_landCellsSide", 7);
	ASSERT_EQ(forgets.Watched(), 1u);
	forgets.Set(3);
	forgets.TellUnset(tell);
	forgets.TellUnset(tell);
	EXPECT_EQ(told, (std::vector<std::string_view> {"u_landCellsSide"}));
	told.clear();
	Watch sets;
	sets.Has("u_landCellsSide", 7);
	sets.Set(7);
	sets.TellUnset(tell);
	EXPECT_TRUE(told.empty());
	Watch without;
	without.Has("u_cellMap", 3);
	EXPECT_EQ(without.Watched(), 0u);
	without.TellUnset(tell);
	EXPECT_TRUE(told.empty());
}
