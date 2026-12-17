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
#include <span>
#include <string>

// SHA-1 of a run of bytes, as the user's own tools give it (sha1sum): the key a land texture is known by, whatever land
// carries it (land_textures). Pure; tested against the standard's vectors
namespace openblack::sha1
{

using Digest = std::array<uint8_t, 20>;

[[nodiscard]] Digest Of(std::span<const uint8_t> bytes);
/// The digest as 40 lower case hexadecimal digits
[[nodiscard]] std::string HexOf(const Digest& digest);

} // namespace openblack::sha1
