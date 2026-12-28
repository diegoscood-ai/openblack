/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

/// (openblack's mods) The distance the mods' grass is drawn to (docs/wiki/sdk/grass.md#distance): from the camera along
/// the ground, all drawn up to the last fifth of the player's draw distance, then fewer, smoothly, none past it. Each
/// thing keeps its own stable pick (0 to 1), so a thing comes and goes at the same place every time and grows in or
/// shrinks away over a short span of the share, never popping. Pure functions, the same as the shaders'
/// nature_distance.sh
namespace openblack::graphics::nature_distance
{

/// The share of the draw distance from which things thin out: the last fifth
inline constexpr float k_FullShare = 0.8f;
/// The span of the share over which a thing grows in from nothing to its full size once the share passes its pick
inline constexpr float k_GrowBand = 0.08f;

/// The share of things drawn `along` metres from the camera along the ground, for a draw distance: 1 up to k_FullShare
/// of it, down smoothly to 0 at it, 0 past it (vs_grass.sc's)
[[nodiscard]] float Share(float along, float drawDistance) noexcept;

/// A thing's size factor for a share: 0 (not drawn) while the share is at or below its pick, rising smoothly to 1 across
/// k_GrowBand of the share above it
[[nodiscard]] float DrawnScale(float pick, float share) noexcept;

} // namespace openblack::graphics::nature_distance
