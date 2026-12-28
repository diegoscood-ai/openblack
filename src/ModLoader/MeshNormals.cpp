/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MeshNormals.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <vector>

namespace mod_loader
{
namespace
{
using Vector = std::array<float, 3>;

[[nodiscard]] Vector Minus(const Vector& a, const Vector& b)
{
	return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

[[nodiscard]] Vector Cross(const Vector& a, const Vector& b)
{
	return {(a[1] * b[2]) - (a[2] * b[1]), (a[2] * b[0]) - (a[0] * b[2]), (a[0] * b[1]) - (a[1] * b[0])};
}

[[nodiscard]] float Dot(const Vector& a, const Vector& b)
{
	return (a[0] * b[0]) + (a[1] * b[1]) + (a[2] * b[2]);
}

/// The vector made one unit long; a zero vector stays zero
[[nodiscard]] Vector Unit(Vector value)
{
	const float length = std::sqrt(Dot(value, value));
	if (length > 0.0f)
	{
		for (auto& component : value)
		{
			component /= length;
		}
	}
	return value;
}

void Add(Vector& sum, const Vector& value)
{
	for (size_t axis = 0; axis < 3; ++axis)
	{
		sum.at(axis) += value.at(axis);
	}
}

using Cell = std::array<int64_t, 3>;

[[nodiscard]] Cell CellOf(const Vector& position, float size)
{
	return {static_cast<int64_t>(std::floor(position[0] / size)), static_cast<int64_t>(std::floor(position[1] / size)),
	        static_cast<int64_t>(std::floor(position[2] / size))};
}
} // namespace

void MakeSmoothNormals(std::span<ModSdkVertex> vertices, std::span<const uint16_t> indices)
{
	// each face's normal as long as twice its area, the same made one unit long, and the faces at each vertex
	const size_t faceCount = indices.size() / 3;
	std::vector<Vector> weighted(faceCount);
	std::vector<Vector> unit(faceCount);
	std::vector<std::vector<uint32_t>> facesAt(vertices.size());
	for (size_t face = 0; face < faceCount; ++face)
	{
		const auto corners = indices.subspan(face * 3, 3);
		if (std::ranges::any_of(corners, [&vertices](uint16_t index) { return index >= vertices.size(); }))
		{
			continue;
		}
		const auto& a = vertices[corners[0]].position;
		weighted[face] = Cross(Minus(vertices[corners[1]].position, a), Minus(vertices[corners[2]].position, a));
		unit[face] = Unit(weighted[face]);
		for (const auto index : corners)
		{
			auto& faces = facesAt[index];
			if (faces.empty() || faces.back() != face)
			{
				faces.push_back(static_cast<uint32_t>(face));
			}
		}
	}

	// vertices closer than a hundred-thousandth of the primitive's size are at one place
	Vector low {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
	Vector high {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
	             std::numeric_limits<float>::lowest()};
	for (const auto& vertex : vertices)
	{
		for (size_t axis = 0; axis < 3; ++axis)
		{
			low.at(axis) = std::min(low.at(axis), vertex.position.at(axis));
			high.at(axis) = std::max(high.at(axis), vertex.position.at(axis));
		}
	}
	const float extent = vertices.empty() ? 0.0f : std::sqrt(Dot(Minus(high, low), Minus(high, low)));
	const float near = std::max(extent * 1.0e-5f, 1.0e-6f);
	std::map<Cell, std::vector<uint32_t>> cells;
	for (size_t v = 0; v < vertices.size(); ++v)
	{
		cells[CellOf(vertices[v].position, near)].push_back(static_cast<uint32_t>(v));
	}

	std::vector<Vector> normals(vertices.size());
	std::vector<uint32_t> faces;
	for (size_t v = 0; v < vertices.size(); ++v)
	{
		const auto& position = vertices[v].position;
		Vector own {};
		for (const auto face : facesAt[v])
		{
			Add(own, weighted[face]);
		}
		const auto ownDirection = Unit(own);

		faces.clear();
		const auto cell = CellOf(position, near);
		for (int64_t x = -1; x <= 1; ++x)
		{
			for (int64_t y = -1; y <= 1; ++y)
			{
				for (int64_t z = -1; z <= 1; ++z)
				{
					const auto found = cells.find(Cell {cell[0] + x, cell[1] + y, cell[2] + z});
					if (found == cells.end())
					{
						continue;
					}
					for (const auto other : found->second)
					{
						const auto apart = Minus(vertices[other].position, position);
						if (Dot(apart, apart) <= near * near)
						{
							faces.insert(faces.end(), facesAt[other].begin(), facesAt[other].end());
						}
					}
				}
			}
		}
		std::ranges::sort(faces);
		const auto [last, end] = std::ranges::unique(faces);
		faces.erase(last, end);

		Vector sum {};
		for (const auto face : faces)
		{
			if (std::ranges::find(facesAt[v], face) != facesAt[v].end() || Dot(unit[face], ownDirection) >= k_HardEdgeCosine)
			{
				Add(sum, weighted[face]);
			}
		}
		normals[v] = Unit(sum);
	}
	for (size_t v = 0; v < vertices.size(); ++v)
	{
		vertices[v].normal = normals[v];
	}
}

} // namespace mod_loader
