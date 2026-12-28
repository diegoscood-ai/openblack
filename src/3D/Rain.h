/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <functional>
#include <optional>
#include <span>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "3D/WaterRings.h"

/// The rain the game draws: one set of 128 streaks, each a line from under the ground up to the rain's height with a
/// dashed row of the atmosphere texture scrolling down it. The set is repeated over every land block near the camera
/// where it rains, as dense and as opaque as the rain over the block's middle.
namespace openblack::rain
{

inline constexpr size_t k_Streaks = 128;
/// The streaks' bottom, under the ground
inline constexpr float k_Bottom = -50.0f;
/// The row of the atmosphere texture the streaks are drawn with
inline constexpr float k_TextureRow = 0.50390625f;

/// Draws a number between two, as the game's random numbers for the rain
using Random = std::function<float(float, float)>;

/// One streak, about the middle of a block
struct Streak
{
	/// From 0 to 1 over its life: it fades in over the first twentieth and out over the last
	float phase {0.0f};
	float x {0.0f};
	float z {0.0f};
	/// Its top's offset from its bottom: the slant
	float dx {0.0f};
	float dz {0.0f};
	/// The texture's position along it, which scrolls from 0 to 1
	float scroll {0.0f};
	/// How fast the texture scrolls, in turns a second before the rain's fall speed
	float speed {0.0f};
};

/// A streak at a new place, in the order the game draws its numbers
[[nodiscard]] Streak Place(const Random& random);
/// Moves every streak on by some seconds: the texture scrolls, and a streak whose life ends starts again elsewhere
void Step(std::span<Streak> streaks, float seconds, float fallSpeed, const Random& random);

/// How high the streaks reach and how fast they fall: they follow the nearest storm's, or the calm air's
struct Fall
{
	float height {160.0f};
	float speed {1.0f};

	bool operator==(const Fall&) const = default;
};
/// A frame's step towards a storm's fall, or the calm air's without one, kept in bounds
[[nodiscard]] Fall Follow(Fall current, std::optional<Fall> storm);

/// A block's rain: how many streaks are drawn over it and their opacity, 0 to 255, at the bottom and at the top
struct Tile
{
	glm::vec2 centre {0.0f};
	int32_t streaks {0};
	int32_t alpha {0};
	int32_t alphaTop {0};
	/// The ground's height under its centre, which its streaks stand on
	float ground {0.0f};
	/// The block's rain strength, 0 to 255, before the fade with the distance: what its splashes are made from
	int32_t strength {0};

	bool operator==(const Tile&) const = default;
};

/// The four points a land block's rain is read at, 40 either side of its centre in x and in z; the block's rain is the
/// most of the four (its rain alone: the snow has its own tiles)
[[nodiscard]] std::array<glm::vec2, 4> SamplePoints(const glm::vec2& centre);

/// The strength of the rain over a block, 0 to 255: 88 for each 100 of its most rain in percent, in whole steps
[[nodiscard]] int32_t Strength(int32_t wettest);

/// A block's most rain or snow, in percent, of this or less is not queued to be drawn
inline constexpr int32_t k_LeastQueuedRain = 5;
/// Whether a block's rain is queued to be drawn this frame, from its most rain or snow in percent. A queued block counts
/// the rain as drawn, which moves the streaks on in the next update, however far it is and whatever it then shows
[[nodiscard]] constexpr bool Queued(int32_t wettest)
{
	return wettest > k_LeastQueuedRain;
}

/// Whether a frame takes the rain's tiles to draw (and so lets the streaks move on in the next update): a frame that
/// draws the world's things, not one inside the temple, where the world's weather is neither drawn nor stepped
[[nodiscard]] constexpr bool FrameTakesTiles(bool drawEntities, bool inTemple)
{
	return drawEntities && !inTemple;
}

/// Rain of this strength or less shows no streaks on a block
inline constexpr int32_t k_LeastStreakStrength = 5;
/// Whether a block's rain of this strength shows its streaks: the strength decides, not the block's most rain
[[nodiscard]] constexpr bool ShowsStreaks(int32_t strength)
{
	return strength > k_LeastStreakStrength;
}

/// Rain of this strength or less makes no splashes on a block
inline constexpr int32_t k_LeastSplashStrength = 44;
/// The level of the land's light, of the 256 from dark to bright, that colours the splashes
inline constexpr uint8_t k_SplashLight = 200;
/// The opacity, 0 to 255, of the splashes of rain of this strength; none for rain too light to splash
[[nodiscard]] std::optional<uint8_t> SplashAlpha(int32_t strength);
/// The land's height at a point of the world's x and z, the sea's flat
using HeightAt = std::function<float(glm::vec2)>;
/// A drop of the rain splashing: a small ring at a random point of the block about `centre`, on the land or on the sea
/// alike, one unit above the ground, growing to a half width of 0.5 to 0.8. Its colour `argb` is 0xAARRGGBB. The random
/// numbers come in the game's order: the z, then the x, then the size
[[nodiscard]] water_rings::Ring Splash(glm::vec2 centre, uint32_t argb, const Random& random, const HeightAt& heightAt);

/// How much of a tile's opacity a streak shows as it fades in and out over its life: in over its first twentieth, out
/// over its last
[[nodiscard]] float PhaseFade(float phase);
/// A streak's two ends, about its tile's centre on the ground
[[nodiscard]] std::array<glm::vec3, 2> Ends(const Streak& streak, float height);

} // namespace openblack::rain
