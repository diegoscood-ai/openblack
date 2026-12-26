/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GrassPictures.h"

#include <algorithm>
#include <numeric>

#include "PlantLayout.h"

namespace openblack::graphics::grass_pictures
{

Drawn DrawnOf(std::span<const uint8_t> rgba, uint32_t width, uint32_t height)
{
	const auto texels = static_cast<size_t>(width) * height;
	if (texels == 0 || rgba.size() < texels * 4)
	{
		return {};
	}
	glm::dvec3 sum {0.0};
	size_t drawn = 0;
	for (size_t i = 0; i < texels; ++i)
	{
		if (static_cast<float>(rgba[i * 4 + 3]) / 255.0f >= plant_layers::k_Cutout)
		{
			sum += glm::dvec3(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
			++drawn;
		}
	}
	if (drawn == 0)
	{
		return {};
	}
	const auto share = static_cast<double>(drawn) / static_cast<double>(texels);
	return {.colour = glm::vec3(sum / (static_cast<double>(drawn) * 255.0)),
	        .area = static_cast<float>(share * static_cast<double>(width) / static_cast<double>(height))};
}

std::vector<size_t> FullnessOrder(std::span<const Drawn> pictures)
{
	std::vector<size_t> order(pictures.size());
	std::iota(order.begin(), order.end(), size_t {0});
	std::ranges::stable_sort(order, {}, [&pictures](size_t i) { return pictures[i].area; });
	return order;
}

} // namespace openblack::graphics::grass_pictures
