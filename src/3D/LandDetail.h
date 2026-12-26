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
#include <expected>
#include <span>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <glm/vec3.hpp>

/// A retexture mod's ground at its own size (docs/wiki/sdk/land-textures.md#detail): the land keeps its block texture,
/// and near the camera each texel's colour is carried over to the mod's pictures of the materials the block texture
/// mixed there. The colour is the block texture's times the mod's pictures over the land's own 256 by 256 pictures,
/// each material by its share, so the bump, the shadows, the footprints and the figures stay where the block texture
/// has them. The shader (the Serapeum Library's fs_terrain_detail) works the shares out per fragment from the small tables made
/// here; these functions are its twin, for the tests. Used only with the retexture role on. No render dependencies.
namespace openblack::land_detail
{
/// The least a material's own colour is divided by (one 5-bit step), so that a black texel neither blows up nor gives
/// a number that is not one
constexpr float k_RatioFloor = 1.0f / 32.0f;
/// The sides a mod's picture of a material may have: a power of two from 64 to 4096, square
constexpr uint32_t k_LeastSide = 64;
constexpr uint32_t k_MostSide = 4096;

/// A material's share of a texel: its index among the land's materials and its weight out of k_WholeWeight
struct Share
{
	uint32_t material {0};
	uint32_t weight {0};
	bool operator==(const Share&) const = default;
};
/// A whole texel's weight: the cone weights' 255 times the coefficients' 256
constexpr uint32_t k_WholeWeight = 255u * 256u;

/// The shares of the materials the block texture mixes at a texel, largest first (the lower index first among equals),
/// at most eight: each corner country (its cone weight at the texel's place in its cell) gives the two materials
/// of its level min((h >> 8) + noise, 255), the first the coefficient out of 256 and the second the rest, as
/// block_texture::CountryTexel; none below altitude 1 (h < 0x100), where the texel is clear. `i`, `j` are the texel's
/// place in its cell along x and z (0 to 15); `altitudes` and `countries` its four corners as coast::ConeWeights orders
/// them
[[nodiscard]] std::vector<Share> TexelShares(std::span<const lnd::LNDCountry> countries,
                                             const std::array<uint16_t, 4>& altitudes,
                                             const std::array<uint8_t, 4>& cornerCountries, uint8_t noise, int i, int j);

/// One material's part of a texel's detail: its share (0 to 1) and its colours there, the mod's picture's and the
/// land's own
struct Sample
{
	float weight {0.0f};
	glm::vec3 high {0.0f};
	glm::vec3 low {0.0f};
};

/// A texel's colour with the mod's pictures: the block texture's colour with the pictures' difference from the land's
/// own added, block + (sum(w high) - sum(w low)) k, k the block's brightness over the land's own (the channels' sum,
/// that of the land's own no less than 3 k_RatioFloor), clamped to 0 to 1; the block's own colour with no samples. A
/// texel the block texture painted with the material as it is (high = low) keeps the block's colour; one it lit or
/// shaded (block = s low) takes s high; one painted over (a footprint, a shadow, a figure) keeps its own colour with the
/// picture's detail on it. (Until 2026-12-19 the block was multiplied by high / low channel by channel, which turned a
/// footprint over a ground with little of one channel blue or violet: that channel's ratio up to 32)
[[nodiscard]] glm::vec3 DetailColour(const glm::vec3& block, std::span<const Sample> samples);

/// The side a mod's picture of a material is drawn at: its own, halved down to `cap` (a power of two, 0 for none); why
/// it is refused when it is not square, not a power of two, or smaller than k_LeastSide or larger than k_MostSide
[[nodiscard]] std::expected<uint32_t, std::string> SideOf(uint32_t width, uint32_t height, uint32_t cap);

/// The countries' table the shader reads: country c's level l at texel [c * 256 + l], RGBA8 of its first material, its
/// second, and its coefficient (0 to 256) in the low and high bytes
[[nodiscard]] std::vector<uint8_t> CountryTable(std::span<const lnd::LNDCountry> countries);

/// The cone weights the shader reads: a row of 256 RGBA8, texel i * 16 + j the four corners' weights of the cell's
/// texel i, j (coast::GetConeWeights)
[[nodiscard]] std::vector<uint8_t> ConeTable();

/// A cell's corner as the shader reads it: RGBA8 of its altitude's low and high bytes, its country, and 255 for a cell
/// of open sea (no texels), else 0
[[nodiscard]] std::array<uint8_t, 4> CellTexel(const lnd::LNDCell& cell, uint8_t altitudeBits);

/// A picture of `width` by `height` RGBA8 scaled to `side` by `side`, each texel the bilinear mix of the four nearest,
/// texel centres aligned and the edges clamped
[[nodiscard]] std::vector<uint8_t> LinearResize(std::span<const uint8_t> rgba, uint32_t width, uint32_t height, uint32_t side);
} // namespace openblack::land_detail
