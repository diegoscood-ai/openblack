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

// lndtool plants: where a kind of the mods' nature grows on a land file (mod_nature::placement::PlaceOnGround, its
// habitat by mod_nature::habitat::HabitatAt), over a box placed block by block, written as tab-separated rows for
// measuring offline (tools/checks/veg/edge_metric.py points): x, z, the size factor, the pick, h, the variant and the
// turn. The kind is a JSON file:
//   {"kind": "grass", "density": 2.0, "variants": 1,
//    "grows_on": {"2": 1.0, "<sha1>": 0.5},            material index or key (the sha1 of its texels) -> growth
//    "altitude": {"min": 1.0, "max": null, "ease": 1.0},  metres above the drawn sea; null or absent for an open end
//    "slope": {"min": null, "max": 40.0, "ease": 5.0},   degrees
//    "shore": {"ramp": 1.0},
//    "patches": {"wavelength": 0.0, "coverage": 1.0, "softness": 0.2},
//    "softening": {"warps": [{"amplitude": 2.0, "wavelength": 8.0, "seed": 0}], "fringe_blur": 0.0,
//                  "fringe_noise_amplitude": 0.0, "fringe_noise_wavelength": 8.0, "fringe_noise_seed": 0},
//    "size": {"edge": 0.5, "full": 1.0}}
// Every key but grows_on may be left out for the habitat's defaults. Writes only to `out`
namespace openblack::lnd::plants_dump
{

struct Options
{
	std::filesystem::path land;
	std::filesystem::path kind;
	std::filesystem::path out;
	glm::vec2 min {0.0f};
	glm::vec2 max {0.0f};
};

/// The most candidates a dump walks
inline constexpr size_t k_MostCandidates = 50'000'000;

/// Writes the kept plants; false, with why in `error`, when the land or the kind cannot be read, the box is empty or
/// holds too many candidates, or the file cannot be written. `candidates` and `kept` are the counts
[[nodiscard]] bool Dump(const Options& options, std::string& error, size_t& candidates, size_t& kept);

} // namespace openblack::lnd::plants_dump
