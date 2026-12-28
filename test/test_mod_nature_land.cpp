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
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <LNDFile.h>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "3D/LandIslandInterface.h"
#include "ECS/Systems/LandMapsInterface.h"
#include "ModNatureLand.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack::mod_nature_land;

namespace
{
constexpr uint32_t k_Grass = 18;
constexpr uint32_t k_WetSand = 8;
constexpr uint32_t k_CoastalCoast = k_ModSdkGroundCoast | (3U << k_ModSdkAmbientShift);

/// A straight shore along z, a map of `side` cells a side all fresh water: the corners from x `wetFrom` to `wetTo`
/// (cells) drawn at the water's level (k_SeaLevelFoot, the highest a corner of the water is), the others 5 m up, so the
/// shore crosses at the water's last corner
ShoreIndex StraightShore(int wetFrom, int wetTo, int side = 200)
{
	const std::vector<bool> fresh(static_cast<size_t>(side) * static_cast<size_t>(side), true);
	return ShoreIndexOf(
	    [wetFrom, wetTo](int x, int /*z*/) { return std::optional(x >= wetFrom && x <= wetTo ? k_SeaLevelFoot : 5.0f); }, fresh,
	    side);
}

/// The waterline the plants read of a shore alone
std::function<float(glm::vec2, float)> WaterlineOf(const ShoreIndex& shore)
{
	return [&shore](glm::vec2 place, float reach) { return WaterlineAt(shore, RiverBedIndex {}, place, reach); };
}
} // namespace

TEST(ModNatureLand, GreenGroundIsAYellowGreenToGreenTextureOfSomeSaturation)
{
	// Land 1's two grass textures and its two green earth ones, by their mean colours
	EXPECT_TRUE(GreenGround({0.345f, 0.384f, 0.118f}));
	EXPECT_TRUE(GreenGround({0.392f, 0.431f, 0.196f}));
	EXPECT_TRUE(GreenGround({0.302f, 0.322f, 0.090f}));
	EXPECT_TRUE(GreenGround({0.443f, 0.451f, 0.153f}));
	// and its green heath, its heather (the Japanese skirmish land's too)
	EXPECT_TRUE(GreenGround({0.294f, 0.286f, 0.071f}));
	// its brown earth, hard earth, sand, a rock and its grey-green mossy rock are not, nor a brown heather
	EXPECT_FALSE(GreenGround({0.659f, 0.525f, 0.302f}));
	EXPECT_FALSE(GreenGround({0.455f, 0.353f, 0.192f}));
	EXPECT_FALSE(GreenGround({0.749f, 0.596f, 0.420f}));
	EXPECT_FALSE(GreenGround({0.424f, 0.416f, 0.298f}));
	EXPECT_FALSE(GreenGround({0.353f, 0.357f, 0.243f}));
	EXPECT_FALSE(GreenGround({0.459f, 0.357f, 0.216f}));
	// nor snow, black or a blue
	EXPECT_FALSE(GreenGround({0.87f, 0.87f, 0.86f}));
	EXPECT_FALSE(GreenGround({0.0f, 0.0f, 0.0f}));
	EXPECT_FALSE(GreenGround({0.1f, 0.2f, 0.8f}));
}

TEST(ModNatureLand, AStraightShoresDistanceIsExact)
{
	// the water's corners from x 0 to 100 (cells; -0.95 m), the land's past them (1.05 m): the shore halfway between, at
	// x 1005 m on every square along z
	const std::vector<bool> fresh(200 * 200, true);
	const auto shore = ShoreIndexOf([](int x, int /*z*/) { return std::optional(x <= 100 ? -0.95f : 1.05f); }, fresh, 200);
	ASSERT_FALSE(shore.ends.empty());
	EXPECT_NEAR(DistanceToShore(shore, {1005.0f, 503.0f}, 8.0f), 0.0f, 1e-4f);
	EXPECT_NEAR(DistanceToShore(shore, {1009.0f, 503.0f}, 8.0f), 4.0f, 1e-4f);
	EXPECT_NEAR(DistanceToShore(shore, {1013.0f, 503.0f}, 8.0f), 8.0f, 1e-4f);
	// on the water's side too (a plant there stands in the water, which the foot's rule leaves out)
	EXPECT_NEAR(DistanceToShore(shore, {1001.0f, 503.0f}, 8.0f), 4.0f, 1e-4f);
	// past the squares within the reach: none
	EXPECT_FLOAT_EQ(DistanceToShore(shore, {1030.0f, 503.0f}, 8.0f), k_FarFromFreshWater);
}

// What a search for the waterline did, which the SDK's reading is charged by: the squares it looked up (none in a block
// that holds no piece) and the pieces it measured, the same for the same map and place
TEST(ModNatureLand, AWaterlineSearchCountsTheSquaresItLooksUpAndThePiecesItMeasures)
{
	// the shore along x 1005 m (cells 0 to 100 the water's, 1.05 m past them) on a map of 200 cells, in blocks of 16
	const std::vector<bool> fresh(200 * 200, true);
	const auto shore = ShoreIndexOf([](int x, int /*z*/) { return std::optional(x <= 100 ? -0.95f : 1.05f); }, fresh, 200);
	ASSERT_FALSE(shore.ends.empty());
	const auto searched = [&shore](glm::vec2 place, float reach) {
		WaterlineSearch search;
		std::ignore = DistanceToShore(shore, place, reach, &search);
		return std::pair(search.squares, search.pieces);
	};
	// far from it, in blocks that hold no piece (x 1600 to 1900 m: blocks 10 and 11 along x): nothing looked up
	EXPECT_EQ(searched({1800.0f, 1000.0f}, 100.0f), std::pair(0u, 0u));
	// beside it: the window's 21 by 21 squares (cells 90 to 110) are looked up where their block holds pieces, block 6
	// along x (cells 96 to 111), 15 columns of 21; those of block 5 (cells 90 to 95) are skipped. The pieces measured:
	// column 100's, one a square along z (21)
	EXPECT_EQ(searched({1005.0f, 1000.0f}, 100.0f), std::pair(15u * 21u, 21u));
	// at a lake's edge: a window from cell 105 to 125 reaches block 6 to cell 111, its 7 columns looked up, no piece in
	// them
	EXPECT_EQ(searched({1150.0f, 1000.0f}, 100.0f), std::pair(7u * 21u, 0u));
	// the same map and place, the same counts; and none counted when none is asked for (the plants' own search)
	EXPECT_EQ(searched({1005.0f, 1000.0f}, 100.0f), std::pair(15u * 21u, 21u));
	EXPECT_NEAR(DistanceToShore(shore, {1009.0f, 1000.0f}, 100.0f), 4.0f, 1e-4f);
}

// A round lake (a cone of land about a corner, crossing k_SeaLevelFoot on a circle): its shore the same on every side,
// and within the grid's own bound of the circle. The crossings lie on the circle or inside it and the pieces join them,
// so the shore lies inside the circle, never nearer a place outside than the circle is, and around the centre at no
// less than the radius less the two errors below
TEST(ModNatureLand, ARoundLakesShoreIsTheSameOnEverySideAndWithinTheGridsBound)
{
	constexpr float k_Cell = 10.0f;
	constexpr float k_Radius = 40.0f;
	const glm::vec2 centre {1000.0f, 1000.0f};
	constexpr float k_Rise = 0.5f;
	// a crossing found along an edge of a cell (the cone's height linear in the distance from the centre, the distance
	// convex along the edge, at least the radius less a cell there): off the circle by at most the edge's sagitta,
	// L^2 / (8 r) with L a cell and r the radius less a cell
	constexpr float k_EdgeError = (k_Cell * k_Cell) / (8.0f * (k_Radius - k_Cell));
	// a piece between two crossings of a square: a chord at most the square's diagonal long, half of it a with
	// a^2 = L^2 / 2, between two points at least rho = R less the edge's error from the centre; it comes no nearer the
	// centre than rho - a^2 / rho (rho - sqrt(rho^2 - a^2) = a^2 / (rho + sqrt(rho^2 - a^2)), at most a^2 / rho)
	constexpr float k_HalfChordSquared = (k_Cell * k_Cell) / 2.0f;
	constexpr float k_ChordError = k_HalfChordSquared / (k_Radius - k_EdgeError);
	constexpr float k_Bound = k_EdgeError + k_ChordError;
	const std::vector<bool> fresh(200 * 200, true);
	const auto shore = ShoreIndexOf(
	    [&](int x, int z) {
		    const glm::vec2 corner(static_cast<float>(x) * k_Cell, static_cast<float>(z) * k_Cell);
		    return std::optional(k_SeaLevelFoot + (k_Rise * (glm::distance(corner, centre) - k_Radius)));
	    },
	    fresh, 200);
	ASSERT_FALSE(shore.ends.empty());
	const std::array<glm::vec2, 4> axes {{{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}}};
	const float half = 0.70710678f;
	const std::array<glm::vec2, 4> diagonals {{{half, half}, {-half, half}, {half, -half}, {-half, -half}}};
	for (const float out : {0.0f, 4.0f, 8.0f})
	{
		const auto at = [&](glm::vec2 way) {
			return DistanceToShore(shore, centre + (way * (k_Radius + out)), out + k_Bound + 1.0f);
		};
		// the same each way along the axes, and each way along the diagonals (the grid is the same turned a quarter or
		// mirrored about the centre)
		for (const auto& way : axes)
		{
			EXPECT_NEAR(at(way), at(axes[0]), 1e-3f) << out;
		}
		for (const auto& way : diagonals)
		{
			EXPECT_NEAR(at(way), at(diagonals[0]), 1e-3f) << out;
		}
		// never nearer than the circle, never farther than the circle and the bound
		for (const auto& way : {axes[0], diagonals[0]})
		{
			EXPECT_GE(at(way), out - 1e-3f) << out;
			EXPECT_LE(at(way), out + k_Bound) << out;
		}
	}
}

// Only fresh water has a shore: the sea's corners (their cells not fresh), and a fresh-water ambient type's cells on dry
// ground (the map marks no water there), have none
TEST(ModNatureLand, OnlyFreshWaterHasAShore)
{
	// the same straight shore, its cells the sea's
	const std::vector<bool> salt(200 * 200, false);
	const auto sea = ShoreIndexOf([](int x, int /*z*/) { return std::optional(x <= 100 ? k_SeaLevelFoot : 5.0f); }, salt, 200);
	EXPECT_TRUE(sea.ends.empty());
	EXPECT_FLOAT_EQ(DistanceToShore(sea, {1002.0f, 503.0f}, 8.0f), k_FarFromFreshWater);
	// dry land everywhere: none, whatever the map
	const std::vector<bool> fresh(200 * 200, true);
	const auto dry = ShoreIndexOf([](int, int) { return std::optional(5.0f); }, fresh, 200);
	EXPECT_TRUE(dry.ends.empty());
	// and every block without a piece skipped: a block's mark set only where a piece lies
	const auto shore = StraightShore(0, 100);
	ASSERT_EQ(shore.blocksASide, 13);
	EXPECT_TRUE(shore.blocks[(6 * 13) + 3]);
	EXPECT_FALSE(shore.blocks[(2 * 13) + 3]);
	EXPECT_FALSE(shore.blocks[(7 * 13) + 3]);
}

// A square with two opposite corners the water's and the others dry is cut as marching squares cuts it: each dry corner
// cut off when the four corners' mean is the water's (the water joined through the middle), else each water corner
TEST(ModNatureLand, ASaddleSquaresShoreFollowsItsMeanHeight)
{
	const std::vector<bool> fresh(4 * 4, true);
	const auto saddle = [&fresh](float dry) {
		// the square of the cell 1, 1: its corners at 1, 1 and 2, 2 the water's (-0.95 m), at 2, 1 and 1, 2 dry
		return ShoreIndexOf([dry](int x, int z) { return std::optional(((x + z) % 2 == 0) ? -0.95f : dry); }, fresh, 4);
	};
	// dry at 1.05 m: the mean 0.05 m, the water's; the crossings at the edges' middles, each dry corner cut off, 3.54 m from
	// the square's middle
	EXPECT_NEAR(DistanceToShore(saddle(1.05f), {15.0f, 15.0f}, 1.0f), 5.0f * 0.70710678f, 1e-4f);
	// dry at 3.05 m: the mean above the water; the crossings a quarter of an edge (2.5 m) from each water corner, each
	// water corner cut off: the piece 7.5 / sqrt 2 m from the square's middle
	EXPECT_NEAR(DistanceToShore(saddle(3.05f), {15.0f, 15.0f}, 1.0f), 7.5f * 0.70710678f, 1e-4f);
}

TEST(ModNatureLand, ARiverBedsWaterlineIsItsOwnTrianglesEdgeNotItsCells)
{
	// a bed 4 m wide along z, from x 1000 to 1004, over the cells x 100 (its triangles two, as land_prints gives them)
	const std::vector<glm::vec2> corners {{1000.0f, 990.0f}, {1004.0f, 990.0f},  {1004.0f, 1030.0f},
	                                      {1000.0f, 990.0f}, {1004.0f, 1030.0f}, {1000.0f, 1030.0f}};
	const auto index = RiverBedIndexOf(corners);
	EXPECT_EQ(index.triangles.size(), 2u);
	EXPECT_FLOAT_EQ(DistanceToRiverBed(index, {1002.0f, 1005.0f}), 0.0f);
	EXPECT_NEAR(DistanceToRiverBed(index, {1007.0f, 1005.0f}), 3.0f, 1e-4f);
	EXPECT_NEAR(DistanceToRiverBed(index, {995.0f, 1005.0f}), 5.0f, 1e-4f);
	// none within a cell around: far
	EXPECT_FLOAT_EQ(DistanceToRiverBed(index, {1040.0f, 1005.0f}), k_FarFromFreshWater);
	// the waterline the mods read is the bed's where no shore is nearer, the shore's where it is
	EXPECT_NEAR(WaterlineAt(ShoreIndex {}, index, {1007.0f, 1005.0f}, 8.0f), 3.0f, 1e-4f);
	const auto shore = StraightShore(0, 100);
	EXPECT_NEAR(WaterlineAt(shore, index, {1007.0f, 1005.0f}, 8.0f), 3.0f, 1e-4f);
	EXPECT_NEAR(WaterlineAt(shore, index, {995.0f, 1005.0f}, 8.0f), 5.0f, 1e-4f);
	EXPECT_NEAR(WaterlineAt(shore, RiverBedIndex {}, {995.0f, 1005.0f}, 8.0f), 5.0f, 1e-4f);
	EXPECT_FLOAT_EQ(WaterlineAt(ShoreIndex {}, RiverBedIndex {}, {995.0f, 1005.0f}, 8.0f), k_FarFromFreshWater);
}

TEST(ModNatureLand, AFootprintsTriangleIsAtNoDistanceInsideAndAtItsNearestEdgeOutside)
{
	// a right triangle, either way round
	const PrintTriangle triangle {.a = {0.0f, 0.0f}, .b = {4.0f, 0.0f}, .c = {0.0f, 4.0f}};
	const PrintTriangle reversed {.a = {0.0f, 0.0f}, .b = {0.0f, 4.0f}, .c = {4.0f, 0.0f}};
	EXPECT_FLOAT_EQ(DistanceToTriangle({1.0f, 1.0f}, triangle), 0.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({1.0f, 1.0f}, reversed), 0.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({2.0f, -3.0f}, triangle), 3.0f);
	EXPECT_FLOAT_EQ(DistanceToTriangle({-3.0f, -4.0f}, triangle), 5.0f);
	// beyond the long edge, along its normal
	EXPECT_NEAR(DistanceToTriangle({3.0f, 3.0f}, triangle), std::sqrt(2.0f), 1e-5f);
}

TEST(ModNatureLand, APlaceIsReadFromTheCellsFlags)
{
	const auto place = PlaceOf({0.5f, 0.6f, 0.2f}, 30.0f, 12.0f, 15.0f, 1U | 2U | (5U << 8U));
	EXPECT_TRUE(place.water);
	EXPECT_TRUE(place.coast);
	EXPECT_EQ(place.ambient, 5u);
	EXPECT_FLOAT_EQ(place.freshWater, 15.0f);
	EXPECT_FLOAT_EQ(place.slope, 12.0f);
	EXPECT_FALSE(place.temperature.has_value());
}

namespace
{
using openblack::LandMaterialInfo;
namespace lnd = openblack::lnd;

/// A flat green land read as plain reads: every cell of country 0 drawn with one green grass material (type 18), its
/// small boxes all that green, at altitude 30 and `height` metres; no cell where `off` says
struct FlatLand
{
	std::vector<lnd::LNDCountry> countries = std::vector<lnd::LNDCountry>(1);
	std::vector<LandMaterialInfo> materials = std::vector<LandMaterialInfo>(1);
	lnd::LNDCell cell {};
	float height {10.0f};
	std::function<float(glm::vec2)> heightAt;
	std::function<std::optional<float>(glm::vec3)> temperatureAt;
	std::function<bool(glm::u16vec2)> off = [](glm::u16vec2) { return false; };

	FlatLand()
	{
		for (auto& entry : countries[0].materials)
		{
			entry = {.indices = {0, 0}, .coefficient = 128};
		}
		const glm::vec3 green(0.45f, 0.55f, 0.18f);
		materials[0] = {.type = 18, .colour = green};
		materials[0].small.resize(static_cast<size_t>(LandMaterialInfo::k_SmallSize) * LandMaterialInfo::k_SmallSize * 3);
		for (size_t i = 0; i < materials[0].small.size(); i += 3)
		{
			materials[0].small[i] = static_cast<uint8_t>(green.r * 255.0f);
			materials[0].small[i + 1] = static_cast<uint8_t>(green.g * 255.0f);
			materials[0].small[i + 2] = static_cast<uint8_t>(green.b * 255.0f);
		}
		heightAt = [this](glm::vec2) { return height; };
	}

	[[nodiscard]] LandReads Reads() const
	{
		return {.material = [](glm::u16vec2) { return 18U; },
		        .cell = [this](glm::u16vec2 at) -> const lnd::LNDCell* { return off(at) ? nullptr : &cell; },
		        .altitude = [](const lnd::LNDCell&) { return static_cast<uint16_t>(30); },
		        .heightAt = [this](glm::vec2 place) { return heightAt(place); },
		        .temperatureAt = temperatureAt,
		        .countries = countries,
		        .materials = materials,
		        .side = 512};
	}
};
} // namespace

TEST(ModNatureLand, TheLandsMapsMadeTogetherAreThoseMadeOneByOne)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	auto reads = land.Reads();
	reads.side = 64;
	const std::vector<glm::vec2> beds {{200.0f, 200.0f}, {260.0f, 200.0f}, {230.0f, 260.0f}};
	const std::vector<glm::vec2> channels {{210.0f, 210.0f}, {250.0f, 210.0f}, {230.0f, 240.0f}};
	const openblack::mod_water::Rules rules {};
	const auto maps = LandMapsOf(reads, rules, beds, channels);
	EXPECT_EQ(maps.side, 64);
	const auto fresh = FreshWaterMapOf(reads, rules, beds);
	EXPECT_EQ(maps.fresh, fresh);
	const auto shore = ShoreIndexOf([&reads](int x, int z) { return DrawnCornerHeight(reads, x, z); }, fresh, 64);
	EXPECT_EQ(maps.shore->ends, shore.ends);
	EXPECT_EQ(maps.shore->blocks, shore.blocks);
	EXPECT_EQ(maps.bedIndex->triangles.size(), RiverBedIndexOf(channels).triangles.size());
	EXPECT_EQ(maps.bedIndex->cells.size(), RiverBedIndexOf(channels).cells.size());
	auto inPlace = reads;
	inPlace.freshWater = [&fresh](glm::u16vec2 at) { return fresh.at((static_cast<size_t>(at.x) * 64) + at.y); };
	const auto sea = SeaNearMapOf(inPlace);
	EXPECT_EQ(maps.seaNear, sea);
	inPlace.seaNear = [&sea](glm::u16vec2 at) { return sea.at((static_cast<size_t>(at.x) * 64) + at.y); };
	EXPECT_EQ(maps.volcanicLand, VolcanicLandOf(reads));
}

// The land's maps do not read a cell's material (only its cell, altitude, noise, country and the materials' colours), so
// the snow the weather lays (a material of 27 where it lies) never changes them: a game played on through a snowfall
// and one loaded under it make the same maps
TEST(ModNatureLand, TheLandsMapsDoNotDependOnTheSnow)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	auto reads = land.Reads();
	reads.side = 64;
	auto snowed = reads;
	snowed.material = [](glm::u16vec2) { return 27U; };
	const std::vector<glm::vec2> beds {{200.0f, 200.0f}, {260.0f, 200.0f}, {230.0f, 260.0f}};
	const openblack::mod_water::Rules rules {};
	const auto bare = LandMapsOf(reads, rules, beds, beds);
	const auto white = LandMapsOf(snowed, rules, beds, beds);
	EXPECT_EQ(bare.fresh, white.fresh);
	EXPECT_EQ(bare.shore->ends, white.shore->ends);
	EXPECT_EQ(bare.seaNear, white.seaNear);
	EXPECT_EQ(bare.volcanicLand, white.volcanicLand);
}

namespace
{
/// A land maps service of made-up maps: each build's fresh water a cell at (build, 0), for the streams' token it is made
/// with, made again only by Ensure (as at a turn's start)
class FakeLandMaps final: public openblack::ecs::systems::LandMapsInterface
{
public:
	uint64_t streams {1};
	void Build() override { Make(streams); }
	bool Ensure(const openblack::mod_water::Rules& rules, uint64_t riversToken) override
	{
		if (!openblack::ecs::systems::LandMapsStale(_builds > 0, _rules, _token, rules, riversToken))
		{
			return false;
		}
		_rules = rules;
		Make(riversToken);
		return true;
	}
	[[nodiscard]] const LandMaps& Maps() const override { return _maps; }

private:
	void Make(uint64_t token)
	{
		++_builds;
		_token = token;
		_maps = {.side = 8};
		_maps.fresh.assign(64, false);
		_maps.fresh[static_cast<size_t>(_builds) * 8] = true;
	}
	LandMaps _maps;
	openblack::mod_water::Rules _rules;
	uint64_t _token {0};
	uint64_t _builds {0};
};
} // namespace

// A reader of the land's maps between sync points (the SDK's ground reads) only peeks: the streams changed after the
// maps were made, it still finds the old maps' fresh water, never making them again; the next turn's start (Ensure)
// makes them again, and the reader then finds the new
TEST(ModNatureLand, TheLandsMapsAreStaleForOtherStreamsOrRules)
{
	using openblack::ecs::systems::LandMapsStale;
	const openblack::mod_water::Rules rules {};
	auto other = rules;
	other.width += 1;
	EXPECT_TRUE(LandMapsStale(false, rules, 5, rules, 5));
	EXPECT_FALSE(LandMapsStale(true, rules, 5, rules, 5));
	EXPECT_TRUE(LandMapsStale(true, rules, 5, rules, 6));
	EXPECT_TRUE(LandMapsStale(true, rules, 5, other, 5));
	// the beds changed after the build: the maps made again are those of the new beds
	FlatLand land;
	auto reads = land.Reads();
	reads.side = 64;
	const std::vector<glm::vec2> before {};
	const std::vector<glm::vec2> after {{200.0f, 200.0f}, {260.0f, 200.0f}, {230.0f, 260.0f}};
	const auto built = LandMapsOf(reads, rules, before, {});
	const auto again = LandMapsOf(reads, rules, after, {});
	EXPECT_NE(built.fresh, again.fresh);
	EXPECT_EQ(again.fresh, FreshWaterMapOf(reads, rules, after));
}

// Where the sea is near: the cells within 40 m (four cells) of one off the land's blocks
TEST(ModNatureLand, TheSeaIsNearTheCellsWithinFortyMetresOfIt)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	const auto sea = SeaNearMapOf(land.Reads());
	const auto at = [&sea](int x, int z) { return sea.at((static_cast<size_t>(x) * 512) + z); };
	EXPECT_TRUE(at(9, 100));
	EXPECT_TRUE(at(13, 100));
	EXPECT_FALSE(at(14, 100));
	EXPECT_FALSE(at(200, 200));
}

// a land's maps are made at its own side, a cell's index x times the side plus z: a small land's sea map is the same as
// the 512 one's over its cells, indexed by its own side
TEST(ModNatureLand, ALandsMapsAreMadeAndIndexedAtItsOwnSide)
{
	FlatLand land;
	land.off = [](glm::u16vec2 at) { return at.x < 10; };
	auto reads = land.Reads();
	ASSERT_EQ(reads.side, 512);
	const auto whole = SeaNearMapOf(reads);
	reads.side = 32;
	const auto small = SeaNearMapOf(reads);
	ASSERT_EQ(whole.size(), 512u * 512u);
	ASSERT_EQ(small.size(), 32u * 32u);
	for (size_t x = 0; x < 32; ++x)
	{
		for (size_t z = 0; z < 32; ++z)
		{
			EXPECT_EQ(small.at((x * 32) + z), whole.at((x * 512) + z)) << x << ", " << z;
		}
	}
	EXPECT_TRUE(small.at((13 * 32) + 20));
	EXPECT_FALSE(small.at((14 * 32) + 20));
	// and the fresh water too: a river bed across a small land's cell at its own index
	const std::vector<glm::vec2> bed = {{150.0f, 50.0f}, {170.0f, 50.0f}, {150.0f, 70.0f}};
	const auto fresh = FreshWaterMapOf(reads, {}, bed);
	ASSERT_EQ(fresh.size(), 32u * 32u);
	EXPECT_TRUE(fresh.at((15 * 32) + 5));
	reads.side = 512;
	EXPECT_EQ(FreshWaterMapOf(reads, {}, bed).at((15 * 512) + 5), fresh.at((15 * 32) + 5));
}

TEST(ModNatureLand, ALandMapIsReadByItsOwnSide)
{
	constexpr int k_Side = 64;
	std::vector<bool> map(static_cast<size_t>(k_Side) * k_Side, false);
	map.at((static_cast<size_t>(3) * k_Side) + 5) = true;
	map.at((static_cast<size_t>(63) * k_Side) + 63) = true;
	EXPECT_TRUE(MapAt(map, k_Side, 3, 5));
	EXPECT_FALSE(MapAt(map, k_Side, 5, 3));
	EXPECT_TRUE(MapAt(map, k_Side, 63, 63));
	// (read as a 512-cell land's, cell 3, 5 would be another index)
	EXPECT_FALSE(MapAt(map, 512, 3, 5));
	EXPECT_FALSE(MapAt(map, k_Side, 64, 0));
	EXPECT_FALSE(MapAt(map, k_Side, -1, 0));
	EXPECT_FALSE(MapAt({}, k_Side, 3, 5));
}

// A square whose middle is farther from the waterline than the reach and half its diagonal holds no place within the
// reach, so it grows none and makes no candidate; one nearer grows the kind only within the reach (user, 2026-12-19: a
// pond's rushes stood in stray clumps)
