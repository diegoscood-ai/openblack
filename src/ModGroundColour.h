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

#include <span>

/// A land texture's fertility by its colour (docs/wiki/sdk/grass.md#placement): the share of its texels that are green
/// growth, pale (snow, ice, chalk), grey (bare stone), sandy (bright warm sand and dry earth) and brown (the rest:
/// darker earth, mud, moss over rock), the texture first averaged in blocks of a 64th of its side. A green texel is
/// fertile, a brown one half so, the others not. Pure: the texels in, the shares out
namespace openblack::mod_ground_colour
{

/// The side the texture is averaged down to before its texels are counted
inline constexpr uint32_t k_CountedSide = 64;
/// Hue bounds (degrees) and the saturation and value thresholds of the classes
inline constexpr float k_GreenHueLeast = 50.0f;
inline constexpr float k_GreenHueMost = 170.0f;
inline constexpr float k_GreenSaturationLeast = 0.25f;
inline constexpr float k_GreenValueLeast = 0.15f;
inline constexpr float k_GreySaturationBelow = 0.25f;
inline constexpr float k_PaleValueLeast = 0.55f;
inline constexpr float k_SandyHueLeast = 15.0f;
inline constexpr float k_SandyHueMost = 55.0f;
inline constexpr float k_SandyValueLeast = 0.55f;
/// How fertile a brown texel counts (a green one counts 1)
inline constexpr float k_BrownFertility = 0.5f;

struct ColourShares
{
	float green {0.0f};
	float pale {0.0f};
	float grey {0.0f};
	float sandy {0.0f};
	float brown {0.0f};
};

/// The class of one colour (0 to 1 each channel), by hue, saturation and value
enum class ColourClass : uint8_t
{
	Green,
	Pale,
	Grey,
	Sandy,
	Brown,
};
[[nodiscard]] ColourClass ClassOf(float red, float green, float blue);

/// The shares of a `width` by `height` RGBA8 texture's texels (each block of width / k_CountedSide a side averaged
/// first); all brown for an empty or malformed one
[[nodiscard]] ColourShares SharesOf(std::span<const uint8_t> rgba, uint32_t width, uint32_t height);

/// The fertility of those shares: green + k_BrownFertility x brown
[[nodiscard]] float FertilityOf(const ColourShares& shares);

} // namespace openblack::mod_ground_colour
