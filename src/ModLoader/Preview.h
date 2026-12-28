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
#include <vector>

namespace mod_loader
{

/// A picture as 8-bit red, green, blue and alpha, row by row from the top
struct Picture
{
	uint32_t width {0};
	uint32_t height {0};
	std::vector<uint8_t> rgba;
};

/// The largest side a mod's preview may have; a larger one is not shown
inline constexpr uint32_t k_MostPreviewSide = 4096;

/// A PNG file's picture; nothing when the bytes are not a PNG that decodes, or a side is larger than
/// k_MostPreviewSide
[[nodiscard]] std::optional<Picture> DecodePng(std::span<const uint8_t> bytes);

} // namespace mod_loader
