/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Where a kind of the mods' nature grows (mod_nature::placement): the global candidate grid hashed from the world's
// cells and the kind alone; the same placement twice, whole or block by block in any order, and the same candidates
// whichever box asks across a block's edge; no seam at the blocks' edges (density and nearest-neighbour distance within
// 2 m of the block lines as in the interior, edge_metric's seam statistics); kept where the pick is below h, the size
// from h; and no plant on the sea of a synthetic land or of Land1 (skipped without the game data).

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <filesystem>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "ModNatureGround.h"
#include "ModNatureHabitat.h"
#include "ModNaturePlacement.h"
#include "support/SyntheticGround.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;
namespace habitat = openblack::mod_nature::habitat;
namespace placement = openblack::mod_nature::placement;
namespace synthetic = openblack::test::synthetic_ground;

namespace
{
/// A habitat field that varies over tens of metres
float Wavy(glm::vec2 p)
{
	return 0.5f + 0.45f * std::sin(p.x / 7.3f) * std::cos(p.y / 11.1f);
}

/// The plants of a box placed block by block, the blocks visited in the given order, then put in the stable order
std::vector<placement::Plant> ByBlocks(const placement::PlacementRule& rule, std::span<const glm::ivec2> blocks,
                                       const placement::HabitatField& field)
{
	std::vector<placement::Plant> all;
	for (const auto& block : blocks)
	{
		const auto plants = placement::PlaceIn(rule, placement::BlockBox(block), field);
		all.insert(all.end(), plants.begin(), plants.end());
	}
	std::ranges::sort(all, placement::StableBefore);
	return all;
}

/// The 3 x 3 blocks from (-1, -1), out of order
std::vector<glm::ivec2> NineBlocksShuffled()
{
	std::vector<glm::ivec2> blocks;
	for (const int i : {4, 0, 8, 2, 6, 1, 7, 3, 5})
	{
		blocks.emplace_back(i / 3 - 1, i % 3 - 1);
	}
	return blocks;
}

/// Each plant's nearest neighbour's distance: a grid of 2 m buckets searched in growing rings, as edge_metric's
std::vector<float> NearestDistances(std::span<const placement::Plant> plants, const placement::Box& box)
{
	constexpr float k_Bucket = 2.0f;
	const glm::ivec2 size = glm::ivec2(glm::ceil((box.max - box.min) / k_Bucket)) + 1;
	std::vector<std::vector<size_t>> buckets(static_cast<size_t>(size.x) * static_cast<size_t>(size.y));
	const auto bucketOf = [&](glm::vec2 p) { return glm::ivec2(glm::floor((p - box.min) / k_Bucket)); };
	for (size_t i = 0; i < plants.size(); ++i)
	{
		const auto b = bucketOf(plants[i].pos);
		buckets[static_cast<size_t>(b.x) * static_cast<size_t>(size.y) + static_cast<size_t>(b.y)].push_back(i);
	}
	std::vector<float> out(plants.size(), std::numeric_limits<float>::infinity());
	for (size_t i = 0; i < plants.size(); ++i)
	{
		const auto b = bucketOf(plants[i].pos);
		for (int r = 1; r <= 8; ++r)
		{
			float best = std::numeric_limits<float>::infinity();
			for (int dx = -r; dx <= r; ++dx)
			{
				for (int dz = -r; dz <= r; ++dz)
				{
					const glm::ivec2 c = b + glm::ivec2(dx, dz);
					if (c.x < 0 || c.y < 0 || c.x >= size.x || c.y >= size.y)
					{
						continue;
					}
					for (const auto j :
					     buckets[static_cast<size_t>(c.x) * static_cast<size_t>(size.y) + static_cast<size_t>(c.y)])
					{
						const float d = glm::distance(plants[i].pos, plants[j].pos);
						if (j != i && d > 0.0f)
						{
							best = std::min(best, d);
						}
					}
				}
			}
			if (best <= static_cast<float>(r) * k_Bucket || r == 8)
			{
				out[i] = best;
				break;
			}
		}
	}
	return out;
}
} // namespace

// The cell's side is one over the square root of the density, clamped to 1e-4 to 64 a square metre: 4 -> 0.5 m,
// 0.25 -> 2 m, past 64 -> 0.125 m, 0 -> 100 m
TEST(ModNaturePlacement, CellSideByHand)
{
	EXPECT_EQ(placement::CellSide(4.0f), 0.5f);
	EXPECT_EQ(placement::CellSide(0.25f), 2.0f);
	EXPECT_EQ(placement::CellSide(1.0e9f), 0.125f);
	EXPECT_NEAR(placement::CellSide(0.0f), 100.0f, 1e-3f);
}

// A candidate is in its own cell, its pick from 0 to 1 (never 1), its variant below the kind's, its turn 0 to 2 pi; it
// comes from the cell and the kind alone (the same twice, another for another kind)
TEST(ModNaturePlacement, CandidateIsInItsCellAndFromItsPlaceAlone)
{
	const placement::PlacementRule rule {.kindSeed = habitat::KindSeed("grass"), .density = 2.0f, .variants = 5};
	const placement::PlacementRule other {.kindSeed = habitat::KindSeed("flowers"), .density = 2.0f, .variants = 5};
	const float side = placement::CellSide(rule.density);
	std::array<size_t, 5> variants {};
	size_t differ = 0;
	for (int x = -40; x < 40; ++x)
	{
		for (int z = -40; z < 40; ++z)
		{
			const auto c = placement::CandidateOf(rule, {x, z});
			EXPECT_EQ(c.cell, glm::ivec2(x, z));
			EXPECT_GE(c.pos.x, static_cast<float>(x) * side - 1e-4f);
			EXPECT_LE(c.pos.x, static_cast<float>(x + 1) * side + 1e-4f);
			EXPECT_GE(c.pos.y, static_cast<float>(z) * side - 1e-4f);
			EXPECT_LE(c.pos.y, static_cast<float>(z + 1) * side + 1e-4f);
			EXPECT_GE(c.p, 0.0f);
			EXPECT_LT(c.p, 1.0f);
			ASSERT_LT(c.variant, 5u);
			++variants.at(c.variant);
			EXPECT_GE(c.rotation, 0.0f);
			EXPECT_LE(c.rotation, 2.0f * std::numbers::pi_v<float>);
			const auto again = placement::CandidateOf(rule, {x, z});
			EXPECT_EQ(again.pos, c.pos);
			EXPECT_EQ(again.p, c.p);
			EXPECT_EQ(again.variant, c.variant);
			EXPECT_EQ(again.rotation, c.rotation);
			differ += placement::CandidateOf(other, {x, z}).p != c.p ? 1 : 0;
		}
	}
	// 6400 candidates, 1280 a variant on average
	for (const auto n : variants)
	{
		EXPECT_GT(n, 1000u);
	}
	EXPECT_GT(differ, 6000u);
	EXPECT_EQ(placement::CandidateOf({.kindSeed = 1, .density = 1.0f, .variants = 0}, {3, 4}).variant, 0u);
	EXPECT_EQ(placement::CandidateOf({.kindSeed = 1, .density = 1.0f, .variants = 1}, {3, 4}).variant, 0u);
}

// Kept where the pick is below h: none for h = 0, every candidate for h = 1 (no pick reaches 1), and at h = 0.6 exactly
// the candidates whose pick is below 0.6; in the stable order
TEST(ModNaturePlacement, KeptWherePickIsBelowH)
{
	const placement::PlacementRule rule {.kindSeed = 11, .density = 1.0f};
	const placement::Box box {.min = {-30.0f, 10.0f}, .max = {50.0f, 70.0f}};
	const auto candidates = placement::CandidatesIn(rule, box);
	// 80 x 60 m at one a square metre
	EXPECT_EQ(candidates.size(), 4800u);
	EXPECT_TRUE(placement::PlaceIn(rule, box, [](glm::vec2) { return 0.0f; }).empty());
	EXPECT_EQ(placement::PlaceIn(rule, box, [](glm::vec2) { return 1.0f; }).size(), candidates.size());
	const auto kept = placement::PlaceIn(rule, box, [](glm::vec2) { return 0.6f; });
	const auto expected = std::ranges::count_if(candidates, [](const auto& c) { return c.p < 0.6f; });
	EXPECT_EQ(static_cast<std::ptrdiff_t>(kept.size()), expected);
	for (const auto& plant : kept)
	{
		EXPECT_LT(plant.p, 0.6f);
		EXPECT_EQ(plant.h, 0.6f);
		EXPECT_TRUE(box.Holds(plant.pos));
	}
	EXPECT_TRUE(std::ranges::is_sorted(kept, placement::StableBefore));
}

// The size from h in a straight line from the edge size to the full one: edge 0.5, full 1: h 0 -> 0.5, 0.5 -> 0.75,
// 1 -> 1, clamped outside
TEST(ModNaturePlacement, SizeFactorByHand)
{
	const placement::SizeRule rule {.edge = 0.5f, .full = 1.0f};
	EXPECT_EQ(placement::SizeFactor(rule, 0.0f), 0.5f);
	EXPECT_EQ(placement::SizeFactor(rule, 0.5f), 0.75f);
	EXPECT_EQ(placement::SizeFactor(rule, 1.0f), 1.0f);
	EXPECT_EQ(placement::SizeFactor(rule, 2.0f), 1.0f);
	EXPECT_EQ(placement::SizeFactor(rule, -1.0f), 0.5f);
}

// The same placement twice; the whole box at once and its nine blocks in any order give the same plants, bit for bit
TEST(ModNaturePlacement, TheSameWholeOrBlockByBlockInAnyOrder)
{
	const placement::PlacementRule rule {.kindSeed = habitat::KindSeed("grass"), .density = 0.8f, .variants = 3};
	const placement::Box whole {.min = {-160.0f, -160.0f}, .max = {320.0f, 320.0f}};
	const auto once = placement::PlaceIn(rule, whole, Wavy);
	const auto twice = placement::PlaceIn(rule, whole, Wavy);
	ASSERT_GT(once.size(), 50000u);
	EXPECT_EQ(placement::PlacementHash(once), placement::PlacementHash(twice));
	EXPECT_EQ(once, twice);

	const auto blocks = NineBlocksShuffled();
	const auto split = ByBlocks(rule, blocks, Wavy);
	EXPECT_EQ(split.size(), once.size());
	EXPECT_EQ(split, once);
	EXPECT_EQ(placement::PlacementHash(split), placement::PlacementHash(once));
	// and the blocks backwards
	std::vector<glm::ivec2> backwards(blocks.rbegin(), blocks.rend());
	EXPECT_EQ(placement::PlacementHash(ByBlocks(rule, backwards, Wavy)), placement::PlacementHash(once));
	// another kind is another placement
	EXPECT_NE(placement::PlacementHash(placement::PlaceIn({.kindSeed = 7, .density = 0.8f, .variants = 3}, whole, Wavy)),
	          placement::PlacementHash(once));
}

// A box across a block's edge (x 150 to 170) asks the same candidates the two blocks hold there: near the edge a
// candidate is the same whichever block or box asks
TEST(ModNaturePlacement, ABoxAcrossABlockEdgeAsksTheSameCandidates)
{
	const placement::PlacementRule rule {.kindSeed = 5, .density = 3.0f, .variants = 2};
	const placement::Box across {.min = {150.0f, 0.0f}, .max = {170.0f, 160.0f}};
	const auto asked = placement::PlaceIn(rule, across, Wavy);
	const std::array<glm::ivec2, 2> blocks {glm::ivec2(1, 0), glm::ivec2(0, 0)};
	auto fromBlocks = ByBlocks(rule, blocks, Wavy);
	std::erase_if(fromBlocks, [&across](const auto& plant) { return !across.Holds(plant.pos); });
	ASSERT_GT(asked.size(), 3000u);
	EXPECT_EQ(asked, fromBlocks);
	// both sides of the edge are there
	EXPECT_TRUE(std::ranges::any_of(asked, [](const auto& plant) { return plant.pos.x < 160.0f; }));
	EXPECT_TRUE(std::ranges::any_of(asked, [](const auto& plant) { return plant.pos.x >= 160.0f; }));
}

// No seam: on a uniform h of 0.6 at 0.5 candidates a square metre over 3 x 3 blocks (480 m, placed block by block), the
// density and the mean nearest-neighbour distance within 2 m of the block lines (x, z = 160, 320) are the interior's, by
// edge_metric's seam check (a FAIL only past 10% and a z-score of 3). Band area 8 x 480 x 2 - 8 x 8 = 7616 m2, about
// 2285 plants; the whole about 0.3 x 230400 = 69120
TEST(ModNaturePlacement, NoSeamAtTheBlocksEdges)
{
	const placement::PlacementRule rule {.kindSeed = habitat::KindSeed("grass"), .density = 0.5f};
	std::vector<glm::ivec2> blocks;
	for (int x = 0; x < 3; ++x)
	{
		for (int z = 0; z < 3; ++z)
		{
			blocks.emplace_back(x, z);
		}
	}
	const auto plants = ByBlocks(rule, blocks, [](glm::vec2) { return 0.6f; });
	const placement::Box box {.min = {0.0f, 0.0f}, .max = {480.0f, 480.0f}};
	EXPECT_NEAR(static_cast<double>(plants.size()), 69120.0, 0.02 * 69120.0);

	constexpr float k_Band = 2.0f;
	const std::array<float, 2> lines {160.0f, 320.0f};
	const auto nearLine = [&lines](float v) {
		return std::ranges::any_of(lines, [v](float line) { return std::abs(v - line) <= k_Band; });
	};
	const double bandArea = 2.0 * (2.0 * 2.0 * k_Band) * 480.0 - (2.0 * 2.0 * k_Band) * (2.0 * 2.0 * k_Band);
	const double inArea = 480.0 * 480.0 - bandArea;
	const auto nearest = NearestDistances(plants, box);
	size_t inBand = 0;
	size_t inside = 0;
	double nnBand = 0.0;
	double nnIn = 0.0;
	size_t keptBand = 0;
	size_t keptIn = 0;
	std::vector<double> interior;
	for (size_t i = 0; i < plants.size(); ++i)
	{
		const auto pos = plants[i].pos;
		const bool band = nearLine(pos.x) || nearLine(pos.y);
		(band ? inBand : inside) += 1;
		// as edge_metric: the distances of plants at least 3 m inside the box
		const bool keep = pos.x > 3.0f && pos.x < 477.0f && pos.y > 3.0f && pos.y < 477.0f && std::isfinite(nearest[i]);
		if (!keep)
		{
			continue;
		}
		if (band)
		{
			nnBand += nearest[i];
			++keptBand;
		}
		else
		{
			nnIn += nearest[i];
			++keptIn;
			interior.push_back(nearest[i]);
		}
	}
	ASSERT_GT(keptBand, 1500u);
	ASSERT_GT(keptIn, 50000u);
	const double densityBand = static_cast<double>(inBand) / bandArea;
	const double densityIn = static_cast<double>(inside) / inArea;
	const double expected = densityIn * bandArea;
	const double densityZ = (static_cast<double>(inBand) - expected) / std::sqrt(expected);
	const double ratioDensity = densityBand / densityIn;
	EXPECT_FALSE(std::abs(ratioDensity - 1.0) > 0.10 && std::abs(densityZ) > 3.0)
	    << "density band " << densityBand << " interior " << densityIn << " z " << densityZ;

	nnBand /= static_cast<double>(keptBand);
	nnIn /= static_cast<double>(keptIn);
	double variance = 0.0;
	for (const double d : interior)
	{
		variance += (d - nnIn) * (d - nnIn);
	}
	const double sd = std::sqrt(variance / static_cast<double>(interior.size()));
	const double nnZ = std::abs(nnBand - nnIn) / (sd / std::sqrt(static_cast<double>(keptBand)));
	const double ratioNn = nnBand / nnIn;
	EXPECT_FALSE(std::abs(ratioNn - 1.0) > 0.10 && nnZ > 3.0) << "nn band " << nnBand << " interior " << nnIn << " z " << nnZ;
	// and closer than the check asks: the band is the interior within 5%
	EXPECT_NEAR(ratioDensity, 1.0, 0.05);
	EXPECT_NEAR(ratioNn, 1.0, 0.05);
}

// The dump's path: a box off the block grid's corners (3Indiangodland's river box, x 2400 to 2880, z 2880 to 3360) cut into
// its block parts (15 to 17 by 18 to 20: nine, the empty parts at x = 2880 and z = 3360 left out) and placed part after
// part at 2 candidates a square metre on a uniform h of 0.6: the parts cover the box once, no candidate comes twice,
// the plants are the whole box's, and the density within 2 m of the block lines (x 2560, 2720; z 3040, 3200) is the
// interior's within 5% (band 7616 m2, about 9100 plants, so 1% a standard deviation)
TEST(ModNaturePlacement, TheDumpsBlockPartsPlaceTheBoxOnce)
{
	const placement::Box box {.min = {2400.0f, 2880.0f}, .max = {2880.0f, 3360.0f}};
	const auto parts = placement::BlockPartsOf(box);
	ASSERT_EQ(parts.size(), 9u);
	double area = 0.0;
	for (const auto& part : parts)
	{
		area += static_cast<double>(part.max.x - part.min.x) * static_cast<double>(part.max.y - part.min.y);
	}
	EXPECT_EQ(area, 480.0 * 480.0);

	const placement::PlacementRule rule {.kindSeed = habitat::KindSeed("grass"), .density = 2.0f};
	const auto uniform = [](glm::vec2) { return 0.6f; };
	std::vector<placement::Plant> plants;
	for (const auto& part : parts)
	{
		const auto placed = placement::PlaceIn(rule, part, uniform);
		plants.insert(plants.end(), placed.begin(), placed.end());
	}
	std::ranges::sort(plants, placement::StableBefore);
	const auto twice = std::ranges::adjacent_find(plants, [](const auto& a, const auto& b) { return a.cell == b.cell; });
	EXPECT_EQ(twice, plants.end());
	EXPECT_EQ(plants, placement::PlaceIn(rule, box, uniform));

	const std::array<float, 2> linesX {2560.0f, 2720.0f};
	const std::array<float, 2> linesZ {3040.0f, 3200.0f};
	const auto near = [](std::span<const float> lines, float v) {
		return std::ranges::any_of(lines, [v](float line) { return std::abs(v - line) <= 2.0f; });
	};
	const size_t inBand = static_cast<size_t>(std::ranges::count_if(
	    plants, [&](const auto& plant) { return near(linesX, plant.pos.x) || near(linesZ, plant.pos.y); }));
	const double bandArea = 2.0 * 8.0 * 480.0 - 8.0 * 8.0;
	const double ratio =
	    (static_cast<double>(inBand) / bandArea) / (static_cast<double>(plants.size() - inBand) / (480.0 * 480.0 - bandArea));
	EXPECT_NEAR(ratio, 1.0, 0.05) << inBand << " of " << plants.size();
}

// On a land's ground, with the habitat's every part on (warp layers, fringe blur and noise, patches), the placement is
// the same whole or block by block
TEST(ModNaturePlacement, OnTheGroundTheSameWholeOrBlockByBlock)
{
	auto land = synthetic::VariedLand(4);
	const auto sources = land->Sources();
	const habitat::Habitat kind {
	    .growth = {1.0f, 0.0f, 0.5f, 0.25f, 1.0f, 0.0f, 0.75f, 0.1f, 1.0f, 0.3f},
	    .softening = {.warps = {{.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0},
	                            {.amplitude = 1.0f, .wavelength = 3.0f, .seed = 1}},
	                  .fringeBlur = 2.0f,
	                  .fringeNoiseAmplitude = 0.2f,
	                  .fringeNoiseWavelength = 6.0f},
	    .patches = {.wavelength = 25.0f, .coverage = 0.6f, .softness = 0.3f},
	    .kindSeed = habitat::KindSeed("grass"),
	};
	const placement::PlacementRule rule {.kindSeed = kind.kindSeed, .density = 0.3f, .variants = 4};
	const auto whole = placement::PlaceOnGround(sources, kind, rule, {.min = {0.0f, 0.0f}, .max = {320.0f, 320.0f}});
	ASSERT_GT(whole.size(), 1000u);
	std::vector<placement::Plant> split;
	for (const auto& block : {glm::ivec2(1, 1), glm::ivec2(0, 1), glm::ivec2(1, 0), glm::ivec2(0, 0)})
	{
		const auto plants = placement::PlaceOnGround(sources, kind, rule, placement::BlockBox(block));
		split.insert(split.end(), plants.begin(), plants.end());
	}
	std::ranges::sort(split, placement::StableBefore);
	EXPECT_EQ(split, whole);
	EXPECT_EQ(placement::PlacementHash(split), placement::PlacementHash(whole));
	for (const auto& plant : whole)
	{
		EXPECT_EQ(plant.h, habitat::HabitatAt(sources, kind, plant.pos).h);
	}
}

// No plant on the sea of a synthetic land (cells below x = 12 at altitude 2, coast fade 0), for a kind asking for
// everything: the coast fade alone is the water's edge
TEST(ModNaturePlacement, NoPlantOnTheSea)
{
	auto land = synthetic::MakeLand(2, [](int x, int) { return synthetic::Cell(x < 12 ? 2 : (x == 12 ? 3 : 100)); });
	land->countries = {synthetic::Uniform(0, 1, 128)};
	const auto sources = land->Sources();
	const habitat::Habitat greedy {
	    .growth = {1.0f, 1.0f},
	    .softening = {.warps = {{.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0}}, .fringeBlur = 4.0f},
	    .altitude = {.min = -1000.0f, .max = std::nullopt, .ease = 0.0f},
	    .slope = {},
	    .shoreRamp = 0.0f,
	};
	const auto plants = placement::PlaceOnGround(sources, greedy, {.kindSeed = 3, .density = 1.0f},
	                                             {.min = {0.0f, 0.0f}, .max = {320.0f, 320.0f}});
	// the land beyond x of about 115 m: about 205 x 320 = 65600 plants
	EXPECT_GT(plants.size(), 50000u);
	for (const auto& plant : plants)
	{
		ASSERT_GT(ground::ShoreAt(sources, plant.pos), 0.0f) << plant.pos.x << ", " << plant.pos.y;
	}
}

// The same on Land1's own ground: every candidate over the whole land at 0.002 a square metre, a kind growing on every
// material at any altitude and coast fade; no kept plant where the coast fade is 0, and the land does have sea there
TEST(ModNaturePlacement, NoPlantOnLand1sSea)
{
	const auto path = synthetic::Land1Path();
	if (!std::filesystem::exists(path))
	{
		GTEST_SKIP() << "no Land1.lnd at " << path.string();
	}
	const auto file = std::make_unique<lnd::LNDFile>();
	ASSERT_EQ(file->Open(path), lnd::LNDResult::Success);
	const auto land = ground::GroundOfFile(*file);
	const auto sources = land.Sources();
	const habitat::Habitat greedy {
	    .growth = std::vector<float>(file->GetMaterials().size(), 1.0f),
	    .softening = {.warps = {{.amplitude = 2.0f, .wavelength = 8.0f, .seed = 0}}, .fringeBlur = 3.0f},
	    .altitude = {.min = -1000.0f, .max = std::nullopt, .ease = 0.0f},
	    .slope = {},
	    .shoreRamp = 0.0f,
	};
	const placement::PlacementRule rule {.kindSeed = 1, .density = 0.002f};
	const float side = static_cast<float>(land.blocksPerSide) * placement::k_BlockSize;
	const placement::Box box {.min = {0.0f, 0.0f}, .max = {side, side}};
	size_t sea = 0;
	for (const auto& candidate : placement::CandidatesIn(rule, box))
	{
		sea += habitat::HabitatAt(sources, greedy, candidate.pos).water ? 1 : 0;
	}
	EXPECT_GT(sea, 100u);
	const auto plants = placement::PlaceOnGround(sources, greedy, rule, box);
	EXPECT_GT(plants.size(), 100u);
	for (const auto& plant : plants)
	{
		ASSERT_GT(ground::ShoreAt(sources, plant.pos), 0.0f) << plant.pos.x << ", " << plant.pos.y;
	}
}

// The thinning's pick q = p / h: 0 at p 0, below 1 for every kept plant (p < h), 1 where h is 0; and for the kept
// plants of a place of h (p even below h), a share s draws the share s of them, so the density drawn is h x s: of the
// 10000 picks p = (i + 0.5) / 10000 kept by h, those of q below s are within one of h x s x 10000
TEST(ModNaturePlacement, ThinningByPOverHDrawsHTimesTheShare)
{
	EXPECT_EQ(placement::ThinPick(0.0f, 0.5f), 0.0f);
	EXPECT_FLOAT_EQ(placement::ThinPick(0.25f, 0.5f), 0.5f);
	EXPECT_EQ(placement::ThinPick(0.1f, 0.0f), 1.0f);
	EXPECT_EQ(placement::ThinPick(0.1f, -1.0f), 1.0f);
	EXPECT_LT(placement::ThinPick(0.4999999f, 0.5f), 1.0f);
	EXPECT_LT(placement::ThinPick(0.5f, 0.5f), 1.0f);
	constexpr int k_Picks = 10000;
	for (const float h : {0.1f, 0.35f, 0.8f, 1.0f})
	{
		for (const float share : {0.05f, 0.3f, 0.75f, 1.0f})
		{
			int drawn = 0;
			for (int i = 0; i < k_Picks; ++i)
			{
				const float p = (static_cast<float>(i) + 0.5f) / static_cast<float>(k_Picks);
				if (p < h && placement::ThinPick(p, h) < share)
				{
					++drawn;
				}
			}
			EXPECT_NEAR(static_cast<float>(drawn), h * share * static_cast<float>(k_Picks), 1.0f) << h << " " << share;
		}
	}
}
