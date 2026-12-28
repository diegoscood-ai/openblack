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

#include <span>
#include <vector>

#include <glm/vec3.hpp>

/// The mods' grass's pictures as the import measures them (docs/wiki/sdk/grass.md#pictures-by-patch): each one's drawn
/// texels, so the field's picture draw can lean to the fullest in the patches and the sparsest in the gaps. Pure
namespace openblack::graphics::grass_pictures
{


/// A picture's drawn texels: their mean colour (0 to 1 a channel) and their area as a share of a card's height squared
/// (the picture's width over its height times the share of its texels drawn)
struct Drawn
{
	glm::vec3 colour {0.0f};
	float area {0.0f};

	bool operator==(const Drawn&) const = default;
};

/// One picture's drawn texels: those at or over the cut-out (`rgba` its width x height texels, 4 bytes each)
[[nodiscard]] Drawn DrawnOf(std::span<const uint8_t> rgba, uint32_t width, uint32_t height);
/// The pictures' order from the sparsest to the fullest by their drawn area, equal ones in their own order: the grass
/// pass's picture draw leans to the fullest in the patches and to the sparsest in the gaps (grass_field::PictureDraw)
[[nodiscard]] std::vector<size_t> FullnessOrder(std::span<const Drawn> pictures);

} // namespace openblack::graphics::grass_pictures
