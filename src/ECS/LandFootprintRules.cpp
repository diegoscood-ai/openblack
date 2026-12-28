/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LandFootprintRules.h"

#include <algorithm>
#include <functional>

#include "3D/BlockTextureQueue.h"
#include "3D/MapCoords.h"

namespace openblack::ecs::land_footprints
{

std::array<float, 12> GroundPrintPlacement(const glm::vec3& position)
{
	// the world's right, up and forward axes, then the place
	std::array<float, 12> placement {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};
	placement[9] = map_coords::Quantise(position.x);
	placement[10] = position.y;
	placement[11] = map_coords::Quantise(position.z);
	return placement;
}

bool IsNewGroundPrint(std::span<const GroundPrintThing> prints, entt::id_type mesh, const std::array<float, 12>& placement)
{
	return std::ranges::none_of(prints, [&](const GroundPrintThing& print) {
		return print.printed && print.mesh == mesh && print.placement == placement;
	});
}

std::vector<size_t> GroundPrintOrder(std::span<const GroundPrintThing> prints)
{
	std::vector<size_t> order;
	for (size_t i = 0; i < prints.size(); ++i)
	{
		if (prints[i].printed)
		{
			order.push_back(i);
		}
	}
	// each new print goes in front of the ones before it
	std::ranges::stable_sort(order, std::greater {}, [&prints](size_t index) { return prints[index].made; });
	return order;
}

std::vector<glm::vec2> PictureRuns(int32_t width, int32_t height, std::span<const uint16_t> texels,
                                   std::span<const glm::vec2, 3> corners, std::span<const glm::vec2, 3> uv,
                                   const std::function<bool(uint8_t)>& kept)
{
	std::vector<glm::vec2> triangles;
	if (width <= 0 || height <= 0 || texels.size() < static_cast<size_t>(width) * static_cast<size_t>(height))
	{
		return triangles;
	}
	// the mapping from the picture's texels to the footprint's place: corner = c0 + M (texel - t0)
	const glm::vec2 du = uv[1] - uv[0];
	const glm::vec2 dv = uv[2] - uv[0];
	const float determinant = (du.x * dv.y) - (dv.x * du.y);
	if (determinant == 0.0f)
	{
		return triangles;
	}
	const glm::vec2 dc1 = corners[1] - corners[0];
	const glm::vec2 dc2 = corners[2] - corners[0];
	const auto place = [&](glm::vec2 texel) {
		const glm::vec2 d = texel - uv[0];
		// d = a du + b dv, then the corner c0 + a dc1 + b dc2
		const float a = ((d.x * dv.y) - (dv.x * d.y)) / determinant;
		const float b = ((du.x * d.y) - (d.x * du.y)) / determinant;
		return corners[0] + (dc1 * a) + (dc2 * b);
	};
	for (int32_t y = 0; y < height; ++y)
	{
		int32_t x = 0;
		while (x < width)
		{
			const auto alphaAt = [&](int32_t at) {
				return static_cast<uint8_t>(
				    texels[(static_cast<size_t>(y) * static_cast<size_t>(width)) + static_cast<size_t>(at)] >> 12U);
			};
			if (!kept(alphaAt(x)))
			{
				++x;
				continue;
			}
			const int32_t first = x;
			while (x < width && kept(alphaAt(x)))
			{
				++x;
			}
			const auto a = place({static_cast<float>(first), static_cast<float>(y)});
			const auto b = place({static_cast<float>(x), static_cast<float>(y)});
			const auto cc = place({static_cast<float>(x), static_cast<float>(y + 1)});
			const auto d = place({static_cast<float>(first), static_cast<float>(y + 1)});
			triangles.insert(triangles.end(), {a, b, cc, a, cc, d});
		}
	}
	return triangles;
}

glm::vec2 GroundPrintPoint(glm::vec2 corner, const std::array<float, 12>& placement)
{
	// the corner on the ground (x, 0, z) through the placement
	return {((corner.x * placement[0]) + (corner.y * placement[6])) + placement[9],
	        ((corner.x * placement[2]) + (corner.y * placement[8])) + placement[11]};
}

glm::vec4 GroundPrintBox(std::span<const glm::vec2> corners, const std::array<float, 12>& placement)
{
	if (corners.empty())
	{
		return glm::vec4(0.0f);
	}
	const auto at = [&placement](const glm::vec2& corner) { return GroundPrintPoint(corner, placement); };
	const auto first = at(corners.front());
	glm::vec4 box {first.x, first.y, first.x, first.y};
	for (const auto& corner : corners.subspan(1))
	{
		const auto point = at(corner);
		box.x = std::min(box.x, point.x);
		box.y = std::min(box.y, point.y);
		box.z = std::max(box.z, point.x);
		box.w = std::max(box.w, point.y);
	}
	return box;
}

std::array<glm::ivec2, 2> GroundPrintBlocks(const glm::vec4& box)
{
	const auto place = [](float metres) { return static_cast<int32_t>(metres * block_texture::k_BlocksPerMetre); };
	return {glm::ivec2(place(box.x), place(box.y)), glm::ivec2(place(box.z), place(box.w))};
}

} // namespace openblack::ecs::land_footprints
