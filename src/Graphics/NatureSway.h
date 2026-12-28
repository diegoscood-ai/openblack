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
#include <optional>

#include <bgfx/bgfx.h>
#include <glm/vec2.hpp>

/// The mods' nature's sway (docs/wiki/sdk/grass.md#sway-and-the-hand): the game's wind as the grass sways with it and
/// the hand's trail it bends by, eased on the game's frame steps, and the cut-out sprites' draw state; the CPU side of
/// nature_sway.sh. Drawing only, never saved or hashed. Pure
namespace openblack::graphics::nature_sway
{

/// The sprites' draw state: cut out and written in depth, tested as the land and every opaque thing are, with the
/// renderer's inverted depth (nearer is greater), so the land in front hides them and they hide what is behind
inline constexpr uint64_t k_SpriteState =
    BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_GREATER | BGFX_STATE_MSAA;

/// The player's hand as it bends the plants: its point over the ground, how high above it, its speed along the
/// ground (units a second), and the grass mod's settings, the radius (units) and the strength (1 the full)
struct HandPush
{
	glm::vec2 point {0.0f};
	float above {0.0f};
	glm::vec2 velocity {0.0f};
	float radius {3.0f};
	float strength {1.0f};
};

/// The hand bends no plant from higher than this above the ground, and pushes them along fully from this speed
inline constexpr float k_HandBendHeight = 4.0f;
inline constexpr float k_HandFullSpeed = 10.0f;
/// The most a plant's top moves, for its height
inline constexpr float k_MostBend = 0.6f;

/// Where the hand bends a plant's top, from its foot and its height: away from the hand's point and along its movement,
/// the more the nearer the plant and the lower the hand, nothing beyond the radius; at most k_MostBend of its height
[[nodiscard]] glm::vec2 HandBend(glm::vec2 foot, float height, const HandPush& push);

/// The seconds a drawn frame moves the plants' wind, bends and fades on: the game's own frame step (its whole
/// milliseconds, 0 while paused), at most a quarter of a second; never the real clock, so the same frames always draw
/// the same plants
inline constexpr float k_LongestPlantStep = 0.25f;
[[nodiscard]] constexpr float StepSeconds(uint32_t frameGameMs)
{
	const float seconds = static_cast<float>(frameGameMs) * 0.001f;
	return seconds < k_LongestPlantStep ? seconds : k_LongestPlantStep;
}

/// The hand's trail the plants bend by on the GPU (nature_sway.sh's TrailBend): its last k_HandTrail samples, the newest
/// the hand now, the others kept k_HandTrailSpacing seconds apart; each its point over the ground, how high above it,
/// its speed along the ground and its weight, exp(-k_BendReturnRate x its age), so a plant the hand pushed springs back
/// at 4 a second, and is pushed at once
inline constexpr size_t k_HandTrail = 8;
inline constexpr float k_HandTrailSpacing = 0.15f;
inline constexpr float k_BendReturnRate = 4.0f;
struct HandSample
{
	glm::vec2 point {0.0f};
	float above {k_HandBendHeight};
	glm::vec2 velocity {0.0f};
	float age {0.0f};
};
struct HandTrail
{
	std::array<HandSample, k_HandTrail> samples {};
	size_t count {0};
	/// the seconds since the newest kept sample
	float sinceKept {0.0f};
};
/// The trail a frame of `seconds` later: every sample older by them; the hand now, when there is one, the newest, and
/// kept among the others once k_HandTrailSpacing has passed (the oldest let go)
[[nodiscard]] HandTrail NextHandTrail(HandTrail trail, std::optional<HandSample> now, float seconds);
/// A sample's weight: exp(-k_BendReturnRate x its age)
[[nodiscard]] float TrailWeight(float age);
/// Where the trail bends a plant's top, from its foot and height: the longest of its samples' HandBend, each times its
/// weight; the radius and strength the grass mod's
[[nodiscard]] glm::vec2 TrailBend(glm::vec2 foot, float height, const HandTrail& trail, float radius, float strength);

/// The game's wind as the plants sway with it (weather::PeekWindAt at the camera, eased): its velocity along the ground
/// (metres a second, x and z) and where its gusts are, a share of a gust's length (0 to 1) moving downwind at its speed
struct Wind
{
	glm::vec2 velocity {0.0f};
	float phase {0.0f};
};
/// A plant's top leans downwind by this share of its height for each metre a second, at most k_MostWindLean; a gust
/// (k_WindGustLength apart along the wind, moving at the wind's speed, at least k_LeastGustSpeed) adds the last
/// k_WindGust of it, the lulls between taking it back
inline constexpr float k_WindLeanPerSpeed = 0.03f;
inline constexpr float k_MostWindLean = 0.35f;
inline constexpr float k_WindGust = 0.4f;
inline constexpr float k_WindGustLength = 12.0f;
inline constexpr float k_LeastGustSpeed = 2.0f;
/// The wind eases towards the game's over about this long (seconds), so a step between the atmosphere's cells is not
/// seen
inline constexpr float k_WindEase = 2.0f;
/// Where a plant's top moves in the wind, from its foot along the ground and its height (nature_sway.sh's WindSway the
/// same); `strength` the grass mod's setting (1 the full)
[[nodiscard]] glm::vec2 WindSway(glm::vec2 foot, float height, const Wind& wind, float strength);
/// The wind a frame of `seconds` later, towards the game's `velocity`: eased, its gusts moved on
[[nodiscard]] Wind NextWind(const Wind& wind, glm::vec2 velocity, float seconds);

} // namespace openblack::graphics::nature_sway
