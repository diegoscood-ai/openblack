/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The ground under a point for the mods' nature (mod_nature::ground): the materials the block texture draws there and
// their weights, the height of the drawn mesh above the sea, the slope of the normals the mesh is lit with and the
// coast fade. Each answer on a synthetic land with its value worked by hand; then their continuity across cell edges,
// triangle diagonals and block edges (pairs of samples 1 cm apart); the material read against the texel rule itself
// at texel centres; and the same sweep over Land1.lnd's blocks (skipped without the game data).

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <numbers>
#include <random>
#include <span>
#include <vector>

#include <LNDFile.h>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "3D/BlockTexture.h"
#include "3D/CoastAlpha.h"
#include "Debug/GroundProbe.h"
#include "ModNatureGround.h"

using namespace openblack;
namespace ground = openblack::mod_nature::ground;

namespace
{
constexpr size_t k_MapTexels = 256 * 256;
constexpr int k_Side = block_texture::k_CellsPerSide;
constexpr size_t k_BlockCells = static_cast<size_t>(k_Side) * k_Side;

lnd::LNDCell Cell(uint8_t altitude, uint8_t country = 0, bool split = false)
{
	lnd::LNDCell cell {};
	cell.altitude = altitude;
	cell.properties.country = country;
	cell.properties.split = split ? 1 : 0;
	return cell;
}

/// A country that draws every altitude with the same pair of materials
lnd::LNDCountry Uniform(uint32_t first, uint32_t second, uint32_t coefficient)
{
	lnd::LNDCountry country {};
	for (auto& entry : country.materials)
	{
		entry.indices = {first, second};
		entry.coefficient = coefficient;
	}
	return country;
}

/// A land of blocksPerSide x blocksPerSide blocks whose cell at (x, z) of the whole grid is cellAt(x, z), each block
/// keeping the next blocks' first row and column as a land file does
struct SyntheticLand
{
	std::vector<std::vector<lnd::LNDCell>> blocks;
	std::vector<const lnd::LNDCell*> pointers;
	uint16_t blocksPerSide {0};
	std::vector<lnd::LNDCountry> countries;
	std::vector<uint8_t> noise = std::vector<uint8_t>(k_MapTexels, 0);
	std::vector<ground::MaterialClass> classes;
	ground::Warp warp;

	[[nodiscard]] ground::GroundSources Sources() const
	{
		return {
		    .blocks = pointers,
		    .blocksPerSide = blocksPerSide,
		    .countries = countries,
		    .noise = noise,
		    .altitudeBits = 8,
		    .classes = classes,
		    .warp = warp,
		};
	}
};

std::unique_ptr<SyntheticLand> MakeLand(uint16_t blocksPerSide, const std::function<lnd::LNDCell(int, int)>& cellAt)
{
	auto land = std::make_unique<SyntheticLand>();
	land->blocksPerSide = blocksPerSide;
	for (int bx = 0; bx < blocksPerSide; ++bx)
	{
		for (int bz = 0; bz < blocksPerSide; ++bz)
		{
			auto& cells = land->blocks.emplace_back(k_BlockCells);
			for (int x = 0; x < k_Side; ++x)
			{
				for (int z = 0; z < k_Side; ++z)
				{
					cells[static_cast<size_t>(x) * k_Side + static_cast<size_t>(z)] = cellAt(bx * 16 + x, bz * 16 + z);
				}
			}
		}
	}
	// [x * blocksPerSide + z], the order they were made in
	for (const auto& cells : land->blocks)
	{
		land->pointers.push_back(cells.data());
	}
	return land;
}

float WeightOf(const ground::MaterialMix& mix, uint32_t index)
{
	for (size_t i = 0; i < mix.count; ++i)
	{
		if (mix.materials.at(i).index == index)
		{
			return mix.materials.at(i).weight;
		}
	}
	return 0.0f;
}

float WeightOf(const ground::TexelMix& mix, uint32_t index)
{
	for (size_t i = 0; i < mix.count; ++i)
	{
		if (mix.materials.at(i).index == index)
		{
			return mix.materials.at(i).weight;
		}
	}
	return 0.0f;
}

/// The largest change of any material's weight (and of the clear share) between two mixes
float MixJump(const ground::MaterialMix& a, const ground::MaterialMix& b)
{
	float jump = std::abs(a.clear - b.clear);
	for (size_t i = 0; i < a.count; ++i)
	{
		jump = std::max(jump, std::abs(a.materials.at(i).weight - WeightOf(b, a.materials.at(i).index)));
	}
	for (size_t i = 0; i < b.count; ++i)
	{
		jump = std::max(jump, std::abs(b.materials.at(i).weight - WeightOf(a, b.materials.at(i).index)));
	}
	return jump;
}

/// The largest changes between two samples 1 cm apart, over every pair measured
struct Jumps
{
	float materials {0.0f};
	float shore {0.0f};
	float normal {0.0f};
	float slope {0.0f};
	size_t pairs {0};
	/// Pairs with one side on no block: the land's mesh ends there and nothing is drawn beyond, so the normal there is
	/// up by definition (NormalAt) and the step to it is the land's edge, not a jump in the drawn ground. Their
	/// materials and shore are still compared (the clear texels blend in), their normals and slopes are not
	size_t offBlock {0};

	void Measure(const ground::GroundSources& sources, glm::vec2 a, glm::vec2 b)
	{
		materials = std::max(materials, MixJump(ground::MaterialsAt(sources, a), ground::MaterialsAt(sources, b)));
		const auto sa = ground::SampleAt(sources, a);
		const auto sb = ground::SampleAt(sources, b);
		shore = std::max(shore, std::abs(sa.shore - sb.shore));
		++pairs;
		if (!sa.onLand || !sb.onLand)
		{
			++offBlock;
			return;
		}
		normal = std::max(normal, glm::length(sa.normal - sb.normal));
		slope = std::max(slope, std::abs(sa.slopeDegrees - sb.slopeDegrees));
	}
	/// Pairs across the edges of the cells from `first` to `last` (inclusive): across each cell edge along x and along z
	/// at three places on it, and across each cell's diagonal (the one its split bit cuts it along) at three places
	void AcrossCells(const ground::GroundSources& sources, glm::ivec2 first, glm::ivec2 last,
	                 const std::function<bool(int, int)>& splitAt)
	{
		constexpr float k_Half = 0.005f;
		const float across = k_Half / std::numbers::sqrt2_v<float>;
		for (int x = first.x; x <= last.x; ++x)
		{
			for (int z = first.y; z <= last.y; ++z)
			{
				const glm::vec2 corner(static_cast<float>(x) * ground::k_CellSize, static_cast<float>(z) * ground::k_CellSize);
				for (const float t : {0.2f, 0.5f, 0.8f})
				{
					const float along = t * ground::k_CellSize;
					// the cell's edge at its lower x and at its lower z
					Measure(sources, corner + glm::vec2(-k_Half, along), corner + glm::vec2(k_Half, along));
					Measure(sources, corner + glm::vec2(along, -k_Half), corner + glm::vec2(along, k_Half));
					if (splitAt(x, z))
					{
						const glm::vec2 on = corner + glm::vec2(along, ground::k_CellSize - along);
						Measure(sources, on - glm::vec2(across, across), on + glm::vec2(across, across));
					}
					else
					{
						const glm::vec2 on = corner + glm::vec2(along, along);
						Measure(sources, on - glm::vec2(across, -across), on + glm::vec2(across, -across));
					}
				}
			}
		}
	}
};

uint32_t Hash(int x, int z, uint32_t salt)
{
	auto h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(z) * 19349663u ^ salt * 83492791u;
	h ^= h >> 13u;
	h *= 0x5BD1E995u;
	h ^= h >> 15u;
	return h;
}

/// The materials a texel is painted with, worked out from the texel rule alone (block_texture::InputsOf and
/// TexelMaterials of each corner's country), in units of 1 / (255 x 256): index -> units
std::vector<std::pair<uint32_t, uint32_t>> PainterShares(std::span<const lnd::LNDCell> cells,
                                                         const block_texture::Sources& sources, glm::ivec2 texel)
{
	std::vector<std::pair<uint32_t, uint32_t>> shares;
	const auto inputs = block_texture::InputsOf(cells, sources, texel);
	if (!inputs.has_value())
	{
		return shares;
	}
	const auto add = [&shares](uint32_t index, uint32_t units) {
		const auto found = std::ranges::find_if(shares, [index](const auto& s) { return s.first == index; });
		if (found != shares.end())
		{
			found->second += units;
		}
		else
		{
			shares.emplace_back(index, units);
		}
	};
	for (size_t k = 0; k < (inputs->single ? 1u : 4u); ++k)
	{
		const auto pair = block_texture::TexelMaterials(sources.countries[inputs->countries.at(k)], inputs->h, inputs->noise);
		if (!pair.has_value())
		{
			return {};
		}
		const uint32_t w = inputs->single ? 255u : inputs->weights.at(k);
		if (pair->index0 == pair->index1)
		{
			add(pair->index0, w * 256u);
		}
		else
		{
			add(pair->index0, w * pair->coefficient);
			add(pair->index1, w * (256u - pair->coefficient));
		}
	}
	std::erase_if(shares, [](const auto& s) { return s.second == 0; });
	return shares;
}

/// The varied land of the continuity tests: altitudes 50 to 69 (so the corners' normals stay within 42 degrees of up:
/// central differences of at most 19 x 0.67 = 12.73 m over 20 m), four countries of random pairs of ten materials,
/// split bits and the noise at random
std::unique_ptr<SyntheticLand> VariedLand(uint32_t salt)
{
	auto land = MakeLand(2, [salt](int x, int z) {
		const auto h = Hash(x, z, salt);
		return Cell(static_cast<uint8_t>(50 + h % 20), static_cast<uint8_t>((h >> 8) % 4), ((h >> 12) & 1u) != 0);
	});
	std::mt19937 random(salt);
	std::uniform_int_distribution<uint32_t> material(0, 9);
	std::uniform_int_distribution<uint32_t> coefficient(0, 256);
	std::uniform_int_distribution<int> byte(0, 255);
	for (int c = 0; c < 4; ++c)
	{
		auto& country = land->countries.emplace_back();
		for (auto& entry : country.materials)
		{
			entry.indices = {material(random), material(random)};
			entry.coefficient = coefficient(random);
		}
	}
	std::ranges::generate(land->noise, [&] { return static_cast<uint8_t>(byte(random)); });
	return land;
}

std::filesystem::path Land1Path()
{
	if (const char* env = std::getenv("OPENBLACK_LAND1_LND"))
	{
		return env;
	}
	if (const char* game = std::getenv("OPENBLACK_GAME_PATH"); game != nullptr && *game != '\0')
	{
		return std::filesystem::path(game) / "Data" / "Landscape" / "Land1.lnd";
	}
	return {};
}
} // namespace

// One country on the whole land, every altitude drawn with materials 2 and 5 by 192 out of 256: every texel 0.75 of 2
// and 0.25 of 5. Altitude 100 everywhere: h = 255 x 100 = 25500, past 0x400, so the coast alpha is 15 (1)
TEST(ModNatureGround, OneCountryPaintsItsPairByTheCoefficient)
{
	auto land = MakeLand(1, [](int, int) { return Cell(100); });
	land->countries = {Uniform(2, 5, 192)};
	const auto mix = ground::TexelMixAt(land->Sources(), {37, 101});
	ASSERT_FALSE(mix.clear);
	ASSERT_EQ(mix.count, 2u);
	EXPECT_FLOAT_EQ(WeightOf(mix, 2), 0.75f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 5), 0.25f);
	EXPECT_FLOAT_EQ(mix.coast, 1.0f);
	// the same material twice is that material alone, whatever the coefficient (the painter shades the first alone)
	land->countries = {Uniform(4, 4, 17)};
	const auto alone = ground::TexelMixAt(land->Sources(), {37, 101});
	ASSERT_EQ(alone.count, 1u);
	EXPECT_EQ(alone.materials[0].index, 4u);
	EXPECT_FLOAT_EQ(alone.materials[0].weight, 1.0f);
}

// Four countries meeting at a cell: cell (4, 4) country 0 (materials 2 and 5 by 192), (4, 5) country 1 (3 alone),
// (5, 5) country 2 (4 and 6 by 64), (5, 4) country 3 (7 and 8 by 128). The cell's middle texel (8, 8), the land's
// texel (72, 72), has the cone weights 63, 63, 63, 66 for the corners (x, z), (x, z + 1), (x + 1, z + 1), (x + 1, z).
// In units of 1 / (255 x 256) = 1 / 65280:
//   2: 63 x 192 = 12096, 5: 63 x 64 = 4032; 3: 63 x 256 = 16128; 4: 63 x 64 = 4032, 6: 63 x 192 = 12096;
//   7: 66 x 128 = 8448, 8: 8448; together 65280.
// At the texel's centre ((72 + 0.5) x 0.625 = 45.3125 m on both axes) the sample keeps 3, then 2 and 6 (equal: the
// lower index first): 16128 + 12096 + 12096 = 40320, renormalised 0.4, 0.3, 0.3; it leaves out
// (65280 - 40320) / 65280 = 24960 / 65280 = 0.382353, the error bound of the top three there
TEST(ModNatureGround, CornerCountriesBlendByTheConeWeightsAndTheSampleKeepsTheTopThree)
{
	auto land = MakeLand(1, [](int x, int z) {
		uint8_t country = 0;
		if (x == 4 && z == 5)
		{
			country = 1;
		}
		else if (x == 5 && z == 5)
		{
			country = 2;
		}
		else if (x == 5 && z == 4)
		{
			country = 3;
		}
		return Cell(100, country);
	});
	land->countries = {Uniform(2, 5, 192), Uniform(3, 3, 0), Uniform(4, 6, 64), Uniform(7, 8, 128)};
	land->classes = {{}, {}, {}, {.biome = 2, .ground = 1}};
	const auto weights = coast::GetConeWeights().at(8 * 16 + 8);
	ASSERT_EQ(weights, (std::array<uint8_t, 4> {63, 63, 63, 66}));

	const auto mix = ground::TexelMixAt(land->Sources(), {72, 72});
	ASSERT_EQ(mix.count, 7u);
	EXPECT_FLOAT_EQ(WeightOf(mix, 2), 12096.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 5), 4032.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 3), 16128.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 4), 4032.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 6), 12096.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 7), 8448.0f / 65280.0f);
	EXPECT_FLOAT_EQ(WeightOf(mix, 8), 8448.0f / 65280.0f);

	const glm::vec2 centre(72.5f * ground::k_TexelSize);
	const auto sample = ground::SampleAt(land->Sources(), centre);
	ASSERT_EQ(sample.count, 3u);
	EXPECT_EQ(sample.materials[0].index, 3u);
	EXPECT_EQ(sample.materials[1].index, 2u);
	EXPECT_EQ(sample.materials[2].index, 6u);
	EXPECT_NEAR(sample.materials[0].weight, 0.4f, 1e-6f);
	EXPECT_NEAR(sample.materials[1].weight, 0.3f, 1e-6f);
	EXPECT_NEAR(sample.materials[2].weight, 0.3f, 1e-6f);
	EXPECT_NEAR(sample.leftOut, 24960.0f / 65280.0f, 1e-6f);
	EXPECT_FLOAT_EQ(sample.clear, 0.0f);
	// the classes by material index: 3 has one, 2 none, 6 is past the classes
	EXPECT_EQ(sample.materials[0].materialClass, (ground::MaterialClass {.biome = 2, .ground = 1}));
	EXPECT_EQ(sample.materials[1].materialClass, ground::MaterialClass {});
	EXPECT_EQ(sample.materials[2].materialClass, ground::MaterialClass {});

	// the error bound: each kept weight is within leftOut of its share among all seven, and each material left out
	// weighs no more than leftOut (4, 5: 0.061765; 7, 8: 0.129412)
	const auto all = ground::MaterialsAt(land->Sources(), centre);
	for (size_t i = 0; i < sample.count; ++i)
	{
		EXPECT_LE(std::abs(sample.materials[i].weight - WeightOf(all, sample.materials[i].index)), sample.leftOut);
	}
	for (size_t i = sample.count; i < all.count; ++i)
	{
		EXPECT_LE(all.materials.at(i).weight, sample.leftOut);
	}
}

// Half way between two texel centres along x, each texel weighs a half: on a land of one country per column of cells
// at a cell edge (texels 15 and 16, centres 9.6875 and 10.3125 m, the point 10 m) the texel 15 is in cell 0 (country
// 0, materials 1 alone) with its corners x + 1 in cell 1 (country 1, material 9 alone); cone weights of texel (15, 8):
// corners at x get 255 - (those at x + 1). So the point's weight of 9 is the mean of the two texels' shares of 9
TEST(ModNatureGround, MaterialsBlendBetweenTexelCentres)
{
	auto land = MakeLand(1, [](int x, int) { return Cell(100, x >= 1 ? 1 : 0); });
	land->countries = {Uniform(1, 1, 0), Uniform(9, 9, 0)};
	const auto sources = land->Sources();
	const float left = WeightOf(ground::TexelMixAt(sources, {15, 8}), 9);
	const float right = WeightOf(ground::TexelMixAt(sources, {16, 8}), 9);
	// texel 16 is cell 1's first: all four corners in country 1
	EXPECT_FLOAT_EQ(right, 1.0f);
	const auto& w = coast::GetConeWeights().at(15 * 16 + 8);
	EXPECT_FLOAT_EQ(left, static_cast<float>(w[2] + w[3]) / 255.0f);
	const auto mix = ground::MaterialsAt(sources, {10.0f, 8.5f * ground::k_TexelSize});
	EXPECT_NEAR(WeightOf(mix, 9), 0.5f * (left + right), 1e-6f);
	EXPECT_NEAR(WeightOf(mix, 1), 1.0f - 0.5f * (left + right), 1e-6f);
}

// Below altitude 1 the texel is clear: a land at altitude 1 (h = 255 < 0x100) has no material and no coast alpha
TEST(ModNatureGround, BelowAltitudeOneNothingIsDrawn)
{
	auto land = MakeLand(1, [](int, int) { return Cell(1); });
	land->countries = {Uniform(2, 5, 192)};
	const auto sample = ground::SampleAt(land->Sources(), {55.0f, 66.0f});
	EXPECT_EQ(sample.count, 0u);
	EXPECT_FLOAT_EQ(sample.clear, 1.0f);
	EXPECT_FLOAT_EQ(sample.shore, 0.0f);
	EXPECT_TRUE(sample.onLand);
	// off the blocks: nothing, and not on land
	const auto off = ground::SampleAt(land->Sources(), {200.0f, 66.0f});
	EXPECT_EQ(off.count, 0u);
	EXPECT_FALSE(off.onLand);
}

// The drawn triangle's height. Cell (20, 20) with corners 10 (x, z), 20 (x, z + 1), 30 (x + 1, z), 40 (x + 1, z + 1),
// not split, at the fractions (0.5, 0.25), the point (205, 202.5): the triangle from (x, z) to (x + 1, z + 1) through
// (x + 1, z) (fx > fz), c01 = 10 + 40 - 30 = 20; in the 1/256 steps: at x + 1 (40 - 30) x 64 + 30 x 256 = 8320, at x
// (20 - 10) x 64 + 10 x 256 = 3200, height ((8320 - 3200) x 128 >> 8) + 3200 = 5760 / 256 = 22.5 units = 15.075 m.
// Split, with (x + 1, z + 1) at 0, at (0.75, 0.75), the point (207.5, 207.5): the triangle of (x, z + 1), (x + 1, z),
// (x + 1, z + 1): 0 x 0.5 + 30 x 0.25 + 20 x 0.25 = 12.5 units = 8.375 m
TEST(ModNatureGround, HeightIsTheDrawnTriangles)
{
	const auto corners = [](bool split, uint8_t last) {
		return MakeLand(2, [split, last](int x, int z) {
			if (x == 20 && z == 20)
			{
				return Cell(10, 0, split);
			}
			if (x == 20 && z == 21)
			{
				return Cell(20);
			}
			if (x == 21 && z == 20)
			{
				return Cell(30);
			}
			if (x == 21 && z == 21)
			{
				return Cell(last);
			}
			return Cell(50);
		});
	};
	auto plain = corners(false, 40);
	plain->countries = {Uniform(0, 0, 0)};
	EXPECT_FLOAT_EQ(ground::HeightAt(plain->Sources(), {205.0f, 202.5f}), 22.5f * 0.67f);
	EXPECT_FLOAT_EQ(ground::SampleAt(plain->Sources(), {205.0f, 202.5f}).height, 22.5f * 0.67f);
	auto split = corners(true, 0);
	split->countries = {Uniform(0, 0, 0)};
	EXPECT_FLOAT_EQ(ground::HeightAt(split->Sources(), {207.5f, 207.5f}), 12.5f * 0.67f);
}

// The drawn mesh puts every corner of altitude 3 or less at the sea: cell (3, 3) at 3 is drawn at 0 at its corner
// (30, 30); at 4 it is 4 x 0.67 = 2.68 m. No block: the sea's level
TEST(ModNatureGround, CornersAtThreeOrLessAreDrawnAtTheSea)
{
	for (const uint8_t altitude : {uint8_t {3}, uint8_t {4}})
	{
		auto land = MakeLand(1, [altitude](int x, int z) { return x == 3 && z == 3 ? Cell(altitude) : Cell(10); });
		land->countries = {Uniform(0, 0, 0)};
		EXPECT_FLOAT_EQ(ground::HeightAt(land->Sources(), {30.0f, 30.0f}), altitude == 3 ? 0.0f : 4.0f * 0.67f);
		EXPECT_FLOAT_EQ(ground::HeightAt(land->Sources(), {300.0f, 30.0f}), ground::k_DrawnSeaLevel);
	}
}

// A land rising 5 units a cell along x (altitude 20 + 5x): every corner's smooth normal is normalize(-6.7, 20, 0) (the
// heights one cell before and after differ by 10 x 0.67 = 6.7 m over 20 m), so the slope is atan(6.7 / 20) = 18.5208
// degrees anywhere inside, facing -x. A flat land: straight up, slope 0
TEST(ModNatureGround, SlopeOfAnEvenRise)
{
	auto rise = MakeLand(2, [](int x, int) { return Cell(static_cast<uint8_t>(20 + 5 * x)); });
	rise->countries = {Uniform(0, 0, 0)};
	const auto sample = ground::SampleAt(rise->Sources(), {105.3f, 77.7f});
	EXPECT_NEAR(sample.slopeDegrees, 18.5208f, 1e-3f);
	EXPECT_LT(sample.normal.x, 0.0f);
	EXPECT_NEAR(sample.normal.z, 0.0f, 1e-6f);
	auto flat = MakeLand(2, [](int, int) { return Cell(60); });
	flat->countries = {Uniform(0, 0, 0)};
	const auto level = ground::SampleAt(flat->Sources(), {105.3f, 77.7f});
	EXPECT_FLOAT_EQ(level.slopeDegrees, 0.0f);
	EXPECT_FLOAT_EQ(level.normal.y, 1.0f);
}

// The normals are the corners' smooth ones weighed across the triangle, not the triangle's flat one. A flat land at
// 50 with cell (10, 10) raised to 80: the corner (10, 10) has its four neighbours at 50, so it points straight up; the
// corner (11, 10) has (10, 10) at 53.6 m before it and (12, 10) at 33.5 m after it: normalize(20.1, 20, 0), 45.1429
// degrees from up. Half way between them, (105, 100) (fractions 0.5, 0: both triangles' edge), the normal is their
// bisector: 22.5714 degrees
TEST(ModNatureGround, NormalsAreTheMeshCornersWeighed)
{
	auto land = MakeLand(2, [](int x, int z) { return x == 10 && z == 10 ? Cell(80) : Cell(50); });
	land->countries = {Uniform(0, 0, 0)};
	const auto sources = land->Sources();
	EXPECT_FLOAT_EQ(ground::NormalAt(sources, {100.0f, 100.0f}).y, 1.0f);
	EXPECT_NEAR(ground::SampleAt(sources, {110.0f, 100.0f}).slopeDegrees, 45.1429f, 1e-3f);
	const auto middle = ground::SampleAt(sources, {105.0f, 100.0f});
	EXPECT_NEAR(middle.slopeDegrees, 22.5714f, 1e-3f);
	EXPECT_NEAR(middle.normal.x, 0.383835f, 1e-5f);
}

// The coast fade, the block texture's coast alpha out of 15. At a uniform altitude a, h = 255 a; with noise n,
// e = h + 4 x (signed) n: altitude 2, e = 510 < 0x200: 0; altitude 3, e = 765: 15 + (15 x 765 - 14250) / 438 = 15 + (-6)
// = 9, the table's 10: 10 / 15; with noise 16, e = 829: 15 + (-4) = 11, the table's 11: 11 / 15; altitude 4, h = 1020,
// e past 0x3B6: 15 / 15
TEST(ModNatureGround, ShoreIsTheCoastAlpha)
{
	const auto shoreOf = [](uint8_t altitude, uint8_t noise) {
		auto land = MakeLand(1, [altitude](int, int) { return Cell(altitude); });
		land->countries = {Uniform(0, 0, 0)};
		std::ranges::fill(land->noise, noise);
		return ground::SampleAt(land->Sources(), {83.3f, 21.9f}).shore;
	};
	EXPECT_NEAR(shoreOf(2, 0), 0.0f, 1e-6f);
	EXPECT_NEAR(shoreOf(3, 0), 10.0f / 15.0f, 1e-6f);
	EXPECT_NEAR(shoreOf(3, 16), 11.0f / 15.0f, 1e-6f);
	EXPECT_NEAR(shoreOf(4, 0), 1.0f, 1e-6f);
}

// The warp: none at amplitude 0; at most the amplitude (capped at k_MostWarp) away; the same point every time; smooth
// (1 cm apart, the warped points at most 4 cm apart: each axis's move changes by at most 3 x 8 / sqrt(2) / 8 metres a
// metre, so 1 cm moves them at most sqrt(3.1^2 + 2.1^2) cm); and
// only the material read moves: height, normal and shore are those of the point itself
TEST(ModNatureGround, WarpMovesOnlyTheMaterialReadAndAtMostItsCap)
{
	const ground::Warp none {.amplitude = 0.0f, .wavelength = 8.0f, .seed = 3};
	const ground::Warp wide {.amplitude = 12.0f, .wavelength = 8.0f, .seed = 3};
	float longest = 0.0f;
	float step = 0.0f;
	for (int i = 0; i < 2000; ++i)
	{
		const glm::vec2 p(static_cast<float>(i) * 1.37f + 0.11f, static_cast<float>(i % 97) * 3.1f + 0.4f);
		EXPECT_EQ(ground::WarpedPoint(none, p), p);
		const auto moved = ground::WarpedPoint(wide, p);
		EXPECT_EQ(moved, ground::WarpedPoint(wide, p));
		longest = std::max(longest, glm::distance(moved, p));
		step = std::max(step, glm::distance(moved, ground::WarpedPoint(wide, p + glm::vec2(0.01f, 0.0f))));
	}
	EXPECT_LE(longest, ground::k_MostWarp + 1e-4f);
	EXPECT_GT(longest, 0.5f);
	EXPECT_LE(step, 0.04f);

	auto land = VariedLand(7);
	const auto still = ground::SampleAt(land->Sources(), {123.4f, 87.6f});
	land->warp = {.amplitude = 2.0f, .wavelength = 8.0f, .seed = 11};
	const auto warped = ground::SampleAt(land->Sources(), {123.4f, 87.6f});
	EXPECT_EQ(warped.height, still.height);
	EXPECT_EQ(warped.normal, still.normal);
	EXPECT_EQ(warped.shore, still.shore);
}

// No jump across a cell edge, a triangle's diagonal or a block edge (x or z = 160): pairs 1 cm apart. The materials'
// weights and the shore are blends of the four texels around the point by their distances to the texel centres, which
// change by at most 0.01 / 0.625 = 0.016 over 1 cm. The normals: on each triangle the corners' normals weighed by the
// point's place, whose weights change by at most (sqrt(2) + 2) / 10 per metre together; the corners within 42 degrees
// of up (chords under 1.34) and the weighed normal at least 0.743 long (its height, 20 / sqrt(400 + 2 x 12.73^2)), so at
// most 0.01 x 0.342 x 1.34 / 0.743 = 0.0062 a pair, and the slope at most 0.0062 x pi / 2 rad = 0.56 degrees
TEST(ModNatureGround, NoJumpAcrossCellTriangleAndBlockEdges)
{
	for (const uint32_t salt : {1u, 2u, 3u})
	{
		const auto land = VariedLand(salt);
		Jumps jumps;
		const auto splitAt = [salt](int x, int z) { return ((Hash(x, z, salt) >> 12) & 1u) != 0; };
		// every cell of the land but the map's first, whose lower edges are its edge
		jumps.AcrossCells(land->Sources(), {1, 1}, {31, 31}, splitAt);
		EXPECT_EQ(jumps.pairs, 31u * 31u * 3u * 3u);
		EXPECT_EQ(jumps.offBlock, 0u);
		EXPECT_LE(jumps.materials, 0.017f) << "salt " << salt;
		EXPECT_LE(jumps.shore, 0.017f) << "salt " << salt;
		EXPECT_LE(jumps.normal, 0.0062f) << "salt " << salt;
		EXPECT_LE(jumps.slope, 0.56f) << "salt " << salt;
	}
}

// At each texel's centre, with no warp, the texel alone is read: the shares are those the texel rule gives the texel
// (InputsOf and TexelMaterials of each corner's country, the painter's own), and the sample's first material is the
// heaviest of them (the lower index between equals). Every third texel of two blocks of the varied land
TEST(ModNatureGround, TheTypeReadIsThePaintersAtTexelCentres)
{
	const auto land = VariedLand(5);
	const auto sources = land->Sources();
	const block_texture::Sources painter {
	    .countries = land->countries,
	    .materials = {.texels = {}, .count = 0},
	    .noise = land->noise,
	    .bump = {},
	    .altitudeBits = 8,
	};
	size_t compared = 0;
	for (const glm::ivec2 block : {glm::ivec2(0, 0), glm::ivec2(1, 1)})
	{
		const auto& cells = land->blocks.at(static_cast<size_t>(block.x) * 2 + static_cast<size_t>(block.y));
		for (int tx = 0; tx < 256; tx += 3)
		{
			for (int tz = 0; tz < 256; tz += 3)
			{
				const auto shares = PainterShares(cells, painter, {tx, tz});
				const glm::ivec2 texel = block * 256 + glm::ivec2(tx, tz);
				const auto mix = ground::TexelMixAt(sources, texel);
				ASSERT_EQ(mix.count, shares.size());
				for (const auto& [index, units] : shares)
				{
					EXPECT_FLOAT_EQ(WeightOf(mix, index), static_cast<float>(units) / 65280.0f);
				}
				const auto sample = ground::SampleAt(sources, (glm::vec2(texel) + 0.5f) * ground::k_TexelSize);
				const auto heaviest = std::ranges::min(shares, [](const auto& a, const auto& b) {
					return a.second != b.second ? a.second > b.second : a.first < b.first;
				});
				ASSERT_GT(sample.count, 0u);
				EXPECT_EQ(sample.materials[0].index, heaviest.first);
				++compared;
			}
		}
	}
	// 2 blocks x 86 x 86 texels
	EXPECT_EQ(compared, 2u * 86u * 86u);
}

// The same over Land1's own blocks: every eighth block's cells' edges and diagonals, and its texels' read against the
// texel rule. The normals' bound is worked from the block itself: its corners' normals, the shortest weighed normal at
// least the lowest corner normal's height. The pairs across a block edge with no block beyond (the land's edge, where
// the drawn mesh ends) compare no normal (Jumps::offBlock): on Land1 those 240 of the 29952 pairs step up to 0.072 to
// the straight-up normal off the land, while every pair with both sides on a block stays within 0.0015
TEST(ModNatureGround, Land1BlocksHaveNoJump)
{
	const auto path = Land1Path();
	if (!std::filesystem::exists(path))
	{
		GTEST_SKIP() << "no Land1.lnd at " << path.string();
	}
	const auto file = std::make_unique<lnd::LNDFile>();
	ASSERT_EQ(file->Open(path), lnd::LNDResult::Success);
	ASSERT_FALSE(file->GetBlocks().empty());
	const auto land = ground::GroundOfFile(*file);
	const auto sources = land.Sources();
	const block_texture::Sources painter {
	    .countries = file->GetCountries(),
	    .materials = {.texels = {}, .count = 0},
	    .noise = land.noise,
	    .bump = {},
	    .altitudeBits = file->GetAltitudeBits(),
	};
	size_t index = 0;
	size_t drawn = 0;
	for (const auto& block : file->GetBlocks())
	{
		if (index++ % 8 != 0)
		{
			continue;
		}
		const glm::ivec2 first(static_cast<int>(block.blockX) * 16, static_cast<int>(block.blockZ) * 16);
		float lowest = 1.0f;
		// the block's corners and those of the cells before it, which the pairs across its lower edges reach
		for (int x = -1; x <= 16; ++x)
		{
			for (int z = -1; z <= 16; ++z)
			{
				const glm::vec2 corner(glm::ivec2(first.x + x, first.y + z));
				lowest = std::min(lowest, ground::NormalAt(sources, corner * ground::k_CellSize).y);
			}
		}
		Jumps jumps;
		const auto splitAt = [&block](int x, int z) {
			return block.cells.at(static_cast<size_t>(x % 16) * 17 + static_cast<size_t>(z % 16)).properties.split != 0;
		};
		jumps.AcrossCells(sources, first, first + 15, splitAt);
		EXPECT_LE(jumps.materials, 0.017f) << "block " << block.blockX << ", " << block.blockZ;
		EXPECT_LE(jumps.shore, 0.017f) << "block " << block.blockX << ", " << block.blockZ;
		const float normalBound = 0.01f * 0.342f * 2.0f / std::max(lowest, 0.05f);
		EXPECT_LE(jumps.normal, normalBound) << "block " << block.blockX << ", " << block.blockZ;
		EXPECT_LE(jumps.slope, normalBound * 90.0f) << "block " << block.blockX << ", " << block.blockZ;

		for (int tx = 0; tx < 256; tx += 7)
		{
			for (int tz = 0; tz < 256; tz += 7)
			{
				const auto shares = PainterShares(block.cells, painter, {tx, tz});
				const glm::ivec2 texel = first * 16 + glm::ivec2(tx, tz);
				const auto mix = ground::TexelMixAt(sources, texel);
				ASSERT_EQ(mix.count, shares.size());
				for (const auto& [material, units] : shares)
				{
					EXPECT_FLOAT_EQ(WeightOf(mix, material), static_cast<float>(units) / 65280.0f);
				}
				drawn += shares.empty() ? 0u : 1u;
			}
		}
	}
	// the land has drawn texels
	EXPECT_GT(drawn, 0u);
}

// The ground probe's readout: the point, the height, the slope and the shore, then each material with its weight and
// its class's words (biome 0 is "meadow", ground 1 "sand"; "-" for none), what was left out and the clear share
TEST(GroundProbe, ReadoutNamesTheMaterialsAndTheirWords)
{
	ground::GroundSample sample;
	sample.count = 2;
	sample.materials[0] = {.index = 3, .weight = 0.75f, .materialClass = {.biome = 0, .ground = 1}};
	sample.materials[1] = {.index = 5, .weight = 0.25f, .materialClass = {}};
	sample.leftOut = 0.125f;
	sample.clear = 0.0f;
	sample.height = 12.5f;
	sample.slopeDegrees = 5.3f;
	sample.shore = 1.0f;
	sample.onLand = true;
	EXPECT_EQ(debug::ground_probe::TextOf(sample, {100.5f, 200.25f}),
	          "ground at (100.50, 200.25)\n"
	          "height 12.50 m above the sea, slope 5.3 deg, shore 1.00\n"
	          "material 3 75.0% meadow sand\n"
	          "material 5 25.0% - -\n"
	          "left out 12.5%, clear 0.0%");
	ground::GroundSample none;
	EXPECT_EQ(debug::ground_probe::TextOf(none, {1.0f, 2.0f}), "ground at (1.00, 2.00), no block\n"
	                                                           "height 0.00 m above the sea, slope 0.0 deg, shore 0.00\n"
	                                                           "no material drawn");
}
