/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>

#include <algorithm>
#include <array>
#include <chrono>
#include <deque>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Engine/GpuCommands.h"
#include "Graphics/ModPlantsPass.h"

using namespace openblack::graphics::mod_plants_pass;

namespace
{
/// A grow that counts its calls and gives each cell one plant
struct Counting
{
	size_t calls {0};
	std::vector<PlacedPlant> operator()(glm::u16vec2 cell)
	{
		++calls;
		return {PlacedPlant {.kind = 0, .foot = {cell.x, 0.0f, cell.y, 1.0f}}};
	}
};
} // namespace

TEST(ModPlantsPass, TheCellsWithinADistanceAreThoseOfTheirCentresNearestFirst)
{
	const auto cells = CellsWithin({1905.0f, 2605.0f}, 10.0f);
	ASSERT_EQ(cells.size(), 5u);
	EXPECT_EQ(cells[0], glm::u16vec2(190, 260));
	EXPECT_EQ(cells[1], glm::u16vec2(190, 259));
	EXPECT_EQ(cells[2], glm::u16vec2(189, 260));
	EXPECT_TRUE(CellsWithin({5.0f, 5.0f}, 0.0f).empty());
	// on the map only
	for (const auto cell : CellsWithin({2.0f, 2.0f}, 30.0f))
	{
		EXPECT_LT(cell.x, 512);
		EXPECT_LT(cell.y, 512);
	}
}

// A frame's time for the making (a moving camera's remakes): past it, no more cells, but always one a frame
TEST(ModPlantsPass, ACellsMakingStopsAtItsFramesTimeAfterOneCell)
{
	PlantCache cache;
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	const View view {.distance = 30.0f, .density = 1.0f};
	const auto gone = std::chrono::steady_clock::now() - std::chrono::seconds(1);
	EXPECT_TRUE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call, gone));
	EXPECT_EQ(grow.calls, 1u);
	EXPECT_TRUE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call, gone));
	EXPECT_EQ(grow.calls, 2u);
	// with time to spare, up to its count
	EXPECT_TRUE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call, std::chrono::steady_clock::now() + std::chrono::hours(1)));
	EXPECT_EQ(grow.calls, 10u);
}

// A cell's making in parts across frames (its time run out after a few plants each): the cells kept the same as made
// in one part each, and a cell begun let go as it leaves the reach
TEST(ModPlantsPass, ACellMadeInPartsAcrossFramesKeepsThePlantsAndOrderOfOneMaking)
{
	const auto plantsOf = [](glm::u16vec2 cell) {
		std::vector<PlacedPlant> plants;
		for (uint32_t n = 0; n < 23; ++n)
		{
			const float hash = static_cast<float>(((cell.x * 131U) + (cell.y * 17U) + (n * 7919U)) % 1000U) / 1000.0f;
			plants.push_back(
			    {.kind = n % 3, .foot = {static_cast<float>(cell.x) * 10.0f + hash, 0.0f, 0.0f, 1.0f}, .pick = hash});
		}
		return plants;
	};
	size_t parts = 0;
	const PlantCache::GrowPart inParts = [&](glm::u16vec2 cell, size_t from, std::vector<PlacedPlant>& placed,
	                                         std::optional<std::chrono::steady_clock::time_point> until) {
		++parts;
		const auto all = plantsOf(cell);
		// four plants a part once the time has run out
		const size_t to =
		    until.has_value() && std::chrono::steady_clock::now() >= *until ? std::min(from + 4, all.size()) : all.size();
		placed.insert(placed.end(), all.begin() + static_cast<std::ptrdiff_t>(from),
		              all.begin() + static_cast<std::ptrdiff_t>(to));
		return to < all.size() ? std::optional<size_t> {to} : std::nullopt;
	};
	const View view {.distance = 30.0f, .density = 1.0f};
	const auto gone = std::chrono::steady_clock::now() - std::chrono::seconds(1);
	PlantCache split;
	// the first update begins a cell, keeping none yet
	EXPECT_FALSE(split.UpdateInParts({1000.0f, 1000.0f}, view, 7, 8, inParts, gone));
	EXPECT_TRUE(split.Making());
	EXPECT_TRUE(split.Cells().empty());
	size_t updates = 1;
	while (split.Cells().size() < CellsWithin({1000.0f, 1000.0f}, 30.0f).size())
	{
		split.UpdateInParts({1000.0f, 1000.0f}, view, 7, 8, inParts, gone);
		++updates;
	}
	EXPECT_FALSE(split.Making());
	// six parts a cell (23 plants, four a part)
	EXPECT_EQ(parts, split.Cells().size() * 6);
	EXPECT_EQ(updates, parts);
	PlantCache whole;
	while (whole.Update({1000.0f, 1000.0f}, view, 7, 100, plantsOf))
	{
	}
	ASSERT_EQ(split.Cells().size(), whole.Cells().size());
	for (const auto& [number, plants] : whole.Cells())
	{
		ASSERT_TRUE(split.Cells().contains(number));
		const auto& made = split.Cells().at(number);
		ASSERT_EQ(made.size(), plants.size());
		for (size_t i = 0; i < plants.size(); ++i)
		{
			EXPECT_EQ(made[i].kind, plants[i].kind);
			EXPECT_EQ(made[i].foot, plants[i].foot);
			EXPECT_EQ(made[i].pick, plants[i].pick);
		}
	}
	// a cell begun, then the camera gone far: let go, and none of it kept
	PlantCache far;
	far.UpdateInParts({1000.0f, 1000.0f}, view, 7, 8, inParts, gone);
	ASSERT_TRUE(far.Making());
	far.UpdateInParts({3000.0f, 3000.0f}, view, 7, 0, inParts, gone);
	EXPECT_FALSE(far.Making());
	EXPECT_TRUE(far.Cells().empty());
}

TEST(ModPlantsPass, ACellsPlantsAreMadeOnceAsItComesWithinReachAFewAFrame)
{
	PlantCache cache;
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	const View view {.distance = 30.0f, .density = 1.0f};
	const auto within = CellsWithin({1000.0f, 1000.0f}, 30.0f).size();
	EXPECT_TRUE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call));
	EXPECT_EQ(grow.calls, 8u);
	EXPECT_EQ(cache.Made(), 8u);
	// the rest on the next frames, then nothing more
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 8, call))
	{
	}
	EXPECT_EQ(grow.calls, within);
	EXPECT_EQ(cache.Cells().size(), within);
	EXPECT_FALSE(cache.Update({1000.0f, 1000.0f}, view, 7, 8, call));
	EXPECT_EQ(grow.calls, within);
	// a still camera: the token set once (from none), nothing dropped
	EXPECT_EQ(cache.TokenChanges(), 1u);
	EXPECT_EQ(cache.DensityChanges(), 1u);
	EXPECT_EQ(cache.Dropped(), 0u);
	// a step: the new ones made, the others kept, those now out of reach kept too within its margin, but not in reach
	const auto before = grow.calls;
	EXPECT_TRUE(cache.Update({1010.0f, 1000.0f}, view, 7, 100, call));
	EXPECT_LT(grow.calls - before, within);
	EXPECT_EQ(cache.Cells().size(), within + (grow.calls - before));
	EXPECT_EQ(cache.Dropped(), 0u);
	const auto reached = CellsWithin({1010.0f, 1000.0f}, 30.0f);
	const auto inReach =
	    std::ranges::count_if(cache.Cells(), [&cache](const auto& entry) { return cache.InReach(entry.first); });
	EXPECT_EQ(static_cast<size_t>(inReach), reached.size());
	// and back: nothing made again, nothing dropped
	const auto back = grow.calls;
	cache.Update({1000.0f, 1000.0f}, view, 7, 100, call);
	EXPECT_EQ(grow.calls, back);
	EXPECT_EQ(cache.Dropped(), 0u);
	// beyond the reach's margin (45 m): the cells left behind kept (a tile is made once), none of them in the kept reach,
	// and coming back makes none again
	cache.Update({1100.0f, 1000.0f}, view, 7, 1000, call);
	EXPECT_EQ(cache.Dropped(), 0u);
	size_t beyond = 0;
	for (const auto& [number, plants] : cache.Cells())
	{
		const glm::vec2 middle((static_cast<float>(number / 512U) + 0.5f) * 10.0f,
		                       (static_cast<float>(number % 512U) + 0.5f) * 10.0f);
		const bool near = glm::distance(middle, glm::vec2(1100.0f, 1000.0f)) <= 30.0f * k_KeptReach;
		EXPECT_EQ(cache.InKept(number), near) << number;
		beyond += near ? 0U : 1U;
	}
	EXPECT_GT(beyond, 0u);
	const auto there = grow.calls;
	cache.Update({1000.0f, 1000.0f}, view, 7, 1000, call);
	EXPECT_EQ(grow.calls, there);
	EXPECT_EQ(cache.TokenChanges(), 1u);
}

// Past the most kept, the cells beyond the kept reach are let go, the farthest first; those within it never
TEST(ModPlantsPass, PastTheMostKeptTheFarthestCellsAreLetGo)
{
	PlantCache cache;
	cache.SetMostKept(100);
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	const View view {.distance = 30.0f, .density = 1.0f};
	for (const float x : {1000.0f, 1200.0f, 1400.0f, 1600.0f})
	{
		while (cache.Update({x, 1000.0f}, view, 7, 1000, call))
		{
		}
	}
	// (the cells are let go as the camera next moves)
	cache.Update({1601.0f, 1000.0f}, view, 7, 0, call);
	EXPECT_EQ(cache.Cells().size(), 100u);
	EXPECT_GT(cache.Dropped(), 0u);
	const auto numberOf = [](glm::u16vec2 cell) { return (static_cast<uint32_t>(cell.x) * 512U) + cell.y; };
	// the first point's cells, the farthest, are the ones gone; the others' all kept
	size_t gone = 0;
	for (const auto cell : CellsWithin({1000.0f, 1000.0f}, 30.0f))
	{
		gone += cache.Cells().contains(numberOf(cell)) ? 0U : 1U;
	}
	EXPECT_EQ(gone, cache.Dropped());
	for (const float x : {1200.0f, 1400.0f, 1600.0f})
	{
		for (const auto cell : CellsWithin({x, 1000.0f}, 30.0f))
		{
			EXPECT_TRUE(cache.Cells().contains(numberOf(cell))) << x;
		}
	}
}

TEST(ModPlantsPass, AnotherLandOrKindsOrDensityMakesEveryCellAgain)
{
	PlantCache cache;
	Counting grow;
	const auto call = [&grow](glm::u16vec2 cell) { return grow(cell); };
	View view {.distance = 15.0f, .density = 1.0f};
	cache.Update({500.0f, 500.0f}, view, 1, 100, call);
	const auto first = grow.calls;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 2 * first);
	view.density = 0.5f;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 3 * first);
	// a farther distance only adds the cells come within it
	view.distance = 25.0f;
	cache.Update({500.0f, 500.0f}, view, 2, 100, call);
	EXPECT_EQ(grow.calls, 3 * first + (CellsWithin({500.0f, 500.0f}, 25.0f).size() - first));
	cache.Clear();
	EXPECT_TRUE(cache.Cells().empty());
	// the count of cells made is never counted back, a clear or a new land's making them all again included
	EXPECT_EQ(cache.Made(), grow.calls);
}

TEST(ModPlantsPass, AMeshPlantsRowTurnsAndScalesItToItsHeightAtItsFoot)
{
	const PlacedPlant plant {.kind = 0, .foot = {100.0f, 5.0f, 200.0f, 2.0f}, .turn = 0.25f};
	const auto row = MeshRowOf(plant, 0.5f);
	// four times the mesh's height, a quarter turn: x goes to -z
	EXPECT_NEAR(row[0].x, 0.0f, 1e-5f);
	EXPECT_NEAR(row[0].z, -4.0f, 1e-5f);
	EXPECT_FLOAT_EQ(row[1].y, 4.0f);
	EXPECT_NEAR(row[2].x, 4.0f, 1e-5f);
	EXPECT_EQ(row[3], glm::vec4(100.0f, 5.0f, 200.0f, 0.0f));
	// the land's light, no colour of its own, not faded
	EXPECT_EQ(row[4], glm::vec4(0.0f));
	EXPECT_FLOAT_EQ(row[0].w, 0.0f);
	EXPECT_FLOAT_EQ(MeshRowOf(plant, 0.0f)[1].y, 1.0f);
}

TEST(ModPlantsPass, TheMeshRowsKeptAreThoseWhosePickIsBelowTheirShareAsTheShaderReckonsIt)
{
	std::vector<std::array<glm::vec4, 5>> rows;
	for (const float pick : {0.1f, 0.4f, 0.6f, 0.9f})
	{
		PlacedPlant plant {.kind = 0, .foot = {100.0f, 0.0f, 100.0f, 1.0f}, .pick = pick};
		rows.push_back(MeshCellRowOf(plant, 1.0f));
	}
	// near the camera, all of the budget: every one
	EXPECT_EQ(KeptMeshRows(rows, {100.0f, 1.5f, 100.0f}, 60.0f, 1.0f, 0.0f), 4u);
	// half the budget: those picked below a half
	EXPECT_EQ(KeptMeshRows(rows, {100.0f, 1.5f, 100.0f}, 60.0f, 0.5f, 0.0f), 2u);
	// on a footprint: none, but all with the footprints left out
	auto onPrints = rows;
	for (auto& row : onPrints)
	{
		row[0].w = 0.0f;
		row[1].w = 0.0f;
	}
	EXPECT_EQ(KeptMeshRows(onPrints, {100.0f, 1.5f, 100.0f}, 60.0f, 1.0f, 0.0f), 0u);
	EXPECT_EQ(KeptMeshRows(onPrints, {100.0f, 1.5f, 100.0f}, 60.0f, 1.0f, 0.0f, false), 4u);
	// at the drawing distance, the meshes' far share of them
	const float far = DistanceShare(60.0f, 60.0f, true);
	const auto expected = static_cast<uint32_t>(
	    std::ranges::count_if(rows, [far](const std::array<glm::vec4, 5>& row) { return Drawn(row[3].w, far); }));
	EXPECT_EQ(KeptMeshRows(rows, {160.0f, 0.0f, 100.0f}, 60.0f, 1.0f, 0.0f), expected);
}

TEST(ModPlantsPass, TheBudgetCountsTheCellsSeenSoThreeTimesTheDensityDrawsThreeTimesThePlants)
{
	// four cells seen near the camera, each of a hundred sprites' planes
	std::vector<CellWeight> seen(4, CellWeight {.sprites = 100.0, .meshes = 0.0, .centre = {100.0f, 0.0f, 100.0f}});
	const glm::vec3 eye(100.0f, 2.0f, 100.0f);
	const double wanted = WantedOf(seen, eye, 60.0f);
	EXPECT_DOUBLE_EQ(wanted, 400.0);
	// three times the density: three times wanted, still within a budget of 2000, so all of them drawn
	for (auto& weight : seen)
	{
		weight.sprites *= 3.0;
	}
	EXPECT_DOUBLE_EQ(WantedOf(seen, eye, 60.0f), 3.0 * wanted);
	EXPECT_FLOAT_EQ(BudgetShare(WantedOf(seen, eye, 60.0f), 2000), 1.0f);
	// only the cells given count (the view's), so a wide reach behind the camera takes none of the budget; past it the
	// share thins them evenly
	EXPECT_FLOAT_EQ(BudgetShare(WantedOf(seen, eye, 60.0f), 600), 0.5f);
	EXPECT_DOUBLE_EQ(WantedOf({}, eye, 60.0f), 0.0);
}

TEST(ModPlantsPass, ABufferBgfxCannotMakeIsLoggedTheFirstTimeAndEvery256th)
{
	using openblack::engine::gpu::LogsOutOfHandles;
	EXPECT_FALSE(LogsOutOfHandles(0));
	EXPECT_TRUE(LogsOutOfHandles(1));
	EXPECT_FALSE(LogsOutOfHandles(2));
	EXPECT_FALSE(LogsOutOfHandles(255));
	EXPECT_TRUE(LogsOutOfHandles(256));
	EXPECT_TRUE(LogsOutOfHandles(512));
}

TEST(ModPlantsPass, TheSharedBuffersHandOutRangesFirstFitAndMergeThemBack)
{
	RowArena arena(100);
	// none for none, or more than a chunk
	EXPECT_FALSE(arena.Take(0).has_value());
	EXPECT_FALSE(arena.Take(101).has_value());
	EXPECT_EQ(arena.Chunks(), 0u);
	// one after the other in the first chunk
	const auto a = arena.Take(40);
	const auto b = arena.Take(30);
	ASSERT_TRUE(a.has_value() && b.has_value());
	EXPECT_EQ(*a, (RowSlot {.chunk = 0, .first = 0, .rows = 40}));
	EXPECT_EQ(*b, (RowSlot {.chunk = 0, .first = 40, .rows = 30}));
	// one that does not fit what is left opens a second chunk
	const auto c = arena.Take(50);
	ASSERT_TRUE(c.has_value());
	EXPECT_EQ(*c, (RowSlot {.chunk = 1, .first = 0, .rows = 50}));
	EXPECT_EQ(arena.Chunks(), 2u);
	// the first range given back is taken again first fit
	arena.Give(*a);
	EXPECT_EQ(arena.FreeIn(0), 70u);
	const auto d = arena.Take(20);
	ASSERT_TRUE(d.has_value());
	EXPECT_EQ(*d, (RowSlot {.chunk = 0, .first = 0, .rows = 20}));
	// giving everything back merges the ranges: the whole chunk free again, one range of 100
	arena.Give(*b);
	arena.Give(*d);
	EXPECT_EQ(arena.FreeIn(0), 100u);
	const auto whole = arena.Take(100);
	ASSERT_TRUE(whole.has_value());
	EXPECT_EQ(*whole, (RowSlot {.chunk = 0, .first = 0, .rows = 100}));
	EXPECT_EQ(arena.Chunks(), 2u);
}

TEST(ModPlantsPass, AMeshPlantsCellRowIsItsRowUnbentWithItsPickForTheShader)
{
	const PlacedPlant plant {.kind = 0, .foot = {100.0f, 5.0f, 200.0f, 2.0f}, .turn = 0.25f, .pick = 0.375f};
	const auto row = MeshCellRowOf(plant, 0.5f);
	const auto drawn = MeshRowOf(plant, 0.5f);
	for (size_t i = 0; i < row.size(); ++i)
	{
		EXPECT_EQ(glm::vec3(row.at(i)), glm::vec3(drawn.at(i))) << "column " << i;
	}
	EXPECT_FLOAT_EQ(row[3].w, 0.375f);
	// its footprints' share, now, before and since, in the first three columns' w
	EXPECT_FLOAT_EQ(row[0].w, 1.0f);
	EXPECT_FLOAT_EQ(row[1].w, 1.0f);
	EXPECT_FLOAT_EQ(row[2].w, k_PrintLongAgo);
	EXPECT_EQ(row[4], glm::vec4(0.0f));
}

// A footprint come or gone: the plant's share fades from what it showed to its new one over k_PrintFadeSeconds, then
// smoothed as the field's was (FootprintRamp across a margin of 1); a sprite's rows carry it after its pick
TEST(ModPlantsPass, APlantsFootprintsShareFadesFromWhatItShowedToItsNewOne)
{
	const glm::vec3 made {0.5f, 0.5f, k_PrintLongAgo};
	EXPECT_FLOAT_EQ(PrintShareNow(made, 0.0f), 0.5f);
	EXPECT_FLOAT_EQ(PrintShareNow({0.0f, 0.0f, k_PrintLongAgo}, 0.0f), 0.0f);
	EXPECT_FLOAT_EQ(PrintShareNow({1.0f, 1.0f, k_PrintLongAgo}, 0.0f), 1.0f);
	// a house built at 10 s: from all to none
	const auto built = PrintChanged({1.0f, 1.0f, k_PrintLongAgo}, 0.0f, 10.0f);
	EXPECT_EQ(built, glm::vec3(0.0f, 1.0f, 10.0f));
	EXPECT_FLOAT_EQ(PrintShareNow(built, 10.0f), 1.0f);
	EXPECT_FLOAT_EQ(PrintShareNow(built, 10.0f + (k_PrintFadeSeconds / 2.0f)), 0.5f);
	EXPECT_FLOAT_EQ(PrintShareNow(built, 10.0f + k_PrintFadeSeconds), 0.0f);
	// gone again half way: from the half shown back to all
	const auto gone = PrintChanged(built, 1.0f, 10.0f + (k_PrintFadeSeconds / 2.0f));
	EXPECT_FLOAT_EQ(gone.x, 1.0f);
	EXPECT_FLOAT_EQ(gone.y, 0.5f);
	std::vector<glm::vec4> rows;
	AppendSpriteRows({.foot = {1.0f, 2.0f, 3.0f, 1.0f}, .pick = 0.25f, .print = built}, rows);
	EXPECT_EQ(rows[k_SpriteRowVectors - 1], glm::vec4(0.25f, 0.0f, 1.0f, 10.0f));
}

// A footprint come or gone changes only the kept cells within the margin of it, marked made again but not counted as
// made, and begins again a cell being made there
TEST(ModPlantsPass, AChangeInABoxChangesOnlyTheKeptCellsThatMeetIt)
{
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(3); };
	const View view {.distance = 30.0f, .density = 1.0f};
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 100, grow))
	{
	}
	const auto made = cache.Made();
	std::map<uint32_t, uint64_t> before;
	for (const auto& [number, plants] : cache.Cells())
	{
		before[number] = cache.MadeAt(number);
	}
	// a house's box, from 1004 to 1012 along x and 996 to 1003 along z: the cells 100 and 101 along x, 99 and 100 along z
	std::set<uint32_t> given;
	const auto count = cache.ChangeCellsIn({1004.0f, 996.0f}, {1012.0f, 1003.0f},
	                                       [&given](glm::u16vec2 cell, std::vector<PlacedPlant>& plants) {
		                                       given.insert((static_cast<uint32_t>(cell.x) * 512U) + cell.y);
		                                       for (auto& plant : plants)
		                                       {
			                                       plant.print = {0.0f, 1.0f, 5.0f};
		                                       }
		                                       return true;
	                                       });
	EXPECT_EQ(count, 4u);
	EXPECT_EQ(given,
	          (std::set<uint32_t> {(100U * 512U) + 99U, (100U * 512U) + 100U, (101U * 512U) + 99U, (101U * 512U) + 100U}));
	EXPECT_EQ(cache.Made(), made);
	EXPECT_EQ(cache.Changed(), 4u);
	for (const auto& [number, plants] : cache.Cells())
	{
		if (given.contains(number))
		{
			EXPECT_GT(cache.MadeAt(number), before[number]);
			EXPECT_EQ(plants[0].print, glm::vec3(0.0f, 1.0f, 5.0f));
		}
		else
		{
			EXPECT_EQ(cache.MadeAt(number), before[number]) << number;
			EXPECT_EQ(plants[0].print, glm::vec3(1.0f, 1.0f, k_PrintLongAgo));
		}
	}
}

// a land of another side: its cells numbered x times its side plus z, none past its edge, and a change in a box given
// the cells there by that number
TEST(ModPlantsPass, TheCellsAreNumberedByTheirLandsSide)
{
	EXPECT_TRUE(std::ranges::all_of(CellsWithin({315.0f, 315.0f}, 30.0f, 32),
	                                [](glm::u16vec2 cell) { return cell.x < 32 && cell.y < 32; }));
	EXPECT_FALSE(CellsWithin({315.0f, 315.0f}, 30.0f, 32).empty());
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(1); };
	const View view {.distance = 20.0f, .density = 1.0f, .side = 32};
	while (cache.Update({105.0f, 205.0f}, view, 7, 100, grow))
	{
	}
	EXPECT_TRUE(cache.Cells().contains((10U * 32U) + 20U));
	EXPECT_EQ(cache.Cells().size(), CellsWithin({105.0f, 205.0f}, 20.0f, 32).size());
	std::set<std::pair<int, int>> given;
	cache.ChangeCellsIn({101.0f, 201.0f}, {109.0f, 209.0f}, [&given](glm::u16vec2 cell, std::vector<PlacedPlant>&) {
		given.emplace(cell.x, cell.y);
		return true;
	});
	EXPECT_EQ(given, (std::set<std::pair<int, int>> {{10, 20}}));
	// another side numbers them anew: none kept
	auto other = view;
	other.side = 64;
	cache.Update({105.0f, 205.0f}, other, 7, 0, grow);
	EXPECT_TRUE(cache.Cells().empty());
}

// the cells within reach walked again only as the point moves: a still point keeps every cell and its making as they were,
// and a point gone far keeps the cells it left (a tile made once), beyond the kept reach: neither drawn nor holding rows
TEST(ModPlantsPass, AStillPointKeepsItsWalkAndAMovedOneKeepsTheFarCellsWithoutRows)
{
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(2); };
	const View view {.distance = 30.0f, .density = 1.0f};
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 100, grow))
	{
	}
	const auto made = cache.Made();
	std::map<uint32_t, uint64_t> before;
	for (const auto& [number, plants] : cache.Cells())
	{
		before[number] = cache.MadeAt(number);
	}
	EXPECT_FALSE(cache.Update({1000.0f, 1000.0f}, view, 7, 100, grow));
	EXPECT_EQ(cache.Made(), made);
	EXPECT_EQ(cache.Dropped(), 0u);
	for (const auto& [number, plants] : cache.Cells())
	{
		EXPECT_EQ(cache.MadeAt(number), before.at(number)) << number;
		EXPECT_TRUE(cache.InReach(number)) << number;
	}
	// far off: every cell of the first place is beyond the kept reach, kept as it was made, not in reach nor kept reach
	cache.Update({3000.0f, 3000.0f}, view, 7, 0, grow);
	EXPECT_EQ(cache.Dropped(), 0u);
	for (const auto& [number, madeAt] : before)
	{
		ASSERT_TRUE(cache.Cells().contains(number)) << number;
		EXPECT_EQ(cache.MadeAt(number), madeAt) << number;
		EXPECT_FALSE(cache.InReach(number)) << number;
		EXPECT_FALSE(cache.InKept(number)) << number;
	}
	EXPECT_EQ(cache.Made(), made);
}

// a cell the change leaves as it is keeps its making; only the changed ones are counted and marked made again
TEST(ModPlantsPass, ACellTheChangeLeavesAsItIsKeepsItsMaking)
{
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(3); };
	const View view {.distance = 30.0f, .density = 1.0f};
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 100, grow))
	{
	}
	std::map<uint32_t, uint64_t> before;
	for (const auto& [number, plants] : cache.Cells())
	{
		before[number] = cache.MadeAt(number);
	}
	// the same four cells as above, only the one at 100, 99 changed
	constexpr uint32_t k_Changed = (100U * 512U) + 99U;
	const auto count =
	    cache.ChangeCellsIn({1004.0f, 996.0f}, {1012.0f, 1003.0f}, [](glm::u16vec2 cell, std::vector<PlacedPlant>& /*plants*/) {
		    return (static_cast<uint32_t>(cell.x) * 512U) + cell.y == k_Changed;
	    });
	EXPECT_EQ(count, 1u);
	EXPECT_EQ(cache.Changed(), 1u);
	for (const auto& [number, plants] : cache.Cells())
	{
		if (number == k_Changed)
		{
			EXPECT_GT(cache.MadeAt(number), before[number]);
		}
		else
		{
			EXPECT_EQ(cache.MadeAt(number), before[number]) << number;
		}
	}
}

// a share already shown, its fade over, is settled; a new share, or one still fading in, is not
TEST(ModPlantsPass, AFootprintShareIsSettledOnlyOnceItsFadeIsOverAtTheSameShare)
{
	EXPECT_TRUE(PrintSettledAt({1.0f, 1.0f, k_PrintLongAgo}, 1.0f, 10.0f));
	EXPECT_FALSE(PrintSettledAt({1.0f, 1.0f, k_PrintLongAgo}, 0.5f, 10.0f));
	EXPECT_FALSE(PrintSettledAt({0.5f, 1.0f, 9.5f}, 0.5f, 10.0f));
	EXPECT_TRUE(PrintSettledAt({0.5f, 1.0f, 9.0f}, 0.5f, 9.0f + k_PrintFadeSeconds));
	// settled, it shows its share from then on, as the change to it would
	const glm::vec3 settled {0.5f, 0.0f, 2.0f};
	EXPECT_EQ(PrintShareNow(settled, 20.0f), PrintShareNow(PrintChanged(settled, 0.5f, 20.0f), 20.0f + k_PrintFadeSeconds));
}

TEST(ModPlantsPass, TheHandBendsPlantsAwayFromItAndAlongItsMovementWithinItsRadius)
{
	const HandPush still {.point = {100.0f, 100.0f}, .above = 0.0f, .radius = 4.0f, .strength = 1.0f};
	// a plant 1 east of the hand, 2 tall: three quarters of its nearness, away to the east
	const auto east = HandBend({101.0f, 100.0f}, 2.0f, still);
	EXPECT_NEAR(east.x, 0.75f * 2.0f * k_MostBend, 1e-5f);
	EXPECT_NEAR(east.y, 0.0f, 1e-6f);
	// none at or beyond the radius, none from a hand too high, none with no strength
	EXPECT_EQ(HandBend({104.0f, 100.0f}, 2.0f, still), glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight}),
	          glm::vec2(0.0f));
	EXPECT_EQ(HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .strength = 0.0f}), glm::vec2(0.0f));
	// a hand half its height up bends half as much
	EXPECT_NEAR(
	    HandBend({101.0f, 100.0f}, 2.0f, HandPush {.point = {100.0f, 100.0f}, .above = k_HandBendHeight / 2.0f, .radius = 4.0f})
	        .x,
	    east.x / 2.0f, 1e-5f);
	// moving north fast: the plant under it is pushed north, and no bend is more than its most
	const HandPush moving {.point = {100.0f, 100.0f}, .velocity = {0.0f, 20.0f}, .radius = 4.0f, .strength = 2.0f};
	const auto under = HandBend({100.0f, 100.0f}, 2.0f, moving);
	EXPECT_NEAR(under.x, 0.0f, 1e-6f);
	EXPECT_NEAR(under.y, 2.0f * k_MostBend, 1e-5f);
	EXPECT_LE(glm::length(HandBend({100.5f, 100.0f}, 2.0f, moving)), 2.0f * k_MostBend + 1e-5f);
}

TEST(ModPlantsPass, TheHandsTrailBendsAPlantAtOnceAndLetsItSpringBack)
{
	const glm::vec2 foot(1005.0f, 1005.0f);
	const HandSample hand {.point = {1004.0f, 1005.0f}, .above = 0.0f};
	// the hand by the plant: its trail bends the plant at once, as far as the hand's own bend
	HandTrail trail;
	trail = NextHandTrail(trail, hand, 0.033f);
	const auto pushed = TrailBend(foot, 1.0f, trail, 3.0f, 1.0f);
	const auto target = HandBend(foot, 1.0f, {.point = hand.point, .above = 0.0f, .radius = 3.0f, .strength = 1.0f});
	EXPECT_GT(pushed.x, 0.0f);
	EXPECT_EQ(pushed, target);
	// the hand gone: the bend comes back up, exp(-4 x the seconds since)
	for (int frame = 1; frame <= 30; ++frame)
	{
		trail = NextHandTrail(trail, std::nullopt, 1.0f / 30.0f);
	}
	const auto back = TrailBend(foot, 1.0f, trail, 3.0f, 1.0f);
	EXPECT_NEAR(glm::length(back), glm::length(target) * std::exp(-4.0f), 0.01f);
	// far from the hand, or with no radius, no bend
	EXPECT_EQ(TrailBend({1100.0f, 1005.0f}, 1.0f, trail, 3.0f, 1.0f), glm::vec2(0.0f));
	EXPECT_EQ(TrailBend(foot, 1.0f, trail, 0.0f, 1.0f), glm::vec2(0.0f));
}

TEST(ModPlantsPass, TheHandsTrailKeepsItsLastSamplesApartAndTheSameStepsGiveTheSameTrail)
{
	const auto run = [] {
		HandTrail trail;
		for (int frame = 0; frame < 120; ++frame)
		{
			const HandSample hand {
			    .point = {1000.0f + (0.1f * static_cast<float>(frame)), 1000.0f}, .above = 1.0f, .velocity = {3.0f, 0.0f}};
			trail = NextHandTrail(trail, hand, 1.0f / 30.0f);
		}
		return trail;
	};
	const auto trail = run();
	// at most k_HandTrail, the newest the hand now, the others at least the spacing apart
	ASSERT_EQ(trail.count, k_HandTrail);
	EXPECT_FLOAT_EQ(trail.samples.at(0).age, 0.0f);
	EXPECT_FLOAT_EQ(trail.samples.at(0).point.x, 1011.9f);
	for (size_t i = 1; i < trail.count; ++i)
	{
		EXPECT_GE(trail.samples.at(i).age - trail.samples.at(i - 1).age, k_HandTrailSpacing - 0.04f);
	}
	// the same steps, the same trail
	const auto again = run();
	for (size_t i = 0; i < trail.count; ++i)
	{
		EXPECT_EQ(trail.samples.at(i).point, again.samples.at(i).point);
		EXPECT_EQ(trail.samples.at(i).age, again.samples.at(i).age);
	}
	EXPECT_FLOAT_EQ(TrailWeight(0.0f), 1.0f);
	EXPECT_NEAR(TrailWeight(0.25f), std::exp(-1.0f), 1e-6f);
}

TEST(ModPlantsPass, AMeshPlantsBendShearsItsUprightSoItsTopMovesByTheBend)
{
	const PlacedPlant plant {.kind = 0, .foot = {0.0f, 0.0f, 0.0f, 2.0f}, .look = {0.0f, 0.0f, 0.3f, -0.2f}};
	const auto row = MeshRowOf(plant, 0.5f);
	// the mesh's top, 0.5 up, lands 0.3 east and 0.2 south of its foot
	EXPECT_NEAR(row[1].x * 0.5f, 0.3f, 1e-6f);
	EXPECT_NEAR(row[1].z * 0.5f, -0.2f, 1e-6f);
	EXPECT_FLOAT_EQ(row[1].y, 4.0f);
}

TEST(ModPlantsPass, TheSpritesAreTestedInDepthAsTheLandIsWithTheInvertedDepth)
{
	// the renderer's depth is inverted: nearer is greater, so a plant behind a hill fails and one in front passes
	EXPECT_EQ(k_SpriteState & BGFX_STATE_DEPTH_TEST_MASK, BGFX_STATE_DEPTH_TEST_GREATER);
	EXPECT_NE(k_SpriteState & BGFX_STATE_WRITE_Z, 0U);
	EXPECT_EQ(k_SpriteState & BGFX_STATE_BLEND_MASK, 0U);
}

TEST(ModPlantsPass, AFlatSpritesRowGivesItsTurnAndTheLandsSlopeUnderIt)
{
	// a quarter turn, the land rising 0.5 along x across the metre and falling 0.25 along z
	const auto lying = LyingOf(0.25f, {10.0f, 10.5f}, {10.0f, 9.75f});
	EXPECT_NEAR(lying.x, 0.0f, 1e-6f);
	EXPECT_NEAR(lying.y, 1.0f, 1e-6f);
	EXPECT_FLOAT_EQ(lying.z, 0.5f);
	EXPECT_FLOAT_EQ(lying.w, -0.25f);
	// unturned on flat land: its turn's cosine alone
	EXPECT_EQ(LyingOf(0.0f, {3.0f, 3.0f}, {3.0f, 3.0f}), glm::vec4(1.0f, 0.0f, 0.0f, 0.0f));
}

TEST(ModPlantsPass, APlanesRowGivesItsOwnTurnAcrossTheGroundAndItsLean)
{
	// a quarter turn: across along z, whatever the camera; its lean kept as it is
	const auto plane = PlaneOf(0.25f, {0.1f, -0.05f});
	EXPECT_NEAR(plane.x, 0.0f, 1e-6f);
	EXPECT_NEAR(plane.y, 1.0f, 1e-6f);
	EXPECT_FLOAT_EQ(plane.z, 0.1f);
	EXPECT_FLOAT_EQ(plane.w, -0.05f);
	// half a turn: across the other way along x, upright
	const auto back = PlaneOf(0.5f, {0.0f, 0.0f});
	EXPECT_NEAR(back.x, -1.0f, 1e-6f);
	EXPECT_NEAR(back.y, 0.0f, 1e-6f);
	EXPECT_EQ(glm::vec2(back.z, back.w), glm::vec2(0.0f));
}

TEST(ModPlantsPass, CrossedPlanesStandAtFixedAnglesTurnedTogetherByThePlantsTurn)
{
	const auto first = PlaneOf(0.1f, {0.05f, -0.02f});
	// one plane, or the first of several: itself
	EXPECT_EQ(CrossPlaneOf(first, 1, 0), first);
	EXPECT_EQ(CrossPlaneOf(first, 3, 0), first);
	// two at right angles: the second's across direction is the first's turned a quarter turn, its lean the same
	const auto second = CrossPlaneOf(first, 2, 1);
	EXPECT_NEAR((first.x * second.x) + (first.y * second.y), 0.0f, 1e-6f);
	EXPECT_NEAR((first.x * second.y) - (first.y * second.x), 1.0f, 1e-6f);
	EXPECT_FLOAT_EQ(second.z, first.z);
	EXPECT_FLOAT_EQ(second.w, first.w);
	// three at 60 degrees, each the first turned by a sixth and a third of a turn
	const auto third = CrossPlaneOf(first, 3, 2);
	const auto turned = PlaneOf(0.1f + (1.0f / 3.0f), {0.05f, -0.02f});
	EXPECT_NEAR(third.x, turned.x, 1e-5f);
	EXPECT_NEAR(third.y, turned.y, 1e-5f);
	EXPECT_NEAR((first.x * CrossPlaneOf(first, 3, 1).x) + (first.y * CrossPlaneOf(first, 3, 1).y), 0.5f, 1e-5f);
}

TEST(ModPlantsPass, ThePlantsThinOutWithTheDistanceAndToTheFramesBudget)
{
	// all within half the drawing distance, then fewer evenly to a third of the sprites and a seventh of the meshes
	EXPECT_FLOAT_EQ(DistanceShare(0.0f, 60.0f, false), 1.0f);
	EXPECT_FLOAT_EQ(DistanceShare(30.0f, 60.0f, false), 1.0f);
	EXPECT_FLOAT_EQ(DistanceShare(60.0f, 60.0f, false), k_FarSpriteShare);
	EXPECT_FLOAT_EQ(DistanceShare(60.0f, 60.0f, true), k_FarMeshShare);
	EXPECT_FLOAT_EQ(DistanceShare(45.0f, 60.0f, false), (1.0f + k_FarSpriteShare) / 2.0f);
	EXPECT_FLOAT_EQ(DistanceShare(90.0f, 60.0f, false), k_FarSpriteShare);
	// within the budget all of them, past it the share that fits
	EXPECT_FLOAT_EQ(BudgetShare(1000.0, 30000), 1.0f);
	EXPECT_FLOAT_EQ(BudgetShare(30000.0, 30000), 1.0f);
	EXPECT_FLOAT_EQ(BudgetShare(60000.0, 30000), 0.5f);
	// a budget of 0 sets no limit
	EXPECT_FLOAT_EQ(BudgetShare(1.0e6, 0), 1.0f);
	// a plant is drawn while its pick is below the share
	EXPECT_TRUE(Drawn(0.2f, 0.5f));
	EXPECT_FALSE(Drawn(0.7f, 0.5f));
	EXPECT_FALSE(Drawn(0.0f, 0.0f));
}

TEST(ModPlantsPass, NoWindOrNoStrengthSwaysNothing)
{
	EXPECT_EQ(WindSway({10.0f, 20.0f}, 1.0f, {}, 1.0f), glm::vec2(0.0f));
	EXPECT_EQ(WindSway({10.0f, 20.0f}, 1.0f, {.velocity = {6.0f, 0.0f}}, 0.0f), glm::vec2(0.0f));
}

TEST(ModPlantsPass, ThePlantsLeanDownwindByTheWindsSpeedWithGustsComingAndGoing)
{
	// Land 1's wind, 6 m/s along x: a lean of 0.18 of the height, from 60% of it in a lull to all of it in a gust
	const Wind wind {.velocity = {6.0f, 0.0f}, .phase = 0.0f};
	const float lean = k_WindLeanPerSpeed * 6.0f;
	// at the place a quarter of a gust's length downwind the sine is 1: the gust's top
	const auto gust = WindSway({k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 1.0f);
	EXPECT_NEAR(gust.x, lean * 2.0f, 1e-5f);
	EXPECT_FLOAT_EQ(gust.y, 0.0f);
	const auto lull = WindSway({3.0f * k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 1.0f);
	EXPECT_NEAR(lull.x, lean * (1.0f - k_WindGust) * 2.0f, 1e-5f);
	// half the strength, half the lean; a storm's wind leans them no further than the most
	EXPECT_NEAR(WindSway({k_WindGustLength / 4.0f, 0.0f}, 2.0f, wind, 0.5f).x, lean, 1e-5f);
	const auto storm = WindSway({0.0f, k_WindGustLength / 4.0f}, 1.0f, {.velocity = {0.0f, 15.0f}}, 1.0f);
	EXPECT_NEAR(storm.y, k_MostWindLean, 1e-5f);
}

TEST(ModPlantsPass, TheWindEasesTowardsTheGamesAndItsGustsMoveDownwindAtItsSpeed)
{
	Wind wind;
	// a quarter of the ease's time: a quarter of the way
	wind = NextWind(wind, {8.0f, 0.0f}, k_WindEase / 4.0f);
	EXPECT_FLOAT_EQ(wind.velocity.x, 2.0f);
	EXPECT_NEAR(wind.phase, 2.0f * (k_WindEase / 4.0f) / k_WindGustLength, 1e-6f);
	// a frame of no time changes nothing; a long one reaches the game's wind
	EXPECT_EQ(NextWind(wind, {8.0f, 0.0f}, 0.0f).velocity, wind.velocity);
	wind = NextWind(wind, {8.0f, 0.0f}, k_WindEase * 2.0f);
	EXPECT_FLOAT_EQ(wind.velocity.x, 8.0f);
	// the gusts' place stays within a gust's length
	for (int i = 0; i < 100; ++i)
	{
		wind = NextWind(wind, {8.0f, 0.0f}, 0.25f);
		EXPECT_GE(wind.phase, 0.0f);
		EXPECT_LT(wind.phase, 1.0f);
	}
	// still air: the gusts still move, at the least speed, so a wind rising again does not start from a standstill
	const auto calm = NextWind({.velocity = {0.0f, 0.0f}, .phase = 0.0f}, {0.0f, 0.0f}, 1.0f);
	EXPECT_NEAR(calm.phase, k_LeastGustSpeed / k_WindGustLength, 1e-6f);
}

namespace
{
/// A cell's plants of three kinds, the second a crossed sprite of two planes and the third a mesh, their picks spread
/// out of order
std::vector<PlacedPlant> MixedCell()
{
	std::vector<PlacedPlant> plants;
	for (int i = 0; i < 60; ++i)
	{
		const auto kind = static_cast<size_t>(i % 3);
		plants.push_back({.kind = kind,
		                  .foot = {static_cast<float>(i), 0.0f, 0.0f, 1.0f},
		                  .pick = static_cast<float>((i * 37) % 60) / 60.0f,
		                  .planes = static_cast<uint8_t>(kind == 1 ? 2 : 1),
		                  .mesh = kind == 2});
	}
	return plants;
}
} // namespace

TEST(ModPlantsPass, ASortedCellsFirstPlantsOfAKindAreExactlyThoseDrawnAtAShare)
{
	const auto unsorted = MixedCell();
	auto sorted = unsorted;
	SortForPrefix(sorted);
	const auto ranges = RangesOf(sorted);
	ASSERT_EQ(ranges.size(), 3u);
	// at the budgets' shares of 10 and 100 thousand plants against a frame of 30 thousand wanted, and the ends
	for (const float share : {0.0f, 10.0f / 30.0f, 0.5f, 1.0f})
	{
		for (const auto& range : ranges)
		{
			const auto prefix = DrawnPrefix(sorted, range, share);
			// the same plants, by their place, as every one of the kind drawn by its own pick
			std::vector<float> first;
			for (uint32_t i = range.firstPlant; i < range.firstPlant + prefix; ++i)
			{
				first.push_back(sorted[i].foot.x);
			}
			std::vector<float> drawn;
			for (const auto& plant : unsorted)
			{
				if (plant.kind == range.kind && Drawn(plant.pick, share))
				{
					drawn.push_back(plant.foot.x);
				}
			}
			std::ranges::sort(first);
			std::ranges::sort(drawn);
			EXPECT_EQ(first, drawn) << "kind " << range.kind << " share " << share;
		}
	}
}

TEST(ModPlantsPass, ACellsRangesGiveEachKindsPlantsAndWhereTheirSpritesRowsStart)
{
	auto plants = MixedCell();
	SortForPrefix(plants);
	const auto ranges = RangesOf(plants);
	ASSERT_EQ(ranges.size(), 3u);
	EXPECT_EQ(ranges[0].kind, 0u);
	EXPECT_EQ(ranges[0].firstPlant, 0u);
	EXPECT_EQ(ranges[0].plants, 20u);
	EXPECT_EQ(ranges[0].firstRow, 0u);
	// the crossed sprite's 20 plants, two row sets each, after the first kind's 20
	EXPECT_EQ(ranges[1].firstPlant, 20u);
	EXPECT_EQ(ranges[1].firstRow, 20u);
	EXPECT_EQ(ranges[1].planes, 2u);
	// the mesh's rows are not kept with the sprites', but apart, one a plant
	EXPECT_TRUE(ranges[2].mesh);
	EXPECT_EQ(ranges[2].firstRow, 60u);
	EXPECT_EQ(ranges[2].firstMeshRow, 0u);
	// a second mesh kind's rows after the first's
	std::vector<PlacedPlant> meshes;
	for (size_t i = 0; i < 7; ++i)
	{
		meshes.push_back({.kind = i < 3 ? 0U : (i < 5 ? 1U : 2U), .mesh = i < 3 || i >= 5});
	}
	const auto meshRanges = RangesOf(meshes);
	ASSERT_EQ(meshRanges.size(), 3u);
	EXPECT_EQ(meshRanges[0].firstMeshRow, 0u);
	EXPECT_EQ(meshRanges[1].firstRow, 0u);
	EXPECT_EQ(meshRanges[2].firstMeshRow, 3u);
	EXPECT_EQ(meshRanges[2].firstRow, 2u);
	std::vector<glm::vec4> rows;
	for (const auto& plant : plants)
	{
		if (!plant.mesh)
		{
			AppendSpriteRows(plant, rows);
		}
	}
	EXPECT_EQ(rows.size(), 60u * k_SpriteRowVectors);
	// each row set ends with its plant's pick, which the shader thins it by
	EXPECT_FLOAT_EQ(rows[k_SpriteRowVectors - 1].x, plants[0].pick);
	// a crossed plane's second set is turned about its upright
	const auto& crossed = plants[ranges[1].firstPlant];
	EXPECT_EQ(rows[(20 + 1) * k_SpriteRowVectors + 2], CrossPlaneOf(crossed.lying, 2, 1));
}

TEST(ModPlantsPass, TheCacheKeepsACellsPlantsSortedAndTellsWhenItWasMadeAgain)
{
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return MixedCell(); };
	const View view {.distance = 15.0f, .density = 1.0f};
	while (cache.Update({1000.0f, 1000.0f}, view, 7, 100, grow))
	{
	}
	ASSERT_FALSE(cache.Cells().empty());
	// the cell's number copied: the map's own key goes when its cells are made again
	const uint32_t number = cache.Cells().begin()->first;
	const auto& plants = cache.Cells().begin()->second;
	EXPECT_TRUE(std::ranges::is_sorted(plants, [](const PlacedPlant& a, const PlacedPlant& b) {
		return a.kind != b.kind ? a.kind < b.kind : a.pick < b.pick;
	}));
	const auto made = cache.MadeAt(number);
	EXPECT_GT(made, 0u);
	EXPECT_EQ(cache.MadeAt(0xFFFFFFFFu), 0u);
	// another density makes every cell again, later
	while (cache.Update({1000.0f, 1000.0f}, {.distance = 15.0f, .density = 0.5f}, 7, 100, grow))
	{
	}
	EXPECT_GT(cache.MadeAt(number), made);
	cache.Clear();
	EXPECT_EQ(cache.MadeAt(number), 0u);
}

TEST(ModPlantsPass, ACellsWeightSumsItsSpritesPlanesAndItsMeshesAtTheirMeanPlace)
{
	const std::vector<PlacedPlant> plants = {
	    {.foot = {10.0f, 2.0f, 20.0f, 1.0f}, .planes = 2},
	    {.foot = {12.0f, 4.0f, 22.0f, 1.0f}, .planes = 1},
	    {.foot = {14.0f, 6.0f, 24.0f, 1.0f}, .mesh = true},
	};
	const auto weight = WeightOf(plants);
	EXPECT_DOUBLE_EQ(weight.sprites, 3.0);
	EXPECT_DOUBLE_EQ(weight.meshes, 1.0);
	EXPECT_FLOAT_EQ(weight.centre.x, 12.0f);
	EXPECT_FLOAT_EQ(weight.centre.y, 4.0f);
	EXPECT_FLOAT_EQ(weight.centre.z, 22.0f);
	EXPECT_DOUBLE_EQ(WeightOf({}).sprites, 0.0);
}

TEST(ModPlantsPass, ACellsSphereHoldsEveryPlantsTopBentSwayedAndLeantAtTheMost)
{
	const std::vector<PlacedPlant> plants = {
	    {.foot = {100.0f, 5.0f, 200.0f, 1.5f}, .look = {0.8f, 0.5f, 0.0f, 0.0f}},
	    {.foot = {108.0f, 7.0f, 209.0f, 1.0f}, .look = {0.5f, 0.5f, 0.0f, 0.0f}},
	    {.foot = {104.0f, 6.0f, 203.0f, 0.4f}, .mesh = true},
	};
	const auto weight = WeightOf(plants);
	for (const auto& plant : plants)
	{
		const float reach = PlantReach(plant);
		EXPECT_GE(reach, plant.foot.w * (k_MostBend + k_MostWindLean));
		// the farthest a top can go, in every direction along the ground, and its foot
		for (const glm::vec2 way : {glm::vec2(1.0f, 0.0f), glm::vec2(-1.0f, 0.0f), glm::vec2(0.0f, 1.0f),
		                            glm::vec2(0.0f, -1.0f), glm::vec2(0.7071f, 0.7071f)})
		{
			const glm::vec3 top(plant.foot.x + (way.x * reach), plant.foot.y + plant.foot.w, plant.foot.z + (way.y * reach));
			EXPECT_LE(glm::distance(top, weight.boundsCentre), weight.boundsRadius + 1e-4f);
		}
		EXPECT_LE(glm::distance(glm::vec3(plant.foot), weight.boundsCentre), weight.boundsRadius);
	}
}

TEST(ModPlantsPass, ACellsShareIsNeverLessThanAnyOfItsPlantsOwn)
{
	std::vector<PlacedPlant> plants;
	for (int i = 0; i < 10; ++i)
	{
		plants.push_back({.foot = {1000.0f + static_cast<float>(i), 0.0f, 1000.0f + static_cast<float>(i % 3), 1.0f}});
	}
	const auto weight = WeightOf(plants);
	for (const glm::vec3 eye :
	     {glm::vec3(1000.0f, 20.0f, 960.0f), glm::vec3(1050.0f, 5.0f, 1000.0f), glm::vec3(1004.0f, 30.0f, 1001.0f)})
	{
		const float cell = CellShare(weight, eye, 60.0f, false);
		for (const auto& plant : plants)
		{
			EXPECT_GE(cell, DistanceShare(glm::distance(eye, glm::vec3(plant.foot)), 60.0f, false));
		}
	}
}

TEST(ModPlantsPass, EveryShapesPlanesAreAsWideAsTheSpriteAndTurnedApart)
{
	const glm::vec3 foot(100.0f, 5.0f, 200.0f);
	const auto widthOf = [](const std::array<glm::vec3, 4>& corners) { return glm::distance(corners[0], corners[1]); };
	const auto acrossOf = [](const std::array<glm::vec3, 4>& corners) { return glm::normalize(corners[1] - corners[0]); };
	// a plane: one, across its own turn, its top above its foot by its height (no lean)
	const auto plane = PlaneOf(0.25f, {0.0f, 0.0f});
	const auto corners = PlaneCorners(plane, foot, 2.0f, 1.0f);
	EXPECT_NEAR(widthOf(corners), 1.0f, 1e-5f);
	EXPECT_NEAR(corners[2].y - corners[0].y, 2.0f, 1e-5f);
	// a cross: two, at right angles; a cross3: three, 60 degrees apart, all as wide
	for (const uint8_t planes : {uint8_t {2}, uint8_t {3}})
	{
		std::vector<glm::vec3> across;
		for (uint8_t i = 0; i < planes; ++i)
		{
			const auto row = CrossPlaneOf(plane, planes, i);
			const auto quad = PlaneCorners(row, foot, 2.0f, 1.0f);
			EXPECT_NEAR(widthOf(quad), 1.0f, 1e-5f) << int {planes} << " planes, plane " << int {i};
			across.push_back(acrossOf(quad));
		}
		const float expected = std::cos(3.14159265f / static_cast<float>(planes));
		EXPECT_NEAR(std::abs(glm::dot(across[0], across[1])), std::abs(expected), 1e-4f);
	}
	// a billboard's row is all zero (the shader turns it to the camera): drawn as a plane it has no width, so a cell
	// made as billboards must be made again when its kind becomes a plane or a cross
	EXPECT_NEAR(widthOf(PlaneCorners(glm::vec4(0.0f), foot, 2.0f, 1.0f)), 0.0f, 1e-6f);
}

TEST(ModPlantsPass, ThePlantsMoveOnTheGamesFrameStepsSoTheSameStepsGiveTheSameWind)
{
	// the frame step: the game's whole milliseconds, none while paused, at most a quarter of a second
	EXPECT_FLOAT_EQ(StepSeconds(33), 0.033f);
	EXPECT_FLOAT_EQ(StepSeconds(0), 0.0f);
	EXPECT_FLOAT_EQ(StepSeconds(1000), k_LongestPlantStep);
	// two runs of the same steps: the same wind, step for step
	const std::array<uint32_t, 6> steps = {33, 33, 0, 16, 250, 33};
	const auto run = [&steps] {
		Wind wind;
		std::vector<Wind> states;
		for (const auto ms : steps)
		{
			wind = NextWind(wind, {6.0f, 0.0f}, StepSeconds(ms));
			states.push_back(wind);
		}
		return states;
	};
	const auto first = run();
	const auto second = run();
	ASSERT_EQ(first.size(), second.size());
	for (size_t i = 0; i < first.size(); ++i)
	{
		EXPECT_EQ(first[i].velocity, second[i].velocity);
		EXPECT_EQ(first[i].phase, second[i].phase);
	}
	// a paused frame moves nothing
	EXPECT_EQ(first[2].phase, first[1].phase);
}

// The Mods tab's preview of a mesh kind: each plant's row as its cell would keep it, at its foot and turned by its turn,
// scaled to its height, with a pick of 0 (every one kept)
TEST(ModPlantsPass, AMeshKindsPreviewRowsAreItsPlantsCellRowsKeptEveryOne)
{
	const std::array<glm::vec4, 2> feet {glm::vec4(1.0f, 0.0f, -2.0f, 1.5f), glm::vec4(0.0f, 0.0f, 0.5f, 0.75f)};
	// a quarter turn, and a three-quarter one (its sine below zero)
	const std::array<glm::vec2, 2> turns {glm::vec2(0.0f, 1.0f), glm::vec2(0.0f, -1.0f)};
	const auto rows = PreviewMeshRows(feet, turns, 3.0f);
	ASSERT_EQ(rows.size(), 2u);
	const auto expected = [&](size_t i, float turn) {
		return MeshCellRowOf(PlacedPlant {.foot = feet.at(i), .turn = turn, .pick = 0.0f, .mesh = true}, 3.0f);
	};
	EXPECT_EQ(rows[0], expected(0, 0.25f));
	EXPECT_EQ(rows[1], expected(1, 0.75f));
	EXPECT_EQ(rows[0][3], glm::vec4(1.0f, 0.0f, -2.0f, 0.0f));
	EXPECT_FLOAT_EQ(rows[0][1].y, 0.5f); // 1.5 m of a 3 m mesh
}

// FPS first (user, 2026-12-13): fewer plants while the frames run over the target, more back while under it
TEST(ModPlantsPass, ThePlantsThinToHoldTheFrameRate)
{
	using openblack::graphics::mod_plants_pass::NextAutoShare;
	const float target = 1000.0f / 60.0f;
	EXPECT_FLOAT_EQ(NextAutoShare(1.0f, 25.0f, target), 0.9f);
	EXPECT_FLOAT_EQ(NextAutoShare(0.5f, 10.0f, target), 0.5f * 1.03f);
	EXPECT_FLOAT_EQ(NextAutoShare(0.99f, 10.0f, target), 1.0f);
	// within a tenth of the target: kept
	EXPECT_FLOAT_EQ(NextAutoShare(0.7f, target, target), 0.7f);
	// never below the least, and a hitch (a load) changes nothing
	EXPECT_FLOAT_EQ(NextAutoShare(0.05f, 40.0f, target), openblack::graphics::mod_plants_pass::k_LeastAutoShare);
	EXPECT_FLOAT_EQ(NextAutoShare(0.8f, 400.0f, target), 0.8f);
	// a run of slow frames thins until the target holds
	float share = 1.0f;
	for (int frame = 0; frame < 10; ++frame)
	{
		share = NextAutoShare(share, 30.0f, target);
	}
	EXPECT_NEAR(share, 0.348678f, 1.0e-5f);
}

// a lone slow frame thins nothing: the share steps only after a run of frames over the target, and a hitch neither
// counts nor breaks the run
TEST(ModPlantsPass, TheFrameRateShareStepsOnlyAfterARunOfSlowFrames)
{
	using namespace openblack::graphics::mod_plants_pass;
	const float target = 1000.0f / 60.0f;
	AutoShare state;
	state = StepAutoShare(state, 30.0f, target);
	state = StepAutoShare(state, target, target);
	EXPECT_FLOAT_EQ(state.share, 1.0f);
	EXPECT_EQ(state.over, 0);
	for (uint16_t frame = 1; frame < k_OverFrames; ++frame)
	{
		state = StepAutoShare(state, 30.0f, target);
		state = StepAutoShare(state, 400.0f, target);
	}
	EXPECT_FLOAT_EQ(state.share, 1.0f);
	state = StepAutoShare(state, 30.0f, target);
	EXPECT_FLOAT_EQ(state.share, 0.9f);
	EXPECT_EQ(state.over, 0);
	// and back up only after a longer run under it
	for (uint16_t frame = 1; frame < k_UnderFrames; ++frame)
	{
		state = StepAutoShare(state, 10.0f, target);
	}
	EXPECT_FLOAT_EQ(state.share, 0.9f);
	state = StepAutoShare(state, 10.0f, target);
	EXPECT_FLOAT_EQ(state.share, 0.9f * 1.03f);
}

// the user's report (2026-12-16, 1- Norse God): grass blades blinking together as the share moved. A step of the
// frame's share leaves no plant switching between drawn and gone in a single frame: the share drawn eases towards it,
// and a plant at the cut grows in or shrinks away across the soft band; with the hard cut, the same step switches some
TEST(ModPlantsPass, ASmallShareChangeLeavesNoPlantSwitchingInAFrame)
{
	using namespace openblack::graphics::mod_plants_pass;
	constexpr float k_Frame = 1.0f / 60.0f;
	const float before = 0.5f;
	const float target = before * 0.9f;
	const float after = EaseShare(before, target, k_Frame);
	EXPECT_LT(after, before);
	EXPECT_GT(after, target);
	float mostChange = 0.0f;
	bool hardSwitches = false;
	for (int i = 0; i <= 1000; ++i)
	{
		const float pick = static_cast<float>(i) / 1000.0f;
		const float was = ThinScale(pick, before, k_ThinBand);
		const float now = ThinScale(pick, after, k_ThinBand);
		mostChange = std::max(mostChange, std::abs(now - was));
		EXPECT_FALSE(was >= 0.5f && now == 0.0f) << pick;
		hardSwitches = hardSwitches || (ThinScale(pick, before, 0.0f) == 1.0f && ThinScale(pick, target, 0.0f) == 0.0f);
	}
	EXPECT_LE(mostChange, 0.2f);
	EXPECT_TRUE(hardSwitches);
	// the share drawn reaches the frame's in time, and the first is the frame's own
	float drawn = before;
	for (int frame = 0; frame < 60; ++frame)
	{
		drawn = EaseShare(drawn, target, k_Frame);
	}
	EXPECT_FLOAT_EQ(drawn, target);
	EXPECT_FLOAT_EQ(EaseShare(-1.0f, target, k_Frame), target);
	// below the band a plant is whole, at or over the cut gone
	EXPECT_FLOAT_EQ(ThinScale(0.1f, 0.5f, k_ThinBand), 1.0f);
	EXPECT_FLOAT_EQ(ThinScale(0.5f, 0.5f, k_ThinBand), 0.0f);
}

// A box's change visits exactly the kept cells whose ground meets it, by their columns, however many cells are kept
// (the same cells a test of every kept cell finds), at a box's edges, past the land's edges and for a box of no size
TEST(ModPlantsPass, AChangedBoxVisitsOnlyItsOwnKeptCells)
{
	PlantCache cache;
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(1); };
	const View view {.distance = 60.0f, .density = 1.0f};
	for (const float x : {200.0f, 400.0f, 600.0f, 800.0f, 1000.0f, 1200.0f, 1400.0f, 1600.0f})
	{
		while (cache.Update({x, 300.0f}, view, 7, 1000, grow))
		{
		}
	}
	ASSERT_GT(cache.Cells().size(), 600u);
	const auto meets = [](uint32_t number, glm::vec2 low, glm::vec2 high) {
		const glm::vec2 corner(static_cast<float>(number / 512U) * 10.0f, static_cast<float>(number % 512U) * 10.0f);
		return corner.x <= high.x && corner.x + 10.0f >= low.x && corner.y <= high.y && corner.y + 10.0f >= low.y;
	};
	const std::vector<std::pair<glm::vec2, glm::vec2>> boxes = {
	    {{1004.0f, 296.0f}, {1012.0f, 303.0f}},  {{990.0f, 290.0f}, {1010.0f, 310.0f}}, {{-50.0f, -50.0f}, {205.0f, 305.0f}},
	    {{1595.0f, 250.0f}, {9000.0f, 9000.0f}}, {{700.0f, 300.0f}, {700.0f, 300.0f}},  {{-1.0e9f, -1.0e9f}, {1.0e9f, 1.0e9f}}};
	for (const auto& [low, high] : boxes)
	{
		std::set<uint32_t> expected;
		for (const auto& [number, plants] : cache.Cells())
		{
			if (meets(number, low, high))
			{
				expected.insert(number);
			}
		}
		std::set<uint32_t> visited;
		cache.ChangeCellsIn(low, high, [&visited](glm::u16vec2 cell, std::vector<PlacedPlant>&) {
			visited.insert((static_cast<uint32_t>(cell.x) * 512U) + cell.y);
			return false;
		});
		EXPECT_EQ(visited, expected) << low.x << " " << low.y;
	}
}

// The changed boxes drained over frames, a few in each frame's time, give the same boxes in the same order as one drain
TEST(ModPlantsPass, ChangedBoxesDrainedOverFramesComeInTheOrderOfOneDrain)
{
	std::deque<int> once {1, 2, 3, 4, 5, 6, 7};
	std::deque<int> framed = once;
	std::vector<int> all;
	DrainInTime(
	    once, [&all](int box) { all.push_back(box); }, [] { return false; });
	std::vector<int> spread;
	size_t frames = 0;
	while (!framed.empty())
	{
		// each frame's time is up after two boxes
		size_t inFrame = 0;
		EXPECT_GE(DrainInTime(
		              framed, [&spread](int box) { spread.push_back(box); }, [&inFrame] { return ++inFrame >= 2; }),
		          1u);
		++frames;
	}
	EXPECT_EQ(spread, all);
	EXPECT_EQ(frames, 4u);
	// a frame whose time is up at once still gives one
	std::deque<int> one {9, 10};
	EXPECT_EQ(DrainInTime(
	              one, [](int) {}, [] { return true; }),
	          1u);
	EXPECT_EQ(one.size(), 1u);
}

// A cell made again after being let go (past the most kept) is counted apart from the cells seen first
TEST(ModPlantsPass, TheCellsMadeAgainAfterBeingLetGoAreCounted)
{
	PlantCache cache;
	cache.SetMostKept(40);
	const auto grow = [](glm::u16vec2) { return std::vector<PlacedPlant>(1); };
	const View view {.distance = 30.0f, .density = 1.0f};
	const auto settle = [&](float x) {
		while (cache.Update({x, 1000.0f}, view, 7, 1000, grow))
		{
		}
	};
	settle(1000.0f);
	settle(1300.0f);
	EXPECT_EQ(cache.Remade(), 0u);
	// another place, and back: the first place's cells were let go, so coming back makes them again
	settle(1600.0f);
	const auto before = cache.Made();
	settle(1000.0f);
	EXPECT_GT(cache.Remade(), 0u);
	EXPECT_LE(cache.Remade(), cache.Made() - before);
}
