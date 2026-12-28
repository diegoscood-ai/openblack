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

#include <span>
#include <vector>

/// The mods' pictures laid out in texture arrays, pure: each picture a layer, unscaled, standing on its layer's bottom
/// edge, its mips keeping its cut-out's coverage (the grass's pictures, mod_grass)
namespace openblack::graphics::plant_layers
{

/// A picture's size, in texels
struct Size
{
	uint16_t width {0};
	uint16_t height {0};
};

/// One texture array: its layers' size and how many layers it has
struct Class
{
	uint16_t width {0};
	uint16_t height {0};
	uint16_t layers {0};

	bool operator==(const Class&) const = default;
};

/// Where a picture went: its array and layer, the v of its top row in its layer (its bottom row at v 1), the u of its
/// right edge (its left at u 0), and its width over its height as it is (unscaled)
struct Placed
{
	uint8_t array {0};
	uint16_t layer {0};
	float topV {0.0f};
	float uRight {1.0f};
	float aspect {1.0f};
};

struct Layout
{
	std::vector<Class> arrays;
	std::vector<Placed> placed;
};

/// The arrays for the pictures, in their order: a picture goes in the class of the power of two at or above its width,
/// the classes by width from the narrowest; a class's height is its tallest picture's rounded up to a multiple of 4,
/// and its pictures its layers in their order, a class of more than `maxLayers` pictures (the GPU's most layers an
/// array) split into arrays of that many. A picture of no size takes a texel
[[nodiscard]] Layout LayoutOf(std::span<const Size> pictures, uint16_t maxLayers);

/// A picture's layer: `cls.width` x `cls.height` RGBA8 texels, the picture copied unscaled at the left of its bottom edge
/// (cut where it is larger than the layer); every texel of no alpha, the padding's too, keeps alpha 0 and takes the
/// picture's average colour of its seen texels weighted by their alpha, so its mip levels get no dark fringe
void Pack(const uint8_t* rgba, Size size, const Class& cls, std::vector<uint8_t>& layer);

/// The share of a picture's texels the plants' cut-out keeps (alpha at or above `cutout`, 0 to 1)
[[nodiscard]] float CoverageOf(std::span<const uint8_t> rgba, float cutout);
/// A layer's chain of mip levels (graphics::mod_texture_mips::Chain), each later level keeping level 0's share of texels
/// at or past the cut-out to a texel, or all its seen texels when it has fewer (coverage-preserving mipmaps, Castano's
/// scale refined by rank): its texels ranked by alpha, ties by an ordered pattern, the share kept, their alphas scaled so
/// the last kept is on the cut-out; so a plant keeps its body far off rather than thinning or thickening as its alpha
/// blurs. Level 0 and every colour as they are
[[nodiscard]] std::vector<std::vector<uint8_t>> CoverageChain(std::span<const uint8_t> rgba, uint16_t width, uint16_t height,
                                                              float cutout);
/// The cut-out the grass's shader keeps a texel at (fs_grass.sc)
inline constexpr float k_Cutout = 0.5f;

} // namespace openblack::graphics::plant_layers
