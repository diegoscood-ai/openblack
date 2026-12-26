/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PlantTestLand.h"

#include <algorithm>
#include <memory>

namespace openblack::lnd::plant_testland
{
namespace
{
/// A colour of 5 bits a channel
struct Colour
{
	int r;
	int g;
	int b;
};

/// Each material's base colour
constexpr std::array<Colour, k_MaterialCount> k_BaseColours = {{
    {17, 24, 9},  // meadow: light yellow-green
    {17, 24, 9},  // the same meadow, untyped
    {4, 11, 4},   // jungle: dark green
    {16, 11, 6},  // earth: brown
    {16, 16, 16}, // rock: grey
    {30, 30, 31}, // snow: white
    {14, 14, 15}, // snowy tops: a darker grey under the streaks
    {27, 24, 15}, // sand
    {6, 12, 5},   // the figure's grass: green, its value about 0.4
    {15, 13, 11}, // no rule's ground: grey-brown
}};
/// The pale of the figure, the snowy tops' streaks and the rock's specks: saturation under 0.2, value about 0.8
constexpr Colour k_Pale {24, 25, 23};

uint32_t Hash(uint32_t x, uint32_t z, uint32_t salt)
{
	uint32_t h = (x * 0x9E3779B1u) ^ (z * 0x85EBCA77u) ^ (salt * 0xC2B2AE3Du);
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}

/// Whether a texel is the pale figure's: a stick figure of solid bars, each at least 20 texels wide
bool OnFigure(int x, int z)
{
	const auto inside = [x, z](int x0, int z0, int x1, int z1) { return x >= x0 && x < x1 && z >= z0 && z < z1; };
	return inside(108, 20, 148, 60)       // the head
	       || inside(116, 60, 140, 180)   // the body
	       || inside(64, 84, 192, 104)    // the arms
	       || inside(96, 180, 116, 252)   // a leg
	       || inside(140, 180, 160, 252); // the other leg
}

bool Pale(Material material, int x, int z)
{
	switch (material)
	{
	case Material::Figure:
		return OnFigure(x, z);
	case Material::SnowyTops:
		// thin streaks: one row in ten, broken every 16 texels
		return z % 10 == 0 && (x + (3 * z)) % 16 < 14;
	case Material::SpeckledRock:
		// lone specks, one texel in 49
		return x % 7 == 0 && z % 7 == 0;
	default:
		return false;
	}
}

Colour TexelColour(Material material, int x, int z)
{
	if (Pale(material, x, z))
	{
		return k_Pale;
	}
	const auto base = k_BaseColours.at(static_cast<size_t>(material));
	// a slight grain, one step either way
	const auto grain =
	    static_cast<int>(Hash(static_cast<uint32_t>(x), static_cast<uint32_t>(z), static_cast<uint32_t>(material)) % 3) - 1;
	const auto channel = [grain](int value) { return std::clamp(value + grain, 0, 31); };
	return {channel(base.r), channel(base.g), channel(base.b)};
}

Material FirstMaterialOf(uint8_t country)
{
	constexpr std::array<Material, k_CountryCount> k_First = {
	    Material::Meadow,    Material::UntypedMeadow, Material::Jungle, Material::Earth,  Material::Snow,
	    Material::SnowyTops, Material::Sand,          Material::Figure, Material::Figure, Material::Generic};
	return k_First.at(country);
}

Ambient AmbientAt(int x, int z)
{
	const int local = x - (static_cast<int>(StripAt(x)) * k_CellsAcrossStrip);
	switch (StripAt(x))
	{
	case Strip::Jungle:
		return Ambient::Jungle;
	case Strip::Snow:
		return Ambient::Arctic;
	case Strip::Sand:
		if (z < k_CellsPerBlock)
		{
			const bool nearLake = local >= k_LakeFirstX - k_ShoreCells && local <= k_LakeLastX + k_ShoreCells &&
			                      z >= k_LakeFirstZ - k_ShoreCells && z <= k_LakeLastZ + k_ShoreCells;
			return nearLake ? Ambient::FreshWater : Ambient::Countryside;
		}
		return Ambient::Desert;
	case Strip::Coast:
		if (z <= k_SeaLastZ)
		{
			return Ambient::Sea;
		}
		return z <= k_BeachLastZ ? Ambient::Coastal : Ambient::Countryside;
	default:
		return Ambient::Countryside;
	}
}

bool InLake(int x, int z)
{
	const int local = x - (static_cast<int>(StripAt(x)) * k_CellsAcrossStrip);
	return StripAt(x) == Strip::Sand && local >= k_LakeFirstX && local <= k_LakeLastX && z >= k_LakeFirstZ && z <= k_LakeLastZ;
}

bool InSea(int x, int z)
{
	return StripAt(x) == Strip::Coast && z <= k_SeaLastZ;
}
} // namespace

std::string_view NameOf(Strip strip)
{
	constexpr std::array<std::string_view, k_StripCount> k_Names = {"meadow", "untyped meadow", "jungle", "slope",  "snow",
	                                                                "sand",   "coast",          "figure", "generic"};
	return k_Names.at(static_cast<size_t>(strip));
}

Strip StripAt(int x)
{
	return static_cast<Strip>(std::clamp(x / k_CellsAcrossStrip, 0, k_StripCount - 1));
}

uint8_t CountryAt(int x, int z)
{
	const bool lastBlock = z >= 2 * k_CellsPerBlock;
	switch (StripAt(x))
	{
	case Strip::Meadow:
		return 0;
	case Strip::UntypedMeadow:
		return 1;
	case Strip::Jungle:
		return 2;
	case Strip::Slope:
		return 3;
	case Strip::Snow:
		return lastBlock ? 5 : 4;
	case Strip::Sand:
	case Strip::Coast:
		return 6;
	case Strip::Figure:
		return lastBlock ? 8 : 7;
	default:
		return 9;
	}
}

uint8_t AltitudeAt(int x, int z)
{
	const int local = x - (static_cast<int>(StripAt(x)) * k_CellsAcrossStrip);
	switch (StripAt(x))
	{
	case Strip::Slope:
		// flat at its foot over 8 cells, rising over 16, flat at its top over the last 8
		return static_cast<uint8_t>(k_SlopeFoot + (k_SlopeRise * std::clamp(local - 8, 0, 16)));
	case Strip::Snow:
		return k_SnowAltitude;
	case Strip::Sand:
		return InLake(x, z) ? uint8_t {0} : k_SandAltitude;
	case Strip::Coast:
		if (z <= k_SeaLastZ)
		{
			return 0;
		}
		// the beach from 2 to 16, then the land behind
		return z <= k_BeachLastZ ? static_cast<uint8_t>(2 * (z - k_SeaLastZ)) : k_CoastLandAltitude;
	default:
		return k_LowlandAltitude;
	}
}

LNDCell CellAt(int x, int z)
{
	LNDCell cell {};
	const auto colour = k_BaseColours.at(static_cast<size_t>(FirstMaterialOf(CountryAt(x, z))));
	cell.red = static_cast<uint8_t>(colour.r << 3);
	cell.green = static_cast<uint8_t>(colour.g << 3);
	cell.blue = static_cast<uint8_t>(colour.b << 3);
	cell.luminosity = 0xFF;
	cell.altitude = AltitudeAt(x, z);
	cell.properties.country = static_cast<uint8_t>(CountryAt(x, z) & 0xFu);
	const bool water = InLake(x, z) || InSea(x, z);
	cell.properties.hasWater = water ? 1 : 0;
	cell.properties.coastLine = StripAt(x) == Strip::Coast && z == k_SeaLastZ + 1 ? 1 : 0;
	cell.flags = static_cast<uint8_t>((static_cast<uint8_t>(AmbientAt(x, z)) << 2) | (water ? LNDCell::k_FullWaterFlag : 0));
	return cell;
}

LNDCountry CountryOf(int index)
{
	LNDCountry country {};
	for (uint32_t altitude = 0; altitude < country.materials.size(); ++altitude)
	{
		auto& entry = country.materials.at(altitude);
		if (index == 3)
		{
			const auto material = static_cast<uint32_t>(altitude < k_RockAltitude ? Material::Earth : Material::SpeckledRock);
			entry = {.indices = {material, material}, .coefficient = 0};
		}
		else if (index == 8)
		{
			entry = {.indices = {static_cast<uint32_t>(Material::Figure), static_cast<uint32_t>(Material::Meadow)},
			         .coefficient = k_HalfBlend};
		}
		else
		{
			const auto material = static_cast<uint32_t>(FirstMaterialOf(static_cast<uint8_t>(index)));
			entry = {.indices = {material, material}, .coefficient = 0};
		}
	}
	return country;
}

LNDMaterial MaterialOf(Material material)
{
	LNDMaterial texture {};
	texture.type = k_MaterialTypes.at(static_cast<size_t>(material));
	for (int z = 0; z < LNDMaterial::k_Height; ++z)
	{
		for (int x = 0; x < LNDMaterial::k_Width; ++x)
		{
			const auto colour = TexelColour(material, x, z);
			auto& texel = texture.texels.at(static_cast<size_t>((z * LNDMaterial::k_Width) + x));
			texel.r = static_cast<uint16_t>(colour.r);
			texel.g = static_cast<uint16_t>(colour.g);
			texel.b = static_cast<uint16_t>(colour.b);
			texel.a = 1;
		}
	}
	return texture;
}

LNDBumpMap NoiseMap()
{
	LNDBumpMap map {};
	for (size_t i = 0; i < map.texels.size(); ++i)
	{
		map.texels.at(i) =
		    static_cast<uint8_t>(Hash(static_cast<uint32_t>(i % 256), static_cast<uint32_t>(i / 256), 99) & 0xFF);
	}
	return map;
}

LNDBumpMap BumpMap()
{
	LNDBumpMap map {};
	map.texels.fill(0x80);
	return map;
}

void Fill(LNDFile& file)
{
	for (int bx = 0; bx < k_BlocksAcross; ++bx)
	{
		for (int bz = 0; bz < k_BlocksAlong; ++bz)
		{
			auto block = std::make_unique<LNDBlock>();
			// a block's corners run [x * 17 + z], its last row and column the first of the next block's
			for (int cx = 0; cx <= k_CellsPerBlock; ++cx)
			{
				for (int cz = 0; cz <= k_CellsPerBlock; ++cz)
				{
					block->cells.at(static_cast<size_t>((cx * (k_CellsPerBlock + 1)) + cz)) =
					    CellAt((bx * k_CellsPerBlock) + cx, (bz * k_CellsPerBlock) + cz);
				}
			}
			block->blockX = static_cast<uint32_t>(bx);
			block->blockZ = static_cast<uint32_t>(bz);
			block->mapX = static_cast<float>(bx) * 160.0f;
			block->mapZ = static_cast<float>(bz) * 160.0f;
			file.AddBlock(*block);
		}
	}
	for (int c = 0; c < k_CountryCount; ++c)
	{
		file.AddCountry(CountryOf(c));
	}
	for (int m = 0; m < k_MaterialCount; ++m)
	{
		const auto texture = std::make_unique<LNDMaterial>(MaterialOf(static_cast<Material>(m)));
		file.AddMaterial(*texture);
	}
	file.AddNoiseMap(NoiseMap());
	file.AddBumpMap(BumpMap());
}

} // namespace openblack::lnd::plant_testland
