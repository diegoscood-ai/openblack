/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "GrassField.h"

#include <cmath>

#include <algorithm>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace openblack::graphics::grass_field
{

float SpacingOf(float density)
{
	return 1.0f / std::sqrt(std::max(density, 1.0e-4f));
}

float FieldSpacingOf(float density)
{
	return SpacingOf(density * k_FieldPeak);
}

glm::ivec2 SquareOf(glm::vec2 point, float spacing)
{
	return {static_cast<int32_t>(std::floor(point.x / spacing)), static_cast<int32_t>(std::floor(point.y / spacing))};
}

BlockedRows BlockedRowsOf(int32_t across, float radius)
{
	BlockedRows field;
	if (across <= 0)
	{
		return field;
	}
	const auto gap = [](int32_t i) { return static_cast<float>(std::max({0, i - 1, -i - 1})); };
	const int32_t first = -across / 2;
	const int32_t end = first + across;
	for (int32_t bz = first; bz < end; bz += k_BlockSide)
	{
		for (int32_t bx = first; bx < end; bx += k_BlockSide)
		{
			Block block {.least = {bx, bz},
			             .most = {std::min(bx + k_BlockSide, end) - 1, std::min(bz + k_BlockSide, end) - 1},
			             .first = static_cast<uint32_t>(field.rows.size()),
			             .count = 0};
			for (int32_t z = block.least.y; z <= block.most.y; ++z)
			{
				for (int32_t x = block.least.x; x <= block.most.x; ++x)
				{
					if (std::hypot(gap(x), gap(z)) > radius)
					{
						continue;
					}
					field.rows.push_back({.a = {static_cast<float>(x), static_cast<float>(z), 0.0f, 0.0f}});
					++block.count;
				}
			}
			if (block.count > 0)
			{
				field.blocks.push_back(block);
			}
		}
	}
	return field;
}

std::vector<Run> SeenRuns(std::span<const Block> blocks, const glm::mat4& viewProj, glm::ivec2 cameraSquare, float spacing,
                          float lowest, float highest, float pad)
{
	// the planes a seen point is on the positive side of: left, right, bottom and top (clip x and y within w), and in
	// front of the eye (w)
	const glm::vec4 rowX(viewProj[0][0], viewProj[1][0], viewProj[2][0], viewProj[3][0]);
	const glm::vec4 rowY(viewProj[0][1], viewProj[1][1], viewProj[2][1], viewProj[3][1]);
	const glm::vec4 rowW(viewProj[0][3], viewProj[1][3], viewProj[2][3], viewProj[3][3]);
	const std::array<glm::vec4, 5> planes {rowW + rowX, rowW - rowX, rowW + rowY, rowW - rowY, rowW};
	std::vector<Run> runs;
	for (const auto& block : blocks)
	{
		const glm::vec3 least(static_cast<float>(cameraSquare.x + block.least.x) * spacing - pad, lowest - pad,
		                      static_cast<float>(cameraSquare.y + block.least.y) * spacing - pad);
		const glm::vec3 most(static_cast<float>(cameraSquare.x + block.most.x + 1) * spacing + pad, highest + pad,
		                     static_cast<float>(cameraSquare.y + block.most.y + 1) * spacing + pad);
		// outside a plane when even its corner farthest along the plane's normal is behind it
		const bool seen = std::ranges::none_of(planes, [&](const glm::vec4& plane) {
			const glm::vec3 corner(plane.x >= 0.0f ? most.x : least.x, plane.y >= 0.0f ? most.y : least.y,
			                       plane.z >= 0.0f ? most.z : least.z);
			return plane.x * corner.x + plane.y * corner.y + plane.z * corner.z + plane.w < 0.0f;
		});
		if (!seen)
		{
			continue;
		}
		if (!runs.empty() && runs.back().first + runs.back().count == block.first)
		{
			runs.back().count += block.count;
		}
		else
		{
			runs.push_back({.first = block.first, .count = block.count});
		}
	}
	return runs;
}

float RowsRadiusFor(float reach, float spacing)
{
	return spacing > 0.0f ? (reach + 2.0f * k_ClusterCell) / spacing : 0.0f;
}

int32_t AcrossFor(float reach, float spacing)
{
	if (!(reach > 0.0f) || !(spacing > 0.0f))
	{
		return 0;
	}
	return 2 * (static_cast<int32_t>(std::ceil(RowsRadiusFor(reach, spacing))) + 1);
}

std::vector<Row> RowsOf(int32_t across, float radius)
{
	std::vector<Row> rows;
	if (across <= 0)
	{
		return rows;
	}
	rows.reserve(static_cast<size_t>(across) * static_cast<size_t>(across));
	// the gap (in squares) between the square `i` from the camera's and the camera's own square, along one axis
	const auto gap = [](int32_t i) { return static_cast<float>(std::max({0, i - 1, -i - 1})); };
	const int32_t first = -across / 2;
	for (int32_t z = first; z < first + across; ++z)
	{
		for (int32_t x = first; x < first + across; ++x)
		{
			if (std::hypot(gap(x), gap(z)) > radius)
			{
				continue;
			}
			rows.push_back({.a = {static_cast<float>(x), static_cast<float>(z), 0.0f, 0.0f}});
		}
	}
	return rows;
}

glm::vec3 FieldHash(glm::vec3 p)
{
	const auto fract = [](glm::vec3 v) { return v - glm::floor(v); };
	p = fract(p * glm::vec3(0.1031f, 0.1030f, 0.0973f));
	p += glm::dot(p, glm::vec3(p.y, p.x, p.z) + 33.33f);
	return fract((glm::vec3(p.x, p.x, p.y) + glm::vec3(p.y, p.x, p.x)) * glm::vec3(p.z, p.y, p.x));
}

namespace
{
float SmoothStep(float x)
{
	const float t = std::clamp(x, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

glm::vec2 Turned(glm::vec2 xz, glm::vec2 turn)
{
	return {turn.x * xz.x + turn.y * xz.y, -turn.y * xz.x + turn.x * xz.y};
}

float PatchNoise(glm::vec2 xz, float size, float stream, glm::vec2 turn)
{
	const glm::vec2 at = Turned(xz, turn) / size;
	const glm::vec2 cell = glm::floor(at);
	const glm::vec2 f = at - cell;
	const glm::vec2 w = f * f * (3.0f - 2.0f * f);
	const float a = FieldHash({cell, stream}).x;
	const float b = FieldHash({cell + glm::vec2(1.0f, 0.0f), stream}).x;
	const float c = FieldHash({cell + glm::vec2(0.0f, 1.0f), stream}).x;
	const float d = FieldHash({cell + glm::vec2(1.0f, 1.0f), stream}).x;
	return glm::mix(glm::mix(a, b, w.x), glm::mix(c, d, w.x), w.y);
}
} // namespace

float PatchAt(glm::vec2 xz)
{
	return 0.15f * PatchNoise(xz, 1.7f, 7.0f, {0.9205048535f, 0.3907311285f}) +
	       0.45f * PatchNoise(xz, 6.1f, 8.0f, {0.7986355100f, 0.6018150232f}) +
	       0.4f * PatchNoise(xz, 23.3f, 9.0f, {0.4848096202f, 0.8746197071f});
}

float PictureDraw(float draw, float patch)
{
	const float contrast = SmoothStep(patch);
	return std::clamp(draw + k_PictureBias * (contrast - 0.5f), 0.0f, 0.9999f);
}

glm::vec2 ClusterPull(glm::vec2 xz, float pull)
{
	const glm::vec2 turn {0.8746197071f, 0.4848096202f};
	const glm::vec2 at = Turned(xz, turn) / k_ClusterCell;
	const glm::vec2 cell = glm::floor(at);
	glm::vec2 nearest = at;
	float best = 1.0e9f;
	for (int z = -1; z <= 1; ++z)
	{
		for (int x = -1; x <= 1; ++x)
		{
			const glm::vec2 other = cell + glm::vec2(static_cast<float>(x), static_cast<float>(z));
			const auto jitter = FieldHash({other, 11.0f});
			const glm::vec2 centre = other + glm::vec2(jitter.x, jitter.y);
			const glm::vec2 offset = centre - at;
			const float distance = glm::dot(offset, offset);
			if (distance < best)
			{
				best = distance;
				nearest = centre;
			}
		}
	}
	const glm::vec2 moved = glm::mix(at, nearest, pull) * k_ClusterCell;
	return {turn.x * moved.x - turn.y * moved.y, turn.y * moved.x + turn.x * moved.y};
}

float KeptShare(float patch, float clumping)
{
	const float contrast = SmoothStep(patch);
	return (1.0f + clumping * (2.0f * contrast - 1.0f)) / k_FieldPeak;
}

float PatchSize(float patch, float leastSize, float scale)
{
	const float contrast = SmoothStep(patch);
	return glm::mix(leastSize, 2.0f - leastSize, contrast) * scale;
}

float PatchSizeScale(float clumping, float leastSize)
{
	constexpr int32_t k_Side = 400;
	constexpr float k_Step = 1.37f;
	double kept = 0.0;
	double squared = 0.0;
	for (int32_t z = 0; z < k_Side; ++z)
	{
		for (int32_t x = 0; x < k_Side; ++x)
		{
			const float patch = PatchAt({(static_cast<float>(x) + 0.31f) * k_Step, (static_cast<float>(z) + 0.57f) * k_Step});
			const double share = KeptShare(patch, clumping);
			const double size = PatchSize(patch, leastSize, 1.0f);
			kept += share;
			squared += share * size * size;
		}
	}
	return squared > 0.0 ? static_cast<float>(1.0 / std::sqrt(squared / kept)) : 1.0f;
}

Tuft TuftOf(glm::ivec2 square, const Population& population)
{
	const glm::vec2 at(static_cast<float>(square.x), static_cast<float>(square.y));
	const auto first = FieldHash({at, 1.0f});
	const auto second = FieldHash({at, 2.0f});
	const auto third = FieldHash({at, 3.0f});
	const auto pictures = static_cast<float>(population.pictures);
	const glm::vec2 own = (at + glm::vec2(first.x, first.y)) * population.spacing;
	const float patch = PatchAt(own);
	const float pull = population.pull * FieldHash({at, 4.0f}).x;
	return {
	    .place = ClusterPull(own, pull),
	    .turn = first.z * 6.28318530718f,
	    .height = glm::mix(population.leastHeight, population.mostHeight, 0.5f * (second.x + third.y)) *
	              PatchSize(patch, population.leastPatchSize, population.patchSizeScale),
	    .lean = glm::mix(population.leastLean, population.mostLean, second.y),
	    .picture = static_cast<uint32_t>(
	        std::min(std::floor(PictureDraw(second.z, patch) * pictures), std::max(pictures - 1.0f, 0.0f))),
	    .pick = third.x,
	    .patch = patch,
	    .kept = third.z < KeptShare(patch, population.clumping),
	};
}

Corners CardCorners()
{
	Corners corners {};
	for (size_t card = 0; card < k_Cards; ++card)
	{
		constexpr std::array<std::array<float, 2>, 4> k_Quad = {{{-0.5f, 0.0f}, {0.5f, 0.0f}, {-0.5f, 1.0f}, {0.5f, 1.0f}}};
		for (size_t c = 0; c < k_Quad.size(); ++c)
		{
			const size_t at = (card * 4 + c) * 3;
			corners.at(at) = k_Quad.at(c)[0];
			corners.at(at + 1) = k_Quad.at(c)[1];
			corners.at(at + 2) = static_cast<float>(card);
		}
	}
	return corners;
}

Triangles CardTriangles()
{
	Triangles triangles {};
	for (size_t card = 0; card < k_Cards; ++card)
	{
		const auto first = static_cast<uint16_t>(card * 4);
		const std::array<uint16_t, 6> quad = {first,
		                                      static_cast<uint16_t>(first + 1),
		                                      static_cast<uint16_t>(first + 2),
		                                      static_cast<uint16_t>(first + 2),
		                                      static_cast<uint16_t>(first + 1),
		                                      static_cast<uint16_t>(first + 3)};
		std::ranges::copy(quad, triangles.begin() + static_cast<std::ptrdiff_t>(card * 6));
	}
	return triangles;
}

} // namespace openblack::graphics::grass_field
