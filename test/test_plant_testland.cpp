/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The plants' test land (apps/lndtool/testland): each strip's ground, altitude, water and sound pinned; its pictures
// against the pale-figure rule the plants' ground colour uses (the figure is one, its two look-alikes are not); and the
// land written and read back as the game reads it

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <gtest/gtest.h>

#include "3D/LandData.h"

#include "../apps/lndtool/testland/PlantTestLand.h"

using namespace openblack::lnd;
using namespace openblack::lnd::plant_testland;

namespace
{
/// A strip's middle cell
int MiddleX(Strip strip)
{
	return (static_cast<int>(strip) * k_CellsAcrossStrip) + (k_CellsAcrossStrip / 2);
}

Ambient AmbientOf(const LNDCell& cell)
{
	return static_cast<Ambient>((cell.flags >> 2) & 0xF);
}

/// The first material a cell's country gives at its altitude
uint16_t TypeAt(int x, int z)
{
	const auto country = CountryOf(CountryAt(x, z));
	const auto material = country.materials.at(AltitudeAt(x, z)).indices[0];
	return k_MaterialTypes.at(material);
}

/// The pale-figure rule (the plants' ground colour): a texel of saturation under 0.3 and value over the picture's median
/// value plus 0.25 is pale; a picture is a figure when pale texels are at least 10% and the aligned 8 x 8 squares with
/// at least 48 pale texels at least 4%
struct FigureShares
{
	double pale {0.0};
	double squares {0.0};
};

FigureShares SharesOf(const LNDMaterial& material)
{
	std::vector<double> values;
	std::vector<double> saturations;
	for (const auto& texel : material.texels)
	{
		const double r = texel.r / 31.0;
		const double g = texel.g / 31.0;
		const double b = texel.b / 31.0;
		const double most = std::max({r, g, b});
		const double least = std::min({r, g, b});
		values.push_back(most);
		saturations.push_back(most > 0.0 ? (most - least) / most : 0.0);
	}
	auto sorted = values;
	std::ranges::nth_element(sorted, sorted.begin() + static_cast<std::ptrdiff_t>(sorted.size() / 2));
	const double median = sorted.at(sorted.size() / 2);
	std::vector<bool> pale(values.size());
	size_t paleCount = 0;
	for (size_t i = 0; i < values.size(); ++i)
	{
		pale[i] = saturations[i] < 0.3 && values[i] > median + 0.25;
		paleCount += pale[i] ? 1 : 0;
	}
	size_t squares = 0;
	for (int sz = 0; sz < LNDMaterial::k_Height; sz += 8)
	{
		for (int sx = 0; sx < LNDMaterial::k_Width; sx += 8)
		{
			int inside = 0;
			for (int z = sz; z < sz + 8; ++z)
			{
				for (int x = sx; x < sx + 8; ++x)
				{
					inside += pale[static_cast<size_t>((z * LNDMaterial::k_Width) + x)] ? 1 : 0;
				}
			}
			squares += inside >= 48 ? 1 : 0;
		}
	}
	return {.pale = static_cast<double>(paleCount) / static_cast<double>(values.size()),
	        .squares = static_cast<double>(squares) / (32.0 * 32.0)};
}

bool IsFigure(const FigureShares& shares)
{
	return shares.pale >= 0.10 && shares.squares >= 0.04;
}
} // namespace

TEST(PlantTestLand, EachStripIsItsGroundAndSound)
{
	struct Expected
	{
		Strip strip;
		uint16_t type;
		uint8_t altitude;
		Ambient ambient;
	};
	// each strip's middle, in its second block
	const std::vector<Expected> expected = {
	    {Strip::Meadow, 18, k_LowlandAltitude, Ambient::Countryside},
	    {Strip::UntypedMeadow, k_UntypedMaterial, k_LowlandAltitude, Ambient::Countryside},
	    {Strip::Jungle, 42, k_LowlandAltitude, Ambient::Jungle},
	    {Strip::Snow, 27, k_SnowAltitude, Ambient::Arctic},
	    {Strip::Sand, 7, k_SandAltitude, Ambient::Desert},
	    {Strip::Coast, 7, k_CoastLandAltitude, Ambient::Countryside},
	    {Strip::Figure, 18, k_LowlandAltitude, Ambient::Countryside},
	    {Strip::Generic, k_UntypedMaterial, k_LowlandAltitude, Ambient::Countryside},
	};
	constexpr int k_Z = k_CellsPerBlock + 8;
	for (const auto& [strip, type, altitude, ambient] : expected)
	{
		const auto cell = CellAt(MiddleX(strip), k_Z);
		EXPECT_EQ(StripAt(MiddleX(strip)), strip);
		EXPECT_EQ(TypeAt(MiddleX(strip), k_Z), type) << NameOf(strip);
		EXPECT_EQ(cell.altitude, altitude) << NameOf(strip);
		EXPECT_EQ(AmbientOf(cell), ambient) << NameOf(strip);
		EXPECT_EQ(cell.properties.hasWater, 0) << NameOf(strip);
		EXPECT_EQ(cell.luminosity, 0xFF);
	}
	// every strip is two blocks wide, so a cell's neighbours three across stay in its strip away from its edges
	EXPECT_EQ(StripAt(0), Strip::Meadow);
	EXPECT_EQ(StripAt(k_CellsAcrossStrip - 1), Strip::Meadow);
	EXPECT_EQ(StripAt(k_CellsAcrossStrip), Strip::UntypedMeadow);
	EXPECT_EQ(StripAt(k_CellsAcross), Strip::Generic);
}

TEST(PlantTestLand, TheSlopeIsSteepBrownEarthUpToGreyRock)
{
	const int first = static_cast<int>(Strip::Slope) * k_CellsAcrossStrip;
	EXPECT_EQ(AltitudeAt(first, 20), k_SlopeFoot);
	EXPECT_EQ(TypeAt(first, 20), 5); // earth
	EXPECT_EQ(AltitudeAt(first + 31, 20), k_SlopeTop);
	EXPECT_EQ(TypeAt(first + 31, 20), 15); // solid rock, above k_RockAltitude
	// a cell's rise over its 10 metres, at 0.67 m a unit: steeper than 35 degrees
	const int rise = AltitudeAt(first + 13, 20) - AltitudeAt(first + 12, 20);
	EXPECT_EQ(rise, k_SlopeRise);
	const double degrees = std::atan((rise * 0.67) / 10.0) * 180.0 / std::numbers::pi;
	EXPECT_GT(degrees, 35.0);
	EXPECT_GT(k_SlopeTop, k_RockAltitude);
}

TEST(PlantTestLand, TheSnowsLastBlockIsSnowyTops)
{
	const int x = MiddleX(Strip::Snow);
	EXPECT_EQ(TypeAt(x, 8), 27);
	EXPECT_EQ(TypeAt(x, (2 * k_CellsPerBlock) + 8), 30);
	EXPECT_EQ(AmbientOf(CellAt(x, (2 * k_CellsPerBlock) + 8)), Ambient::Arctic);
}

TEST(PlantTestLand, TheSandHasAFreshLakeWithItsShoreAndDesertFarFromIt)
{
	const int first = static_cast<int>(Strip::Sand) * k_CellsAcrossStrip;
	const auto lake = CellAt(first + 16, 8);
	EXPECT_EQ(lake.altitude, 0);
	EXPECT_EQ(lake.properties.hasWater, 1);
	EXPECT_NE(lake.flags & LNDCell::k_FullWaterFlag, 0);
	EXPECT_EQ(AmbientOf(lake), Ambient::FreshWater);
	// the shore, a cell from the lake: dry sand, still water's sound
	const auto shore = CellAt(first + k_LakeFirstX - 1, 8);
	EXPECT_EQ(shore.properties.hasWater, 0);
	EXPECT_EQ(shore.altitude, k_SandAltitude);
	EXPECT_EQ(AmbientOf(shore), Ambient::FreshWater);
	EXPECT_EQ(TypeAt(first + k_LakeFirstX - 1, 8), 7);
	// far from it
	EXPECT_EQ(AmbientOf(CellAt(first + 2, 1)), Ambient::Countryside);
	EXPECT_EQ(AmbientOf(CellAt(first + 16, (2 * k_CellsPerBlock) + 8)), Ambient::Desert);
}

TEST(PlantTestLand, TheCoastHasTheSeaItsCoastLineAndABeach)
{
	const int x = MiddleX(Strip::Coast);
	const auto sea = CellAt(x, 2);
	EXPECT_EQ(sea.altitude, 0);
	EXPECT_EQ(sea.properties.hasWater, 1);
	EXPECT_NE(sea.flags & LNDCell::k_FullWaterFlag, 0);
	EXPECT_EQ(AmbientOf(sea), Ambient::Sea);
	const auto line = CellAt(x, k_SeaLastZ + 1);
	EXPECT_EQ(line.properties.coastLine, 1);
	EXPECT_EQ(line.properties.hasWater, 0);
	EXPECT_EQ(AmbientOf(line), Ambient::Coastal);
	EXPECT_EQ(line.altitude, 2);
	EXPECT_EQ(CellAt(x, k_SeaLastZ + 2).properties.coastLine, 0);
	EXPECT_EQ(CellAt(x, k_BeachLastZ).altitude, 16);
}

TEST(PlantTestLand, TheFigureIsWholeThenHalfBlendedOverTheMeadow)
{
	const int x = MiddleX(Strip::Figure);
	const auto whole = CountryOf(CountryAt(x, 8)).materials.at(k_LowlandAltitude);
	EXPECT_EQ(whole.indices[0], static_cast<uint32_t>(Material::Figure));
	EXPECT_EQ(whole.indices[1], static_cast<uint32_t>(Material::Figure));
	const auto half = CountryOf(CountryAt(x, (2 * k_CellsPerBlock) + 8)).materials.at(k_LowlandAltitude);
	EXPECT_EQ(half.indices[0], static_cast<uint32_t>(Material::Figure));
	EXPECT_EQ(half.indices[1], static_cast<uint32_t>(Material::Meadow));
	EXPECT_EQ(half.coefficient, k_HalfBlend);
}

TEST(PlantTestLand, OnlyTheFigureIsAFigureByThePaleTexelsRule)
{
	for (int m = 0; m < k_MaterialCount; ++m)
	{
		const auto material = static_cast<Material>(m);
		const auto picture = std::make_unique<LNDMaterial>(MaterialOf(material));
		EXPECT_EQ(picture->type, k_MaterialTypes.at(static_cast<size_t>(m)));
		const auto shares = SharesOf(*picture);
		EXPECT_EQ(IsFigure(shares), material == Material::Figure) << m << ": " << shares.pale << ", " << shares.squares;
		if (material == Material::Figure)
		{
			// clearly inside the rule: about an eighth pale, in solid shapes
			EXPECT_GT(shares.pale, 0.12);
			EXPECT_LT(shares.pale, 0.18);
			EXPECT_GT(shares.squares, 0.08);
		}
		if (material == Material::SnowyTops)
		{
			// as the game's snowy tops: about a tenth pale, but thin
			EXPECT_GT(shares.pale, 0.08);
			EXPECT_LT(shares.squares, 0.03);
		}
		if (material == Material::SpeckledRock)
		{
			// lone specks, about one texel in fifty
			EXPECT_GT(shares.pale, 0.015);
			EXPECT_LT(shares.pale, 0.025);
			EXPECT_EQ(shares.squares, 0.0);
		}
	}
}

TEST(PlantTestLand, TheLandIsWrittenAndReadAsTheGameReadsIt)
{
	LNDFile land;
	Fill(land);
	std::ostringstream out(std::ios::binary);
	ASSERT_EQ(land.Write(out), LNDResult::Success);
	const auto bytes = std::move(out).str();
	LNDFile read;
	ASSERT_EQ(read.Open(std::vector<uint8_t>(bytes.begin(), bytes.end())), LNDResult::Success);
	const auto data = openblack::LandData::FromLnd(read);
	EXPECT_EQ(data.blocks.size(), static_cast<size_t>(k_BlocksAcross * k_BlocksAlong));
	EXPECT_EQ(data.countries.size(), static_cast<size_t>(k_CountryCount));
	EXPECT_EQ(data.materials.size(), static_cast<size_t>(k_MaterialCount));
	EXPECT_EQ(data.blocksPerSide, 32);
	// each block where its coordinates say, its corners the land's
	const auto& block = data.blocks.at(static_cast<size_t>((7 * k_BlocksAlong) + 1));
	EXPECT_EQ(block.blockX, 7u);
	EXPECT_EQ(block.blockZ, 1u);
	EXPECT_EQ(block.mapX, 7 * 160.0f);
	const auto& corner = block.cells.at(static_cast<size_t>((5 * 17) + 3));
	const auto expected = CellAt((7 * k_CellsPerBlock) + 5, k_CellsPerBlock + 3);
	EXPECT_EQ(corner.altitude, expected.altitude);
	EXPECT_EQ(corner.flags, expected.flags);
	EXPECT_EQ(data.blockIndexLookup.at((7 * 32) + 1), (7 * k_BlocksAlong) + 2);
	// written twice, the same bytes
	LNDFile again;
	Fill(again);
	std::ostringstream second(std::ios::binary);
	ASSERT_EQ(again.Write(second), LNDResult::Success);
	EXPECT_EQ(std::move(second).str(), bytes);
}
