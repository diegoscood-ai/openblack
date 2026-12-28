/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <string_view>

#include <LNDFile.h>

// The plants' test land (docs/wiki/sdk/plants.md#the-test-land): a small landscape, made here and written by lndtool,
// never read from the game's data, of nine strips side by side along x, each two blocks wide and three long, each a
// kind of ground the plant rules tell apart: a meadow, the same meadow of untyped materials, a dark jungle, a steep
// brown slope up to grey rock, high snow beside snowy tops, sand by a fresh-water lake and far from water, sand on a
// sea coast, a pale figure painted over grass (whole and half blended), and a ground no rule fits. Its pictures are
// drawn here too. Pure: the same land every time.
namespace openblack::lnd::plant_testland
{

/// The strips, from x 0
enum class Strip : uint8_t
{
	Meadow,
	UntypedMeadow,
	Jungle,
	Slope,
	Snow,
	Sand,
	Coast,
	Figure,
	Generic,
	_count
};
inline constexpr int k_StripCount = static_cast<int>(Strip::_count);

/// The materials, in the file's order
enum class Material : uint8_t
{
	Meadow,
	UntypedMeadow,
	Jungle,
	Earth,
	SpeckledRock,
	Snow,
	SnowyTops,
	Sand,
	Figure,
	Generic,
	_count
};
inline constexpr int k_MaterialCount = static_cast<int>(Material::_count);

/// The terrain type of the materials the land editor makes, as the skirmish lands have: none of info.dat's
inline constexpr uint16_t k_UntypedMaterial = 7967;
/// Each material's terrain type: info.dat's ground numbers (18 grass, 42 jungle floor, 5 earth, 15 solid rock, 27 snow,
/// 30 snowy mountain tops, 7 sand), or k_UntypedMaterial
inline constexpr std::array<uint16_t, k_MaterialCount> k_MaterialTypes = {18, k_UntypedMaterial, 42, 5, 15, 27, 30, 7,
                                                                          18, k_UntypedMaterial};

/// The ambient sound types, a cell's flags bits 2 to 5
enum class Ambient : uint8_t
{
	Sea = 1,
	FreshWater = 2,
	Coastal = 3,
	Jungle = 4,
	Arctic = 5,
	Desert = 6,
	Countryside = 7,
};

inline constexpr int k_CellsPerBlock = 16;
/// A strip's blocks across (x) and along (z)
inline constexpr int k_StripBlocksAcross = 2;
inline constexpr int k_BlocksAlong = 3;
inline constexpr int k_CellsAcrossStrip = k_StripBlocksAcross * k_CellsPerBlock;
inline constexpr int k_BlocksAcross = k_StripCount * k_StripBlocksAcross;
/// The land's cells along x and z (its corners one more)
inline constexpr int k_CellsAcross = k_BlocksAcross * k_CellsPerBlock;
inline constexpr int k_CellsAlong = k_BlocksAlong * k_CellsPerBlock;

/// The altitudes, in the file's units: the lowland, the slope's foot and top, the snow, the sand, the coast's land
inline constexpr uint8_t k_LowlandAltitude = 30;
inline constexpr uint8_t k_SlopeFoot = 40;
/// The slope's rise a cell, over 16 cells: 12 units of 0.67 m over 10 m, about 39 degrees
inline constexpr uint8_t k_SlopeRise = 12;
inline constexpr uint8_t k_SlopeTop = k_SlopeFoot + (k_SlopeRise * 16);
/// From this altitude the slope's country gives the grey rock
inline constexpr int k_RockAltitude = 150;
inline constexpr uint8_t k_SnowAltitude = 200;
inline constexpr uint8_t k_SandAltitude = 25;
inline constexpr uint8_t k_CoastLandAltitude = 20;

/// The lake in the sand strip's first block, in the strip's own cells: x from 8 to 23, z from 4 to 11; its shore the
/// cells within k_ShoreCells of it
inline constexpr int k_LakeFirstX = 8;
inline constexpr int k_LakeLastX = 23;
inline constexpr int k_LakeFirstZ = 4;
inline constexpr int k_LakeLastZ = 11;
inline constexpr int k_ShoreCells = 2;
/// The coast strip's sea, cells z 0 to 7; its beach rising over z 8 to 15, the first row its coast line
inline constexpr int k_SeaLastZ = 7;
inline constexpr int k_BeachLastZ = 15;

/// The figure's half blend, out of 256 (the land's coefficient)
inline constexpr uint32_t k_HalfBlend = 128;

/// A strip's name, for the tool and the test's messages
[[nodiscard]] std::string_view NameOf(Strip strip);
/// The strip of a cell's x (a corner past the last strip is the last's)
[[nodiscard]] Strip StripAt(int x);
/// The country of a cell (its strip's, and the snow's and figure's third blocks their own)
[[nodiscard]] uint8_t CountryAt(int x, int z);
/// A corner's altitude
[[nodiscard]] uint8_t AltitudeAt(int x, int z);
/// A cell as the file holds it: its colour (its country's first material's), altitude, country, water, coast line and
/// ambient sound
[[nodiscard]] LNDCell CellAt(int x, int z);
/// The countries: each one or two materials for every altitude, the slope's earth below k_RockAltitude and rock above,
/// the half figure's the figure over the meadow at k_HalfBlend
inline constexpr int k_CountryCount = 10;
[[nodiscard]] LNDCountry CountryOf(int index);
/// A material's picture, 256 by 256 texels of 5 bits a channel, and its terrain type
[[nodiscard]] LNDMaterial MaterialOf(Material material);
/// The noise map (a hash of the texel) and the bump map (flat, 0x80, the materials' colours as they are)
[[nodiscard]] LNDBumpMap NoiseMap();
[[nodiscard]] LNDBumpMap BumpMap();

/// The whole land into an empty file: its blocks along z then x, its countries, materials and maps
void Fill(LNDFile& file);

} // namespace openblack::lnd::plant_testland
