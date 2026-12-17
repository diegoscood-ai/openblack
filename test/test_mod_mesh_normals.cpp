/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cmath>
#include <cstdint>

#include <array>
#include <numbers>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader/MeshNormals.h"

using mod_loader::MakeSmoothNormals;

namespace
{
constexpr float k_Near = 1.0e-5f;

ModSdkVertex At(float x, float y, float z)
{
	return ModSdkVertex {.position = {x, y, z}, .texCoord = {0.0f, 0.0f}, .normal = {0.0f, 0.0f, 0.0f}};
}

/// Two triangles of the same area along the y axis, each with vertices of its own (split as a texture seam splits
/// them): the first flat, facing up, the second folded down by `degrees` about the shared edge
std::vector<ModSdkVertex> Folded(float degrees)
{
	const float angle = degrees * std::numbers::pi_v<float> / 180.0f;
	return {At(0.0f, 0.0f, 0.0f), At(1.0f, 0.0f, 0.0f), At(0.0f, 1.0f, 0.0f),
	        At(0.0f, 0.0f, 0.0f), At(0.0f, 1.0f, 0.0f), At(-std::cos(angle), 0.0f, std::sin(angle))};
}

void ExpectNormal(const ModSdkVertex& vertex, float x, float y, float z)
{
	EXPECT_NEAR(vertex.normal[0], x, k_Near);
	EXPECT_NEAR(vertex.normal[1], y, k_Near);
	EXPECT_NEAR(vertex.normal[2], z, k_Near);
}
} // namespace

TEST(ModMeshNormals, AFoldUnderSixtyDegreesIsLitSmoothlyAcrossASplitSeam)
{
	auto vertices = Folded(30.0f);
	const std::vector<uint16_t> indices {0, 1, 2, 3, 4, 5};
	MakeSmoothNormals(vertices, indices);
	// the fold's corners, split or not, take the halfway normal; the others keep their own face's
	const float half = 15.0f * std::numbers::pi_v<float> / 180.0f;
	for (const auto v : {0, 2, 3, 4})
	{
		ExpectNormal(vertices[v], std::sin(half), 0.0f, std::cos(half));
	}
	ExpectNormal(vertices[1], 0.0f, 0.0f, 1.0f);
	const float fold = 30.0f * std::numbers::pi_v<float> / 180.0f;
	ExpectNormal(vertices[5], std::sin(fold), 0.0f, std::cos(fold));
}

TEST(ModMeshNormals, AFoldOverSixtyDegreesKeepsItsHardEdge)
{
	auto vertices = Folded(90.0f);
	const std::vector<uint16_t> indices {0, 1, 2, 3, 4, 5};
	MakeSmoothNormals(vertices, indices);
	for (const auto v : {0, 1, 2})
	{
		ExpectNormal(vertices[v], 0.0f, 0.0f, 1.0f);
	}
	for (const auto v : {3, 4, 5})
	{
		ExpectNormal(vertices[v], 1.0f, 0.0f, 0.0f);
	}
}

TEST(ModMeshNormals, ALeafsTwoFacesBackToBackKeepTheirOwnNormals)
{
	std::vector<ModSdkVertex> vertices {At(0.0f, 0.0f, 0.0f), At(1.0f, 0.0f, 0.0f), At(0.0f, 1.0f, 0.0f),
	                                    At(0.0f, 0.0f, 0.0f), At(0.0f, 1.0f, 0.0f), At(1.0f, 0.0f, 0.0f)};
	const std::vector<uint16_t> indices {0, 1, 2, 3, 4, 5};
	MakeSmoothNormals(vertices, indices);
	for (const auto v : {0, 1, 2})
	{
		ExpectNormal(vertices[v], 0.0f, 0.0f, 1.0f);
	}
	for (const auto v : {3, 4, 5})
	{
		ExpectNormal(vertices[v], 0.0f, 0.0f, -1.0f);
	}
}

TEST(ModMeshNormals, AFaceWithACornerBeyondTheVerticesIsLeftOut)
{
	std::vector<ModSdkVertex> vertices {At(0.0f, 0.0f, 0.0f), At(1.0f, 0.0f, 0.0f), At(0.0f, 1.0f, 0.0f)};
	const std::vector<uint16_t> indices {0, 1, 2, 0, 2, 7};
	MakeSmoothNormals(vertices, indices);
	for (const auto& vertex : vertices)
	{
		ExpectNormal(vertex, 0.0f, 0.0f, 1.0f);
	}
}
