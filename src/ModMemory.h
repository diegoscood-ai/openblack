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

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Debug/MemoryStats.h"

// The memory the game and its mods use, for the debug Mods window, the debug bar's Mods menu and a log line in debug
// mode (docs/wiki/sdk/mods.md#the-mods-debug-window): the process's RAM, bgfx's textures, targets and buffers, and what
// each mod holds. Reads only. The rows are pure
namespace openblack::mod_memory
{

/// What a mod holds: its bytes, when it says, and what they are
struct ModUse
{
	std::string id;
	std::optional<uint64_t> bytes;
	std::string what;
};

/// The plants' shared buffers' bytes: their chunks made, each of `chunkRows` row sets of `rowBytes`
[[nodiscard]] constexpr uint64_t PlantBufferBytes(uint32_t chunks, uint32_t chunkRows, uint32_t rowBytes)
{
	return static_cast<uint64_t>(chunks) * chunkRows * rowBytes;
}

/// The most of each figure of two samples
[[nodiscard]] memory_stats::Sample PeakOf(const memory_stats::Sample& a, const memory_stats::Sample& b);

/// The rows, each short enough for the debug window: the process's RAM, the VRAM of textures and targets, the GPU's
/// total where the backend says (else n/a), the static and the dynamic buffers made against their limits, then each
/// mod's, "-" for one that says nothing (the debug font has no long dash); with their peaks since the land loaded
[[nodiscard]] std::vector<std::string> Rows(const memory_stats::Sample& now, const memory_stats::Sample& peak,
                                            std::span<const ModUse> mods);
/// The rows as one log line, joined by "; "
[[nodiscard]] std::string LogLine(std::string_view when, std::span<const std::string> rows);

/// The figures kept between frames: the last sample and the peak since the land loaded, refreshed once a second, and
/// the frames since the land loaded, for the log line at k_LogFrame
inline constexpr uint64_t k_LogFrame = 600;
struct Tracker
{
	memory_stats::Sample last;
	memory_stats::Sample peak;
	std::vector<ModUse> mods;
	double lastSeconds {-1.0};
	uint64_t framesSinceLand {0};

	/// A new land: the peak and the frames counted again
	void LandLoaded()
	{
		peak = last;
		framesSinceLand = 0;
	}
	/// Whether a sample is due at `seconds` (once a second)
	[[nodiscard]] bool Due(double seconds) const { return lastSeconds < 0.0 || seconds - lastSeconds >= 1.0; }
	void Sampled(const memory_stats::Sample& sample, std::vector<ModUse> uses, double seconds)
	{
		last = sample;
		peak = PeakOf(peak, sample);
		mods = std::move(uses);
		lastSeconds = seconds;
	}
};

} // namespace openblack::mod_memory
