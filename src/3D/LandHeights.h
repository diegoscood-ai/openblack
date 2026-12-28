/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

/// The height of the land at a point in a cell, from the cell's four corners, in the game's integer arithmetic. Pure
/// maths, tested on its own (raffclar's land_heights names)
namespace openblack::land_heights
{

/// One height unit of the land's altitudes, in metres
inline constexpr float k_HeightUnit = 0.67f;
/// In a cell whose first corner is no higher than this, the corners at sea level count as height 0
inline constexpr int64_t k_SeaLevelClampAltitude = 4;
/// Land at or below this altitude is at sea level
inline constexpr int64_t k_SeaLevelAltitude = 3;

/// The heights of the four corners of a cell and how the cell is cut into two triangles
struct CellCorners
{
	/// The heights in units of the corners: x and z, x and z + 1, x + 1 and z, x + 1 and z + 1 (64 bits: with the 16
	/// altitude bits of BWLandEditor maps the products below overflow 32)
	int64_t u00 {0};
	int64_t u01 {0};
	int64_t u10 {0};
	int64_t u11 {0};
	/// True when the cell is cut from the corner x + 1 to the corner z + 1, not from corner to corner
	bool split {false};
};

/// The height of the land at a point in a cell. The fractions are the point's place in the cell, in 1/65536 of a cell
/// (the low words of its MapCoords). The point is in one of the cell's two triangles, the fourth corner extrapolated from
/// the other three so that the blend below is planar on that triangle. Next to the sea (the first corner at most 4)
/// heights of 3 or less count as 0 when `seaFlattening` (a global switch, on by default); `meshFlattening` sets every
/// such corner to 0 whatever the first corner, as the drawn mesh does
[[nodiscard]] inline float AltitudeInCell(uint32_t fractionX, uint32_t fractionZ, const CellCorners& corners,
                                          bool seaFlattening, bool meshFlattening = false)
{
	int64_t v00 = corners.u00;
	int64_t v01 = corners.u01;
	int64_t v10 = corners.u10;
	int64_t v11 = corners.u11;
	if ((seaFlattening && v00 <= k_SeaLevelClampAltitude) || meshFlattening)
	{
		const auto sea = [](int64_t v) { return v > k_SeaLevelAltitude ? v : int64_t {0}; };
		v00 = sea(v00);
		v01 = sea(v01);
		v10 = sea(v10);
		v11 = sea(v11);
	}
	int64_t c00 = v00;
	int64_t c01 = v01;
	int64_t c10 = v10;
	int64_t c11 = v11;
	if (corners.split)
	{
		if (fractionZ > 0xFFFFu - fractionX)
		{
			c00 = v10 + v01 - v11;
		}
		else
		{
			c11 = v10 + v01 - v00;
		}
	}
	else if (fractionX > fractionZ)
	{
		c01 = v00 + v11 - v10;
	}
	else
	{
		c10 = v00 + v11 - v01;
	}
	const int64_t fx = fractionX >> 8;
	const int64_t fz = fractionZ >> 8;
	const int64_t atX1 = (c11 - c10) * fz + (c10 << 8);
	const int64_t atX0 = (c01 - c00) * fz + (c00 << 8);
	const int64_t height = (((atX1 - atX0) * fx) >> 8) + atX0;
	return static_cast<float>(height) * k_HeightUnit * (1.0f / 256.0f);
}

} // namespace openblack::land_heights
