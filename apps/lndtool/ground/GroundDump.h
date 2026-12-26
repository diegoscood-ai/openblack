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

#include <filesystem>
#include <string>

#include <glm/vec2.hpp>

// lndtool ground: the ground of a land file as the mods' nature reads it (mod_nature::ground::SampleAt), sampled on a
// grid over a box of the land and written as tab-separated rows for measuring offline: x, z, on land, the three
// materials and their weights, what was left out, the clear share, the height above the sea, the slope in degrees and
// the shore. The header lines (#) name the land and each material's key (the sha1 of its texels, as the mods' ground
// words name the textures). Writes only to `out`
namespace openblack::lnd::ground_dump
{

struct Box
{
	glm::vec2 min {0.0f};
	glm::vec2 max {0.0f};
	float step {1.0f};
	/// the warp of the material read (mod_nature::ground::Warp::amplitude), metres
	float warp {0.0f};
};

/// The most samples a dump writes
inline constexpr size_t k_MostSamples = 20'000'000;

/// Writes the samples; false, with why in `error`, when the land cannot be read, the box is empty or too large, or the
/// file cannot be written. `rows` is how many samples were written
[[nodiscard]] bool Dump(const std::filesystem::path& land, const std::filesystem::path& out, const Box& box, std::string& error,
                        size_t& rows);

} // namespace openblack::lnd::ground_dump
