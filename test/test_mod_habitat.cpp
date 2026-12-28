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
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#include "ModHabitat.h"
#include "ModHabitatFile.h"

using namespace openblack::mod_habitat;

namespace
{
/// A synthetic land's reads: fertility a slope of x (0 at x = 0 to 1 at 400 m) with a step at z = 200 m, sand past
/// x = 300 m, and a slope in degrees of z / 10
TileReads SyntheticReads()
{
	return {
	    .ground =
	        [](glm::vec2 p) {
		        return GroundRead {.fertility = std::clamp(p.x / 400.0f, 0.0f, 1.0f) * (p.y < 200.0f ? 1.0f : 0.5f),
		                           .sand = p.x > 300.0f ? 1.0f : 0.0f};
	        },
	    .slopeByte = [](glm::vec2 p) { return SlopeByte(p.y / 10.0f); },
	};
}

/// A footprint: a triangle at 100 m; a path from (0, 300) to (400, 300), 3 m wide, at full strength, and a fainter one
const std::vector<Triangle> k_Built {{{100.0f, 100.0f}, {120.0f, 100.0f}, {100.0f, 120.0f}}};
const std::vector<PathSegment> k_Paths {{.a = {0.0f, 300.0f}, .b = {400.0f, 300.0f}, .width = 3.0f, .strength = 1.0f},
                                        {.a = {300.0f, 0.0f}, .b = {300.0f, 400.0f}, .width = 5.0f, .strength = 0.4f}};
const Over k_Over {.built = k_Built, .paths = k_Paths};
} // namespace

// Each channel's byte is its value over its step, rounded and clamped: metres in quarters (3 m is 12, past 63.75 m
// 255), degrees in halves (30.2 is 60), shares out of 255
TEST(ModHabitat, TheChannelsHoldTheirValuesInSteps)
{
	EXPECT_EQ(MetresByte(3.0f), 12);
	EXPECT_EQ(MetresByte(3.1f), 12);
	EXPECT_EQ(MetresByte(100.0f), 255);
	EXPECT_EQ(MetresByte(-1.0f), 0);
	EXPECT_FLOAT_EQ(MetresOf(12), 3.0f);
	EXPECT_EQ(SlopeByte(30.2f), 60);
	EXPECT_FLOAT_EQ(SlopeOf(60), 30.0f);
	EXPECT_EQ(ShareByte(1.0f), 255);
	EXPECT_EQ(ShareByte(0.5f), 128);
}

// A point inside a triangle is 0 from it; outside, the distance to its nearest edge: (5, -3) is 3 below the edge from
// (0, 0) to (10, 0), and a segment's end is a point
TEST(ModHabitat, TheDistancesToTheFeaturesAreExact)
{
	const Triangle triangle {{0.0f, 0.0f}, {10.0f, 0.0f}, {0.0f, 10.0f}};
	EXPECT_FLOAT_EQ(DistanceToTriangle({2.0f, 2.0f}, triangle), 0.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({5.0f, -3.0f}, triangle), 3.0f);
	EXPECT_FLOAT_EQ(DistanceToSegment({13.0f, 4.0f}, {{0.0f, 0.0f}, {10.0f, 0.0f}}), 5.0f);
}

// The field is the exact distance to the nearest feature wherever it is near, within a quarter of a metre (one step of
// the channel) at every texel: no band where one way of measuring meets another; past the reach, the reach
TEST(ModHabitat, TheDistanceFieldIsTheNearestFeaturesDistanceEverywhere)
{
	constexpr int k_Side = 96;
	const std::vector<Segment> segments {{{40.0f, 40.0f}, {200.0f, 120.0f}}, {{300.0f, 300.0f}, {310.0f, 420.0f}}};
	const std::vector<Triangle> triangles {{{100.0f, 300.0f}, {160.0f, 310.0f}, {120.0f, 380.0f}}};
	constexpr float k_Reach = 64.0f;
	const auto field = DistanceField(k_Side, k_TexelMetres, segments, triangles, k_Reach);
	ASSERT_EQ(field.size(), static_cast<size_t>(k_Side * k_Side));
	float worst = 0.0f;
	for (int x = 0; x < k_Side; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			const glm::vec2 p((static_cast<float>(x) + 0.5f) * k_TexelMetres, (static_cast<float>(z) + 0.5f) * k_TexelMetres);
			float exact = std::numeric_limits<float>::infinity();
			for (const auto& s : segments)
			{
				exact = std::min(exact, DistanceToSegment(p, s));
			}
			for (const auto& t : triangles)
			{
				exact = std::min(exact, DistanceToTriangle(p, t));
			}
			const float expected = std::min(exact, k_Reach);
			worst = std::max(worst, std::abs(field[(static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z)] - expected));
		}
	}
	EXPECT_LE(worst, k_MetresStep);
	EXPECT_FLOAT_EQ(DistanceField(4, k_TexelMetres, {}, {}, k_Reach).front(), k_Reach);
}

// The blur keeps a flat field flat and a sum's mean: a single 1 in a field of 0s spreads, still adding up to 1 away
// from the edges
TEST(ModHabitat, TheBlurSpreadsAndKeepsTheMean)
{
	constexpr int k_Side = 21;
	std::vector<float> flat(k_Side * k_Side, 0.7f);
	for (const float value : Blurred(flat, k_Side, 1.0f))
	{
		EXPECT_NEAR(value, 0.7f, 1e-5f);
	}
	std::vector<float> spot(k_Side * k_Side, 0.0f);
	spot[(10 * k_Side) + 10] = 1.0f;
	const auto blurred = Blurred(spot, k_Side, 1.0f);
	float sum = 0.0f;
	for (const float value : blurred)
	{
		sum += value;
	}
	EXPECT_NEAR(sum, 1.0f, 1e-5f);
	EXPECT_LT(blurred[(10 * k_Side) + 10], 0.2f);
	EXPECT_GT(blurred[(11 * k_Side) + 10], 0.0f);
}

// A whole map built tile by tile in any order, or in strips of a few rows, is the same, byte for byte, as the
// fertility blurred over the whole grid at once, the sand, the slope and the footprints' distance read at each texel:
// no seam at the tiles' or the strips' borders
TEST(ModHabitat, TheTilesMakeTheWholeMapByteForByte)
{
	constexpr int k_Side = 80; // two and a half tiles a side: the last tile cut by the edge
	const auto reads = SyntheticReads();
	auto forwards = MapOf(k_Side, {}, {});
	BuildAll(forwards, reads, k_Over);
	auto backwards = MapOf(k_Side, {}, {});
	for (int x = 2; x >= 0; --x)
	{
		for (int z = 2; z >= 0; --z)
		{
			BuildTile(backwards, {x, z}, reads, k_Over);
		}
	}
	EXPECT_EQ(forwards.ground, backwards.ground);
	EXPECT_EQ(forwards.paths, backwards.paths);
	auto strips = MapOf(k_Side, {}, {});
	for (int x = 0; x < k_Side; x += 7)
	{
		BuildRect(strips, {x, 0}, {std::min(k_Side - 1, x + 6), k_Side - 1}, reads, k_Over);
	}
	EXPECT_EQ(forwards.ground, strips.ground);
	EXPECT_EQ(forwards.paths, strips.paths);
	std::vector<float> raw(static_cast<size_t>(k_Side * k_Side));
	for (int x = 0; x < k_Side; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			raw[(static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z)] = RawGroundOf(reads, x, z).fertility;
		}
	}
	const auto whole = Blurred(raw, k_Side, (k_FertilityBlurMetres / 2.355f) / k_TexelMetres);
	int differing = 0;
	for (int x = 0; x < k_Side; ++x)
	{
		for (int z = 0; z < k_Side; ++z)
		{
			const auto at = (static_cast<size_t>(x) * k_Side) + static_cast<size_t>(z);
			const glm::vec2 centre((static_cast<float>(x) + 0.5f) * k_TexelMetres,
			                       (static_cast<float>(z) + 0.5f) * k_TexelMetres);
			differing += forwards.ground[(at * 4) + 0] != MetresByte(DistanceToNearest(centre, k_Built, k_BuiltReach)) ? 1 : 0;
			differing += forwards.ground[(at * 4) + 1] != ShareByte(RawGroundOf(reads, x, z).sand) ? 1 : 0;
			differing += forwards.ground[(at * 4) + 2] != ShareByte(whole[at]) ? 1 : 0;
			differing += forwards.ground[(at * 4) + 3] != reads.slopeByte(centre) ? 1 : 0;
		}
	}
	EXPECT_EQ(differing, 0);
	// on the footprint 0 m, far from it the most, 8 m
	EXPECT_FLOAT_EQ(TexelAt(forwards, 21, 21).built, 0.0f);
	EXPECT_FLOAT_EQ(TexelAt(forwards, 60, 10).built, k_BuiltReach);
	// by the full path (its centre line at z = 300: texel 59's centre 2.5 m from it, 1 m past its 1.5 m half width),
	// far from it, and by both (texel 60, 60: 1 m past the full one's edge, on the 5 m wide faint one's: the nearer
	// edge's strength, 0.4)
	EXPECT_FLOAT_EQ(TexelAt(forwards, 10, 59).path, 1.0f);
	EXPECT_FLOAT_EQ(TexelAt(forwards, 10, 59).pathStrength, 1.0f);
	EXPECT_FLOAT_EQ(TexelAt(forwards, 10, 50).path, k_BuiltReach);
	EXPECT_FLOAT_EQ(TexelAt(forwards, 10, 50).pathStrength, 0.0f);
	EXPECT_FLOAT_EQ(TexelAt(forwards, 60, 60).path, 0.0f);
	EXPECT_NEAR(TexelAt(forwards, 60, 60).pathStrength, 0.4f, 0.5f / 255.0f);
}

// A path keeps 1 - its strength of the grass on it, rising to all over 2 m from its edge: half way, at 1 m, 1 - s / 2;
// the nearest path's edge and its strength, the strongest of those as near; with none, the reach and none
TEST(ModHabitat, APathBaresTheGrassByItsStrength)
{
	EXPECT_FLOAT_EQ(NotPathOf(0.0f, 1.0f), 0.0f);
	EXPECT_FLOAT_EQ(NotPathOf(0.0f, 0.4f), 0.6f);
	EXPECT_FLOAT_EQ(NotPathOf(1.0f, 1.0f), 0.5f);
	EXPECT_FLOAT_EQ(NotPathOf(2.0f, 1.0f), 1.0f);
	const auto near = NearestPathOf({100.0f, 302.5f}, k_Paths, k_BuiltReach);
	EXPECT_FLOAT_EQ(near.metres, 1.0f);
	EXPECT_FLOAT_EQ(near.strength, 1.0f);
	const auto crossing = NearestPathOf({300.0f, 300.0f}, k_Paths, k_BuiltReach);
	EXPECT_FLOAT_EQ(crossing.metres, 0.0f);
	EXPECT_FLOAT_EQ(crossing.strength, 1.0f);
	const auto none = NearestPathOf({50.0f, 50.0f}, {}, k_BuiltReach);
	EXPECT_FLOAT_EQ(none.metres, k_BuiltReach);
	EXPECT_FLOAT_EQ(none.strength, 0.0f);
	// where a path meets a building the two multiply: one clearing, no edge between them
	const Texel both {.built = 0.0f, .sand = 0.0f, .fertility = 0.5f, .slope = 5.0f, .path = 0.0f, .pathStrength = 1.0f};
	EXPECT_FLOAT_EQ(CoverOf(both), 0.0f);
}

// The water lies in its own two bytes, the fields' metres, the far water's 63.75 m; a map before its tiles are made
// has nothing built near
TEST(ModHabitat, TheMapHoldsTheWatersMetres)
{
	const std::vector<float> fresh {0.0f, 3.0f, 70.0f, 10.0f};
	const std::vector<float> sea {63.75f, 1.0f, 0.5f, 2.0f};
	const auto map = MapOf(2, fresh, sea);
	EXPECT_FLOAT_EQ(TexelAt(map, 0, 1).fresh, 3.0f);
	EXPECT_FLOAT_EQ(TexelAt(map, 1, 0).fresh, k_MostMetres);
	EXPECT_FLOAT_EQ(TexelAt(map, 1, 1).sea, 2.0f);
	EXPECT_FLOAT_EQ(TexelAt(map, 0, 0).built, k_BuiltReach);
	EXPECT_FLOAT_EQ(TexelAt(map, 5, 5).fresh, k_MostMetres);
}

// The ease is 1 in its range and falls by a smooth step outside it: half way down at half the ease (0.5), 0 past it;
// an open end never falls
TEST(ModHabitat, TheEaseIsSoftOutsideItsRange)
{
	EXPECT_FLOAT_EQ(Ease(2.0f, 0.0f, 4.0f, 2.0f), 1.0f);
	EXPECT_FLOAT_EQ(Ease(5.0f, 0.0f, 4.0f, 2.0f), 0.5f);
	EXPECT_FLOAT_EQ(Ease(6.0f, 0.0f, 4.0f, 2.0f), 0.0f);
	EXPECT_FLOAT_EQ(Ease(1000.0f, 20.0f, std::numeric_limits<float>::infinity(), 10.0f), 1.0f);
	EXPECT_FLOAT_EQ(Ease(15.0f, 20.0f, std::numeric_limits<float>::infinity(), 10.0f), 0.5f);
}

// At the default strength (0.5) the slope keeps all the grass up to 25 degrees, 0.7 half way to 60 (42.5: 1 - 0.6 x
// 0.5), 0.4 at 60, 0.2 at 67.5 (0.4 x (1 - 0.5)) and none from 75: one soft rule of the slope alone, no step
TEST(ModHabitat, TheSlopeThinsTheGrassSoftlyToTheCliffs)
{
	EXPECT_FLOAT_EQ(SlopeCoverOf(10.0f), 1.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(25.0f), 1.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(42.5f), 0.7f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(60.0f), 0.4f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(67.5f), 0.2f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(75.0f), 0.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(90.0f), 0.0f);
}

// The slope setting's strength moves the falloff's start from 40 degrees (0) to 10 (1) and what it takes at 60 from
// none to all (1.2 x the strength, at most 1); the cliffs from 60 to 75 thin what is left at every strength
TEST(ModHabitat, TheSlopeSettingMovesTheFalloff)
{
	EXPECT_FLOAT_EQ(SlopeFalloffOf(0.0f).start, 40.0f);
	EXPECT_FLOAT_EQ(SlopeFalloffOf(0.0f).taken, 0.0f);
	EXPECT_FLOAT_EQ(SlopeFalloffOf(0.5f).start, 25.0f);
	EXPECT_FLOAT_EQ(SlopeFalloffOf(0.5f).taken, 0.6f);
	EXPECT_FLOAT_EQ(SlopeFalloffOf(1.0f).start, 10.0f);
	EXPECT_FLOAT_EQ(SlopeFalloffOf(1.0f).taken, 1.0f);
	// none: all the grass up to 60, then half at 67.5 and none at 75 (the cliffs alone)
	EXPECT_FLOAT_EQ(SlopeCoverOf(45.0f, 0.0f), 1.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(60.0f, 0.0f), 1.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(67.5f, 0.0f), 0.5f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(75.0f, 0.0f), 0.0f);
	// all: half the grass half way from 10 to 60 (35 degrees), none from 60
	EXPECT_FLOAT_EQ(SlopeCoverOf(10.0f, 1.0f), 1.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(35.0f, 1.0f), 0.5f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(60.0f, 1.0f), 0.0f);
	EXPECT_FLOAT_EQ(SlopeCoverOf(67.5f, 1.0f), 0.0f);
	// the cover takes the strength it is given
	const Texel steep {.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.6f, .slope = 35.0f};
	// (and the steep-and-poor rule's 0.8 at 35 degrees on fertility 0.6: 1 - 0.4 x 0.5)
	EXPECT_FLOAT_EQ(CoverOf(steep, 1.0f), 0.4f);
	EXPECT_FLOAT_EQ(CoverOf(steep, 0.0f), 0.8f);
}

// The cover keeps the grass where it grows today: on any fertility, off the buildings (half at 1 m from one: a smooth
// step over 2 m), off the sand (half at a share of 0.45), and by the slope
TEST(ModHabitat, TheCoverKeepsTodaysGrassBarOnTheMasks)
{
	const Texel open {.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.0f, .slope = 10.0f};
	EXPECT_FLOAT_EQ(CoverOf(open), 1.0f);
	EXPECT_FLOAT_EQ(CoverOf({.built = 1.0f, .sand = 0.0f, .fertility = 0.6f, .slope = 10.0f}), 0.5f);
	EXPECT_FLOAT_EQ(CoverOf({.built = 0.0f, .sand = 0.0f, .fertility = 1.0f, .slope = 10.0f}), 0.0f);
	EXPECT_FLOAT_EQ(CoverOf({.built = k_BuiltReach, .sand = 0.45f, .fertility = 0.6f, .slope = 10.0f}), 0.5f);
	EXPECT_FLOAT_EQ(CoverOf({.built = k_BuiltReach, .sand = 1.0f, .fertility = 0.6f, .slope = 10.0f}), 0.0f);
	// 0.4 by the slope, times 0.6 for the steep and poor ground
	EXPECT_FLOAT_EQ(CoverOf({.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.6f, .slope = 60.0f}), 0.24f);
}

// A row's weight is the product of its ranges' eases: the example reeds (fresh water within 4 m, 20 m from the sea at
// least, a sand share of 0.2 at most, 20 degrees at most) take a bank whole, half at 5 m from the water (1 m past their
// 4 over the 2 m ease), none on sand (0.5: 0.3 past their 0.2, the whole ease) nor at a river's mouth (3 m from the sea:
// 17 m short of their 20 over a 10 m ease); a row with no likes is open everywhere
TEST(ModHabitat, ARowsWeightIsItsLikesEases)
{
	Likes reeds;
	reeds.fresh.most = 4.0f;
	reeds.sea.least = 20.0f;
	reeds.sand.most = 0.2f;
	reeds.slope.most = 20.0f;
	EXPECT_TRUE(reeds.Any());
	EXPECT_TRUE(reeds.OfWater());
	EXPECT_FALSE(Likes {}.Any());
	const Texel bank {.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.5f, .slope = 5.0f, .fresh = 2.0f, .sea = 63.75f};
	EXPECT_FLOAT_EQ(WeightOf(bank, reeds), 1.0f);
	auto further = bank;
	further.fresh = 5.0f;
	EXPECT_FLOAT_EQ(WeightOf(further, reeds), 0.5f);
	auto sandy = bank;
	sandy.sand = 0.5f;
	EXPECT_FLOAT_EQ(WeightOf(sandy, reeds), 0.0f);
	auto mouth = bank;
	mouth.sea = 3.0f;
	EXPECT_FLOAT_EQ(WeightOf(mouth, reeds), 0.0f);
	EXPECT_FLOAT_EQ(WeightOf(mouth, Likes {}), 1.0f);
}

// The liked rows share a texel in their order, each no more than the ones before left: two rows both liking it whole
// give the first all and the second none; the catch-all takes what is left, picked past their sum
TEST(ModHabitat, TheLikedRowsShareInTheirOrderAndTheCatchAllTakesTheRest)
{
	Likes near;
	near.fresh.most = 4.0f;
	Likes any;
	any.slope.most = 90.0f;
	const Texel half {.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.5f, .slope = 5.0f, .fresh = 5.0f, .sea = 63.75f};
	const std::array<Likes, 2> rows {near, any};
	const auto shares = SharesOf(half, rows);
	EXPECT_FLOAT_EQ(shares.at(0), 0.5f);
	EXPECT_FLOAT_EQ(shares.at(1), 0.5f);
	EXPECT_FLOAT_EQ(shares.at(2), 0.0f);
	EXPECT_EQ(RowPicked(shares, 0.2f), 1U);
	EXPECT_EQ(RowPicked(shares, 0.7f), 2U);
	const std::array<float, 3> some {0.3f, 0.0f, 0.0f};
	EXPECT_EQ(RowPicked(some, 0.5f), 0U);
}

// Steep and poor ground: up to 25 degrees nothing, at 35 (half the ease) 1 - 0.7 x 0.5 on fertility 0.3, from 45 the
// fertility itself; a fertile slope keeps all
TEST(ModHabitat, SteepAndPoorGroundThinsTheGrass)
{
	EXPECT_FLOAT_EQ(SteepPoorOf(10.0f, 0.3f), 1.0f);
	EXPECT_FLOAT_EQ(SteepPoorOf(25.0f, 0.3f), 1.0f);
	EXPECT_FLOAT_EQ(SteepPoorOf(35.0f, 0.3f), 0.65f);
	EXPECT_FLOAT_EQ(SteepPoorOf(45.0f, 0.3f), 0.3f);
	EXPECT_FLOAT_EQ(SteepPoorOf(60.0f, 0.3f), 0.3f);
	EXPECT_FLOAT_EQ(SteepPoorOf(60.0f, 1.0f), 1.0f);
}

// The over rows split a texel among those that like it: weights 0.5 and 1 (1.5 in all) give a third and two thirds; four
// liking it whole a quarter each; one alone (or weights under 1 in all) its weight, the rest left to no over row
TEST(ModHabitat, TheOverRowsSplitATexelAmongThoseThatLikeIt)
{
	Likes near;
	near.fresh.most = 4.0f;
	Likes any;
	any.slope.most = 90.0f;
	const Texel half {.built = k_BuiltReach, .sand = 0.0f, .fertility = 0.5f, .slope = 5.0f, .fresh = 5.0f, .sea = 63.75f};
	const std::array<Likes, 2> two {near, any};
	const auto shares = OverSharesOf(half, two);
	EXPECT_FLOAT_EQ(shares.at(0), 0.5f / 1.5f);
	EXPECT_FLOAT_EQ(shares.at(1), 1.0f / 1.5f);
	const std::array<Likes, 4> four {any, any, any, any};
	const auto quarters = OverSharesOf(half, four);
	EXPECT_FLOAT_EQ(quarters.at(0), 0.25f);
	EXPECT_FLOAT_EQ(quarters.at(3), 0.25f);
	EXPECT_FLOAT_EQ(quarters.at(4), 0.0f);
	const std::array<Likes, 1> alone {near};
	EXPECT_FLOAT_EQ(OverSharesOf(half, alone).at(0), 0.5f);
	EXPECT_EQ(RowPicked(OverSharesOf(half, alone), 0.7f), 0U);
}

// The building mask by the metres to the nearest footprint: 0 on one, half at 1 m, all from 2 m
TEST(ModHabitat, TheBuildingMaskIsSoftAroundAFootprint)
{
	const std::vector<Triangle> footprint {{{0.0f, 0.0f}, {10.0f, 0.0f}, {0.0f, 10.0f}}};
	EXPECT_FLOAT_EQ(NotBuiltOf(DistanceToNearest({2.0f, 2.0f}, footprint, k_BuiltReach)), 0.0f);
	EXPECT_FLOAT_EQ(NotBuiltOf(DistanceToNearest({5.0f, -1.0f}, footprint, k_BuiltReach)), 0.5f);
	EXPECT_FLOAT_EQ(NotBuiltOf(DistanceToNearest({5.0f, -3.0f}, footprint, k_BuiltReach)), 1.0f);
	EXPECT_FLOAT_EQ(DistanceToNearest({5.0f, -3.0f}, {}, k_BuiltReach), k_BuiltReach);
}

// The land's painted habitat takes the place of the computed fertility and the vegetation where it paints: wholly in a
// painted block's middle (fertility 204: (204 - 1) / 254 = 0.799; vegetation 1: none), untouched away from it
TEST(ModHabitat, ThePaintedHabitatReplacesTheComputedWhereItPaints)
{
	constexpr int k_Side = 80;
	const auto reads = SyntheticReads();
	std::vector<uint8_t> fertility(static_cast<size_t>(k_HabitatSide) * k_HabitatSide, 0);
	std::vector<uint8_t> vegetation(fertility.size(), 0);
	for (int x = 10; x < 20; ++x)
	{
		for (int z = 10; z < 20; ++z)
		{
			fertility[static_cast<size_t>(x + (z * k_HabitatSide))] = 204;
			vegetation[static_cast<size_t>(x + (z * k_HabitatSide))] = 1;
		}
	}
	const auto fertilityFeather = FeatherOf(fertility);
	const auto vegetationFeather = FeatherOf(vegetation);
	auto map = MapOf(k_Side, {}, {});
	BuildAll(map, reads,
	         {.built = {},
	          .paths = {},
	          .fertility = PaintedPlane {.plane = fertility, .feather = fertilityFeather},
	          .vegetation = PaintedPlane {.plane = vegetation, .feather = vegetationFeather}});
	// texel 29's centre (147.5 m) lies between vertices 14 and 15, deep in the painted block
	const auto painted = TexelAt(map, 29, 29);
	EXPECT_NEAR(painted.fertility, 203.0f / 254.0f, 1.0f / 255.0f);
	EXPECT_FLOAT_EQ(painted.vegetation, 0.0f);
	EXPECT_FLOAT_EQ(CoverOf(painted), 0.0f);
	const auto away = TexelAt(map, 60, 60);
	EXPECT_FLOAT_EQ(away.vegetation, 1.0f);
	auto plain = MapOf(k_Side, {}, {});
	BuildAll(plain, reads, {.built = {}, .paths = {}});
	EXPECT_FLOAT_EQ(TexelAt(plain, 60, 60).fertility, away.fertility);
}

TEST(ModHabitat, ASparsePrintKeepsAShortThinLawnWithASoftEdge)
{
	// on the print k_SparsePrintCover of the grass at k_SparsePrintHeight of its height; halfway over the 2 m edge
	// 1 - 0.7 x 0.5 = 0.65 and 1 - 0.65 x 0.5 = 0.675; all from the edge's end on
	EXPECT_FLOAT_EQ(SparseCoverOf(0.0f), k_SparsePrintCover);
	EXPECT_FLOAT_EQ(SparseCoverOf(1.0f), 0.65f);
	EXPECT_FLOAT_EQ(SparseCoverOf(k_BuiltEdge), 1.0f);
	EXPECT_FLOAT_EQ(SparseHeightOf(0.0f), k_SparsePrintHeight);
	EXPECT_FLOAT_EQ(SparseHeightOf(1.0f), 0.675f);
	EXPECT_FLOAT_EQ(SparseHeightOf(k_BuiltEdge), 1.0f);
	// a temple's footprint from (100, 100) to (140, 140), nothing built
	const std::vector<Triangle> temple {{{100.0f, 100.0f}, {140.0f, 100.0f}, {140.0f, 140.0f}},
	                                    {{100.0f, 100.0f}, {140.0f, 140.0f}, {100.0f, 140.0f}}};
	auto map = MapOf(40, {}, {});
	BuildAll(map, SyntheticReads(), {.built = {}, .paths = {}, .sparse = temple});
	// texel 24's centre (122.5 m) is on it: 0 m, the vegetation untouched, the cover the sparse share (flat enough)
	const auto on = TexelAt(map, 24, 24);
	EXPECT_FLOAT_EQ(on.sparse, 0.0f);
	EXPECT_FLOAT_EQ(on.vegetation, 1.0f);
	EXPECT_FLOAT_EQ(CoverOf(on), k_SparsePrintCover * SlopeCoverOf(on.slope));
	// texel 29's centre (147.5 m) is 7.5 m past its edge: all
	EXPECT_FLOAT_EQ(TexelAt(map, 29, 24).sparse, 7.5f);
	EXPECT_FLOAT_EQ(SparseCoverOf(TexelAt(map, 29, 24).sparse), 1.0f);
	// with no sparse print the byte is 255, read as far as can be
	auto plain = MapOf(40, {}, {});
	BuildAll(plain, SyntheticReads(), {.built = {}, .paths = {}});
	EXPECT_EQ(plain.paths[(((24 * 40) + 24) * 4) + 3], 255);
	EXPECT_FLOAT_EQ(TexelAt(plain, 24, 24).sparse, k_MostMetres);
}

// The habitat runs only with its own mod switched on and not refused; another mod of another id is not it
TEST(ModHabitat, TheHabitatRunsOnlyWithItsMod)
{
	struct Mod
	{
		std::string id;
		bool active {false};
	};
	EXPECT_TRUE(HabitatModOn(std::vector<Mod> {{.id = "grass", .active = true}, {.id = "habitat", .active = true}}));
	EXPECT_FALSE(HabitatModOn(std::vector<Mod> {{.id = "grass", .active = true}, {.id = "habitat", .active = false}}));
	EXPECT_FALSE(HabitatModOn(std::vector<Mod> {{.id = "grass", .active = true}}));
	EXPECT_FALSE(HabitatModOn(std::vector<Mod> {}));
}

// The map built in strips on several threads at once is the serial build byte for byte: each texel is worked out from
// its own reads alone, no sum runs across strips, so no thread's order can change a value (the map a turn-phase read
// gives must be the same on every machine; docs/wiki/sdk/habitat.md)
TEST(ModHabitat, AThreadedBuildIsTheSerialBuildByteForByte)
{
	constexpr int k_Side = 96;
	const auto reads = SyntheticReads();
	auto serial = MapOf(k_Side, {}, {});
	BuildAll(serial, reads, k_Over);
	auto threaded = MapOf(k_Side, {}, {});
	std::vector<std::thread> lanes;
	constexpr int k_Strips = 8;
	for (int strip = 0; strip < k_Strips; ++strip)
	{
		lanes.emplace_back([&threaded, &reads, strip]() {
			const int first = strip * (k_Side / k_Strips);
			BuildRect(threaded, {first, 0}, {first + (k_Side / k_Strips) - 1, k_Side - 1}, reads, k_Over);
		});
	}
	for (auto& lane : lanes)
	{
		lane.join();
	}
	EXPECT_EQ(threaded.ground, serial.ground);
	EXPECT_EQ(threaded.water, serial.water);
	EXPECT_EQ(threaded.paths, serial.paths);
}

// The slope's byte from its cosine by the fixed table is SlopeByte of its degrees: level 0, 30 degrees 60, 45 degrees
// 90, upright 180, past it the most; checked against acos at every 0.05 degrees but a hair either side of each half
// step's middle (where an acos an ulp apart could round the other way)
TEST(ModHabitat, TheSlopesByteFromItsCosineIsItsDegreesByte)
{
	EXPECT_EQ(SlopeByteOfCosine(1.0f), 0);
	EXPECT_EQ(SlopeByteOfCosine(std::cos(30.0f * std::numbers::pi_v<float> / 180.0f)), 60);
	EXPECT_EQ(SlopeByteOfCosine(std::cos(45.0f * std::numbers::pi_v<float> / 180.0f)), 90);
	EXPECT_EQ(SlopeByteOfCosine(0.0f), 180);
	EXPECT_EQ(SlopeByteOfCosine(-1.0f), 255);
	int checked = 0;
	for (int step = 0; step <= 1800; ++step)
	{
		const double degrees = step * 0.05;
		const double middle = std::fmod(degrees, 0.5);
		if (std::abs(middle - 0.25) < 0.01)
		{
			continue;
		}
		const auto cosine = static_cast<float>(std::cos(degrees * std::numbers::pi / 180.0));
		EXPECT_EQ(SlopeByteOfCosine(cosine), SlopeByte(static_cast<float>(degrees))) << degrees;
		++checked;
	}
	// 1801 steps, less the 180 half-step middles (0.25, 0.75 ... 89.75 degrees, one in every ten steps)
	EXPECT_EQ(checked, 1621);
}

// The scripts' read of a texel, in whole numbers from its bytes alone: the texel under the point (5 m each, x-major),
// metres at 250 thousandths a byte, shares rounded to thousandths, the slope 500 thousandths of a degree a byte
TEST(ModHabitat, AScriptReadsATexelInWholeNumbersFromItsBytes)
{
	Map map {.side = 2,
	         .ground = std::vector<uint8_t>(16, 0),
	         .water = std::vector<uint8_t>(8, 0),
	         .paths = std::vector<uint8_t>(16, 0)};
	// the texel x 1, z 0: index 1 x 2 + 0 = 2
	const std::array<uint8_t, 4> ground {32, 255, 128, 61};
	const std::array<uint8_t, 4> paths {5, 255, 0, 255};
	std::ranges::copy(ground, map.ground.begin() + 8);
	std::ranges::copy(paths, map.paths.begin() + 8);
	map.water[4] = 15;
	map.water[5] = 255;
	// built 32 x 250; sand (255000 + 127) / 255 = 1000; fertility (128000 + 127) / 255 = 502; slope 61 x 500;
	// fresh 15 x 250, sea 255 x 250; path 5 x 250, its strength 1000; vegetation (0 + 127) / 255 = 0; sparse 255 x 250
	const WholeTexel expected {.built = 8000,
	                           .sand = 1000,
	                           .fertility = 502,
	                           .slope = 30500,
	                           .fresh = 3750,
	                           .sea = 63750,
	                           .path = 1250,
	                           .pathStrength = 1000,
	                           .vegetation = 0,
	                           .sparse = 63750};
	EXPECT_EQ(WholeTexelAt(map, 5000, 0), expected);
	EXPECT_EQ(WholeTexelAt(map, 9999, 4999), expected);
	EXPECT_NE(WholeTexelAt(map, 4999, 0), expected);
	EXPECT_FALSE(WholeTexelAt(map, 10000, 0).has_value());
	EXPECT_FALSE(WholeTexelAt(map, 0, 10000).has_value());
	EXPECT_FALSE(WholeTexelAt(map, -1, 0).has_value());
	EXPECT_FALSE(WholeTexelAt(Map {}, 0, 0).has_value());
}

// The habitat's data: each ground word's fertility as a whole percent (0 to 1 in the map), the last entry of a word
// winning (the load order); another table's entries ignored; a row not a ground word, another field or a value past
// 0 to 100 left out with a line each
TEST(ModHabitat, EachGroundWordTakesTheFertilityTheHabitatsDataGives)
{
	const std::array<std::string_view, 3> words {"grass", "sand", "rock"};
	const auto entry = [](std::string mod, std::string table, std::string row, std::string field, int64_t value) {
		return openblack::mod_data::Entry {.mod = std::move(mod),
		                                   .table = std::move(table),
		                                   .row = std::move(row),
		                                   .base = {},
		                                   .field = std::move(field),
		                                   .value = value,
		                                   .text = std::nullopt};
	};
	const std::vector<openblack::mod_data::Entry> entries {
	    entry("habitat", "habitat", "grass", "fertility", 100), entry("habitat", "habitat", "sand", "fertility", 10),
	    entry("pack", "habitat", "sand", "fertility", 35),      entry("grass", "grass", "rock", "fertility", 5),
	    entry("pack", "habitat", "clay", "fertility", 40),      entry("pack", "habitat", "rock", "colour", 40),
	    entry("pack", "habitat", "rock", "fertility", 101)};
	const auto read = WordFertilityOf(entries, words);
	ASSERT_EQ(read.fertility.size(), 3U);
	EXPECT_EQ(read.fertility[0], std::optional<float>(1.0f));
	// the later mod's 35 over the habitat's 10; 35 / 100 as the float the map takes
	EXPECT_EQ(read.fertility[1], std::optional<float>(35.0f / 100.0f));
	// rock: the grass table's entry is not the habitat's, the colour field and the 101 are left out
	EXPECT_FALSE(read.fertility[2].has_value());
	EXPECT_EQ(read.lines.size(), 3U);
	EXPECT_TRUE(IsHabitatEntry(entries[0]));
	EXPECT_FALSE(IsHabitatEntry(entries[3]));
}
