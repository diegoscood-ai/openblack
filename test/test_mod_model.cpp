/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "3D/ModModel.h"

using namespace openblack;

TEST(ModModel, AModsModelBecomesAnL3DOfItsSubmeshesAndPrimitives)
{
	const std::array<ModSdkVertex, 3> triangle {{{.position = {0, 0, 0}, .texCoord = {0, 0}, .normal = {0, 0, 1}},
	                                             {.position = {1, 0, 0}, .texCoord = {1, 0}, .normal = {0, 0, 1}},
	                                             {.position = {0, 1, 0}, .texCoord = {0, 1}, .normal = {0, 0, 1}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<ModSdkPrimitive, 2> first {{{.vertices = triangle.data(),
	                                              .vertexCount = 3,
	                                              .indices = indices.data(),
	                                              .indexCount = 3,
	                                              .image = 0,
	                                              .colour = {255, 255, 255, 255},
	                                              .alphaMode = k_ModSdkOpaque},
	                                             {.vertices = triangle.data(),
	                                              .vertexCount = 3,
	                                              .indices = indices.data(),
	                                              .indexCount = 3,
	                                              .image = k_ModSdkNoImage,
	                                              .colour = {10, 20, 30, 128},
	                                              .alphaMode = k_ModSdkBlend}}};
	const std::array<ModSdkPrimitive, 1> second {{{.vertices = triangle.data(),
	                                               .vertexCount = 3,
	                                               .indices = indices.data(),
	                                               .indexCount = 3,
	                                               .image = 0,
	                                               .colour = {255, 255, 255, 255},
	                                               .alphaMode = k_ModSdkMask}}};
	const std::array<ModSdkSubmesh, 2> submeshes {{{.name = "BW_s00_p00", .primitives = first.data(), .primitiveCount = 2},
	                                               {.name = "BW_s01_p00", .primitives = second.data(), .primitiveCount = 1}}};
	const ModSdkModel model {.submeshes = submeshes.data(), .submeshCount = 2, .images = nullptr, .imageCount = 0};
	const std::array<uint32_t, 1> textures {0x1234u};

	const auto l3d = mod_model::ToL3D(model, textures);

	ASSERT_EQ(l3d.GetSubmeshHeaders().size(), 2u);
	EXPECT_EQ(l3d.GetHeader().submeshCount, 2u);
	ASSERT_EQ(l3d.GetPrimitiveSpan(0).size(), 2u);
	ASSERT_EQ(l3d.GetPrimitiveSpan(1).size(), 1u);
	EXPECT_EQ(l3d.GetVertexSpan(0).size(), 6u);
	EXPECT_EQ(l3d.GetVertexSpan(1).size(), 3u);
	EXPECT_EQ(l3d.GetIndexSpan(0).size(), 6u);
	EXPECT_TRUE(l3d.GetVertexGroupSpan(0).empty());
	// a textured primitive takes its image's texture; one without, its colour
	const auto& textured = l3d.GetPrimitiveSpan(0)[0];
	EXPECT_EQ(textured.material.type, l3d::L3DMaterial::Type::Textured);
	EXPECT_EQ(textured.material.skinID, 0x1234u);
	const auto& coloured = l3d.GetPrimitiveSpan(0)[1];
	EXPECT_EQ(coloured.material.type, l3d::L3DMaterial::Type::SmoothAlpha);
	EXPECT_EQ(coloured.material.skinID, std::numeric_limits<uint32_t>::max());
	EXPECT_EQ(coloured.material.color.bgra.r, 10);
	EXPECT_EQ(coloured.material.color.bgra.b, 30);
	EXPECT_EQ(coloured.material.color.bgra.a, 128);
	EXPECT_EQ(l3d.GetPrimitiveSpan(1)[0].material.type, l3d::L3DMaterial::Type::TexturedChroma);
	EXPECT_EQ(l3d.GetPrimitiveSpan(1)[0].material.alphaCutoutThreshold, 128);
	EXPECT_FLOAT_EQ(l3d.GetVertexSpan(1)[1].position.x, 1.0f);
	// every level of detail, once loaded
	EXPECT_EQ(l3d::LoadedFlags(l3d.GetSubmeshHeaders()[0].flags).lodMask, 0b111u);
}

TEST(ModModel, AJointStandsForTheBoneItsNameEndsIn)
{
	EXPECT_EQ(mod_model::BoneOfJoint("BW_s00_b000"), 0u);
	EXPECT_EQ(mod_model::BoneOfJoint("BW_s00_b012"), 12u);
	EXPECT_FALSE(mod_model::BoneOfJoint("BW_Anchor").has_value());
	EXPECT_FALSE(mod_model::BoneOfJoint("BW_s00_b01").has_value());
	EXPECT_FALSE(mod_model::BoneOfJoint("Bone_b0x1").has_value());
	EXPECT_FALSE(mod_model::BoneOfJoint("").has_value());
}

TEST(ModModel, ASkinnedModelIsSkinnedOntoTheSkeletonItsVerticesInRunsOfOneBoneInTheirBonesFrames)
{
	// a skeleton of two bones: the root 1 up y, and its child 2 along x, turned a quarter about y (x to -z)
	constexpr auto k_None = std::numeric_limits<uint32_t>::max();
	std::vector<l3d::L3DBone> bones(2);
	bones[0] = {.parent = k_None,
	            .firstChild = 1,
	            .rightSibling = k_None,
	            .orientation = {1, 0, 0, 0, 1, 0, 0, 0, 1},
	            .position = {.x = 0, .y = 1, .z = 0}};
	bones[1] = {.parent = 0,
	            .firstChild = k_None,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, 1, 0, 0},
	            .position = {.x = 2, .y = 0, .z = 0}};
	// three corners: on the child's joint, on none, on the root's
	const std::array<ModSdkVertex, 3> triangle {{{.position = {2, 1, -1}, .texCoord = {0, 0}, .normal = {1, 0, 0}},
	                                             {.position = {0, 1, 0}, .texCoord = {1, 0}, .normal = {0, 1, 0}},
	                                             {.position = {0, 2, 0}, .texCoord = {0, 1}, .normal = {0, 1, 0}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<uint16_t, 3> joints {1, k_ModSdkNoJoint, 0};
	const std::array<ModSdkPrimitive, 1> primitives {{{.vertices = triangle.data(),
	                                                   .vertexCount = 3,
	                                                   .indices = indices.data(),
	                                                   .indexCount = 3,
	                                                   .image = k_ModSdkNoImage,
	                                                   .colour = {255, 255, 255, 255},
	                                                   .alphaMode = k_ModSdkOpaque,
	                                                   .joints = joints.data()}}};
	const std::array<ModSdkSubmesh, 1> submeshes {
	    {{.name = "BW_Mesh_s00", .primitives = primitives.data(), .primitiveCount = 1}}};
	const std::array<const char*, 2> names {"BW_s00_b000", "BW_s00_b001"};
	const ModSdkModel model {.submeshes = submeshes.data(),
	                         .submeshCount = 1,
	                         .images = nullptr,
	                         .imageCount = 0,
	                         .jointNames = names.data(),
	                         .jointCount = 2};

	const auto l3d = mod_model::ToL3D(model, {}, bones);

	EXPECT_EQ(static_cast<uint32_t>(l3d.GetHeader().flags), 0x100u | 2u);
	ASSERT_EQ(l3d.GetSubmeshHeaders().size(), 1u);
	EXPECT_EQ(l3d.GetSubmeshHeaders()[0].flags.hasBones, 1u);
	ASSERT_EQ(l3d.GetBoneSpan(0).size(), 2u);
	// the root's run first (the corner on none goes to the root), then the child's, each keeping its order
	const auto groups = l3d.GetVertexGroupSpan(0);
	ASSERT_EQ(groups.size(), 2u);
	EXPECT_EQ(groups[0].boneIndex, 0u);
	EXPECT_EQ(groups[0].vertexCount, 2u);
	EXPECT_EQ(groups[1].boneIndex, 1u);
	EXPECT_EQ(groups[1].vertexCount, 1u);
	EXPECT_EQ(l3d.GetPrimitiveSpan(0)[0].numGroups, 2u);
	const auto vertices = l3d.GetVertexSpan(0);
	ASSERT_EQ(vertices.size(), 3u);
	// the first corner was the root's (0, 1, 0): at its origin
	EXPECT_FLOAT_EQ(vertices[0].position.y, 0.0f);
	// the root's (0, 2, 0): 1 above it
	EXPECT_FLOAT_EQ(vertices[1].position.y, 1.0f);
	// the child's (2, 1, -1): 1 along the child's turned x, which points to -z
	EXPECT_NEAR(vertices[2].position.x, 1.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.z, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].normal.z, 1.0f, 1e-6f);
	// the triangle's corners by their new places
	const auto triangleIndices = l3d.GetIndexSpan(0);
	EXPECT_EQ(std::vector<uint16_t>(triangleIndices.begin(), triangleIndices.end()), (std::vector<uint16_t> {2, 0, 1}));
}

TEST(ModModel, WithoutASkeletonASkinnedModelHasNone)
{
	const std::array<ModSdkVertex, 3> triangle {};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<uint16_t, 3> joints {0, 0, 0};
	const std::array<ModSdkPrimitive, 1> primitives {
	    {{.vertices = triangle.data(), .vertexCount = 3, .indices = indices.data(), .indexCount = 3, .joints = joints.data()}}};
	const std::array<ModSdkSubmesh, 1> submeshes {{{.name = "s", .primitives = primitives.data(), .primitiveCount = 1}}};
	const std::array<const char*, 1> names {"BW_s00_b000"};
	const ModSdkModel model {.submeshes = submeshes.data(), .submeshCount = 1, .jointNames = names.data(), .jointCount = 1};
	const auto l3d = mod_model::ToL3D(model, {});
	EXPECT_EQ(static_cast<uint32_t>(l3d.GetHeader().flags), 0u);
	EXPECT_TRUE(l3d.GetVertexGroupSpan(0).empty());
}

TEST(ModModel, AVertexOfTwoJointsGetsAPartnerOnItsSecondJointsBoneAndIsBlendedTowardsItByItsShare)
{
	// the same two bones: the root 1 up y, its child 2 along x turned a quarter about y
	constexpr auto k_None = std::numeric_limits<uint32_t>::max();
	std::vector<l3d::L3DBone> bones(2);
	bones[0] = {.parent = k_None,
	            .firstChild = 1,
	            .rightSibling = k_None,
	            .orientation = {1, 0, 0, 0, 1, 0, 0, 0, 1},
	            .position = {.x = 0, .y = 1, .z = 0}};
	bones[1] = {.parent = 0,
	            .firstChild = k_None,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, 1, 0, 0},
	            .position = {.x = 2, .y = 0, .z = 0}};
	const std::array<ModSdkVertex, 3> triangle {{{.position = {2, 1, -1}, .texCoord = {0, 0}, .normal = {1, 0, 0}},
	                                             {.position = {0, 1, 0}, .texCoord = {1, 0}, .normal = {0, 1, 0}},
	                                             {.position = {0, 2, 0}, .texCoord = {0, 1}, .normal = {0, 1, 0}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	// the first corner on the child, a quarter of it on the root; the second's second share too small to blend
	const std::array<uint16_t, 3> joints {1, 0, 0};
	const std::array<uint16_t, 3> seconds {0, 1, k_ModSdkNoJoint};
	const std::array<float, 3> shares {0.25f, 0.01f, 0.0f};
	const std::array<ModSdkPrimitive, 1> primitives {{{.vertices = triangle.data(),
	                                                   .vertexCount = 3,
	                                                   .indices = indices.data(),
	                                                   .indexCount = 3,
	                                                   .image = k_ModSdkNoImage,
	                                                   .colour = {255, 255, 255, 255},
	                                                   .alphaMode = k_ModSdkOpaque,
	                                                   .joints = joints.data(),
	                                                   .secondJoints = seconds.data(),
	                                                   .secondShares = shares.data()}}};
	const std::array<ModSdkSubmesh, 1> submeshes {
	    {{.name = "BW_Mesh_s00", .primitives = primitives.data(), .primitiveCount = 1}}};
	const std::array<const char*, 2> names {"BW_s00_b000", "BW_s00_b001"};
	const ModSdkModel model {.submeshes = submeshes.data(),
	                         .submeshCount = 1,
	                         .images = nullptr,
	                         .imageCount = 0,
	                         .jointNames = names.data(),
	                         .jointCount = 2};

	const auto l3d = mod_model::ToL3D(model, {}, bones);

	// the root's run: the second and third corners, then the first's partner; the child's: the first corner
	const auto& primitive = l3d.GetPrimitiveSpan(0)[0];
	EXPECT_EQ(primitive.numVertices, 4u);
	const auto groups = l3d.GetVertexGroupSpan(0);
	ASSERT_EQ(groups.size(), 2u);
	EXPECT_EQ(groups[0].vertexCount, 3u);
	EXPECT_EQ(groups[1].vertexCount, 1u);
	// the partner is the first corner in the root's frame: (2, 1, -1) less the root's (0, 1, 0)
	const auto vertices = l3d.GetVertexSpan(0);
	ASSERT_EQ(vertices.size(), 4u);
	EXPECT_FLOAT_EQ(vertices[2].position.x, 2.0f);
	EXPECT_FLOAT_EQ(vertices[2].position.y, 0.0f);
	EXPECT_FLOAT_EQ(vertices[2].position.z, -1.0f);
	// one blend: the first corner, now fourth, a quarter of the way to its partner
	const auto blends = l3d.GetBlendSpan(0);
	ASSERT_EQ(blends.size(), 1u);
	EXPECT_EQ(blends[0].indices, (std::array<uint16_t, 2> {3, 2}));
	EXPECT_FLOAT_EQ(blends[0].weight, 0.25f);
	EXPECT_NE(primitive.vertexBlendsOffset, std::numeric_limits<uint32_t>::max());
	// the triangle by the corners' new places; the partner is in no triangle
	const auto triangleIndices = l3d.GetIndexSpan(0);
	EXPECT_EQ(std::vector<uint16_t>(triangleIndices.begin(), triangleIndices.end()), (std::vector<uint16_t> {3, 0, 1}));
}

TEST(ModModel, AJointBoundInAnotherPoseThanTheRestPutsItsVerticesInItsBindFrame)
{
	// the root 1 up y, its child 2 along x turned a quarter about y; the child's rest frame is at (2, 1, 0)
	constexpr auto k_None = std::numeric_limits<uint32_t>::max();
	std::vector<l3d::L3DBone> bones(2);
	bones[0] = {.parent = k_None,
	            .firstChild = 1,
	            .rightSibling = k_None,
	            .orientation = {1, 0, 0, 0, 1, 0, 0, 0, 1},
	            .position = {.x = 0, .y = 1, .z = 0}};
	bones[1] = {.parent = 0,
	            .firstChild = k_None,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, 1, 0, 0},
	            .position = {.x = 2, .y = 0, .z = 0}};
	const std::array<ModSdkVertex, 3> triangle {{{.position = {6, 1, 0}, .texCoord = {0, 0}, .normal = {1, 0, 0}},
	                                             {.position = {0, 2, 0}, .texCoord = {1, 0}, .normal = {0, 1, 0}},
	                                             {.position = {0, 1, 0}, .texCoord = {0, 1}, .normal = {0, 1, 0}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<uint16_t, 3> joints {1, 0, 0};
	const std::array<ModSdkPrimitive, 1> primitives {{{.vertices = triangle.data(),
	                                                   .vertexCount = 3,
	                                                   .indices = indices.data(),
	                                                   .indexCount = 3,
	                                                   .image = k_ModSdkNoImage,
	                                                   .colour = {255, 255, 255, 255},
	                                                   .alphaMode = k_ModSdkOpaque,
	                                                   .joints = joints.data()}}};
	const std::array<ModSdkSubmesh, 1> submeshes {
	    {{.name = "BW_Mesh_s00", .primitives = primitives.data(), .primitiveCount = 1}}};
	const std::array<const char*, 2> names {"BW_s00_b000", "BW_s00_b001"};
	// the root bound at its rest; the child bound unturned at (5, 1, 0), not its rest
	const std::array<float, 24> frames {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 5, 1, 0};
	const ModSdkModel model {.submeshes = submeshes.data(),
	                         .submeshCount = 1,
	                         .images = nullptr,
	                         .imageCount = 0,
	                         .jointNames = names.data(),
	                         .jointCount = 2,
	                         .jointFrames = frames.data()};

	const auto l3d = mod_model::ToL3D(model, {}, bones);

	const auto vertices = l3d.GetVertexSpan(0);
	ASSERT_EQ(vertices.size(), 3u);
	// the root's two, in its rest frame as before: (0, 2, 0) 1 above, (0, 1, 0) at its origin
	EXPECT_FLOAT_EQ(vertices[0].position.y, 1.0f);
	EXPECT_FLOAT_EQ(vertices[1].position.y, 0.0f);
	// the child's, in its bind frame: (6, 1, 0) less (5, 1, 0), unturned; its rest frame would have given (0, 0, 4)
	EXPECT_NEAR(vertices[2].position.x, 1.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.y, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.z, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].normal.x, 1.0f, 1e-6f);
}
