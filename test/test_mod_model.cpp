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

#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include "3D/ModModel.h"
#include "3D/ModModelCheck.h"
#include "3D/ModModelOptimise.h"
#include "ECS/AnimalAnimations.h"
#include "ECS/LogicMesh.h"
#include "Graphics/ModAnimalPreview.h"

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
	                                               .alphaMode = k_ModSdkMask,
	                                               .alphaCutoff = 107}}};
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
	// the masked material's own cut-out, 0.42 of 255
	EXPECT_EQ(l3d.GetPrimitiveSpan(1)[0].material.alphaCutoutThreshold, 107);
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
	// the root bound at its rest; the child bound a quarter turned about z at (5, 1, 0), not its rest
	const std::array<float, 24> frames {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0, 0, 1, 0, -1, 0, 0, 0, 0, 1, 5, 1, 0};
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
	// the child's, in its bind frame: (6, 1, 0) less (5, 1, 0), along its y the other way; its rest frame would have
	// given (0, 0, 4)
	EXPECT_NEAR(vertices[2].position.x, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.y, -1.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.z, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].normal.y, -1.0f, 1e-6f);
}

TEST(ModModel, ARigOfUnturnedJointsTakesItsBonesRestAxesAtItsJointsPlaces)
{
	// three bones turned as the original's animals' are, the root's and its child's axes mirrored: the root at (0, 1, 0)
	// with x along -z and z along -x; its child 2 along the root's x, so at (0, 1, -2) with x along +x and z along -z;
	// the grandchild 1 along the child's x, at (1, 1, -2), turned as the child
	constexpr auto k_None = std::numeric_limits<uint32_t>::max();
	std::vector<l3d::L3DBone> bones(3);
	bones[0] = {.parent = k_None,
	            .firstChild = 1,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, -1, 0, 0},
	            .position = {.x = 0, .y = 1, .z = 0}};
	bones[1] = {.parent = 0,
	            .firstChild = 2,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, 1, 0, 0},
	            .position = {.x = 2, .y = 0, .z = 0}};
	bones[2] = {.parent = 1,
	            .firstChild = k_None,
	            .rightSibling = k_None,
	            .orientation = {1, 0, 0, 0, 1, 0, 0, 0, 1},
	            .position = {.x = 1, .y = 0, .z = 0}};
	// one vertex a joint: 1 above the root; 1 further along -z than the child; 1 above where the grandchild was bound
	const std::array<ModSdkVertex, 3> triangle {{{.position = {0, 2, 0}, .texCoord = {0, 0}, .normal = {0, 1, 0}},
	                                             {.position = {0, 1, -3}, .texCoord = {1, 0}, .normal = {0, 0, -1}},
	                                             {.position = {1, 2, -1}, .texCoord = {0, 1}, .normal = {0, 1, 0}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<uint16_t, 3> joints {0, 1, 2};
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
	const std::array<const char*, 3> names {"BW_s00_b000", "BW_s00_b001", "BW_s00_b002"};
	// every joint bound unturned, as the modders' tools write the original's skeleton: the root and the child at their
	// rest places, the grandchild 1 along z from its rest place
	const std::array<float, 36> frames {1, 0, 0, 0, 1, 0,  0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0,
	                                    0, 0, 1, 0, 1, -2, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, -1};
	const ModSdkModel model {.submeshes = submeshes.data(),
	                         .submeshCount = 1,
	                         .images = nullptr,
	                         .imageCount = 0,
	                         .jointNames = names.data(),
	                         .jointCount = 3,
	                         .jointFrames = frames.data()};

	const auto l3d = mod_model::ToL3D(model, {}, bones);

	const auto vertices = l3d.GetVertexSpan(0);
	ASSERT_EQ(vertices.size(), 3u);
	// each vertex in its bone's own rest axes, so that the bone's rest pose draws it where the model has it: 1 above
	// the root along its y
	EXPECT_NEAR(vertices[0].position.x, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[0].position.y, 1.0f, 1e-6f);
	EXPECT_NEAR(vertices[0].position.z, 0.0f, 1e-6f);
	// 1 along the child's z (which is -z); the joint's unturned frame would have given -1
	EXPECT_NEAR(vertices[1].position.x, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[1].position.y, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[1].position.z, 1.0f, 1e-6f);
	EXPECT_NEAR(vertices[1].normal.z, 1.0f, 1e-6f);
	// 1 above the place the grandchild was bound, in its rest axes
	EXPECT_NEAR(vertices[2].position.x, 0.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.y, 1.0f, 1e-6f);
	EXPECT_NEAR(vertices[2].position.z, 0.0f, 1e-6f);
}

namespace
{
/// A bone's own frame under its parent's, as the game's skeleton composes them: its orientation's nine numbers its axes,
/// its position its origin, turned by `turn` about its own origin (a clip's key)
glm::mat4 LocalFrame(const l3d::L3DBone& bone, const glm::mat4& turn = glm::mat4(1.0f))
{
	glm::mat4 local(1.0f);
	for (int axis = 0; axis < 3; ++axis)
	{
		local[axis] = glm::vec4(bone.orientation.at(static_cast<size_t>(axis) * 3),
		                        bone.orientation.at((static_cast<size_t>(axis) * 3) + 1),
		                        bone.orientation.at((static_cast<size_t>(axis) * 3) + 2), 0.0f);
	}
	local[3] = glm::vec4(bone.position.x, bone.position.y, bone.position.z, 1.0f);
	return local * turn;
}
} // namespace

TEST(ModModel, AnUnturnedRigsVerticesFollowTheOriginalsClipsAsTheOriginalsMeshDoes)
{
	// the turned and mirrored skeleton of an original animal: the root at (0, 1, 0), its child at (0, 1, -2), the
	// grandchild at (1, 1, -2)
	constexpr auto k_None = std::numeric_limits<uint32_t>::max();
	std::vector<l3d::L3DBone> bones(3);
	bones[0] = {.parent = k_None,
	            .firstChild = 1,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, -1, 0, 0},
	            .position = {.x = 0, .y = 1, .z = 0}};
	bones[1] = {.parent = 0,
	            .firstChild = 2,
	            .rightSibling = k_None,
	            .orientation = {0, 0, -1, 0, 1, 0, 1, 0, 0},
	            .position = {.x = 2, .y = 0, .z = 0}};
	bones[2] = {.parent = 1,
	            .firstChild = k_None,
	            .rightSibling = k_None,
	            .orientation = {1, 0, 0, 0, 1, 0, 0, 0, 1},
	            .position = {.x = 1, .y = 0, .z = 0}};
	// a vertex a joint, the model bound unturned at the bones' rest places (as the user's boar, deer and bull)
	const std::array<ModSdkVertex, 3> triangle {{{.position = {0, 2, 0}, .texCoord = {0, 0}, .normal = {0, 1, 0}},
	                                             {.position = {0, 1, -3}, .texCoord = {1, 0}, .normal = {0, 0, -1}},
	                                             {.position = {1, 2, -2}, .texCoord = {0, 1}, .normal = {0, 1, 0}}}};
	const std::array<uint16_t, 3> indices {0, 1, 2};
	const std::array<uint16_t, 3> joints {0, 1, 2};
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
	const std::array<const char*, 3> names {"BW_s00_b000", "BW_s00_b001", "BW_s00_b002"};
	const std::array<float, 36> frames {1, 0, 0, 0, 1, 0,  0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0,
	                                    0, 0, 1, 0, 1, -2, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, -2};
	const ModSdkModel model {.submeshes = submeshes.data(),
	                         .submeshCount = 1,
	                         .images = nullptr,
	                         .imageCount = 0,
	                         .jointNames = names.data(),
	                         .jointCount = 3,
	                         .jointFrames = frames.data()};

	const auto l3d = mod_model::ToL3D(model, {}, bones);
	const auto vertices = l3d.GetVertexSpan(0);
	ASSERT_EQ(vertices.size(), 3u);
	const auto drawn = [&](const std::array<glm::mat4, 3>& world, size_t v) {
		const auto& vertex = vertices[v];
		return glm::vec3(world.at(v) * glm::vec4(vertex.position.x, vertex.position.y, vertex.position.z, 1.0f));
	};
	// the rest pose (no clip): every vertex where the model has it, as the original's mesh at rest
	{
		const auto root = LocalFrame(bones[0]);
		const auto child = root * LocalFrame(bones[1]);
		const std::array<glm::mat4, 3> world {root, child, child * LocalFrame(bones[2])};
		for (size_t v = 0; v < 3; ++v)
		{
			const auto at = drawn(world, v);
			const glm::vec3 wanted(triangle.at(v).position[0], triangle.at(v).position[1], triangle.at(v).position[2]);
			EXPECT_NEAR(glm::distance(at, wanted), 0.0f, 1e-5f) << v;
		}
	}
	// a clip's key turning the child a quarter about its own upright: the child's vertex and its own child's turn about
	// the child's joint, (0, 1, -2), and the root's stays
	{
		const auto turn = glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
		const auto root = LocalFrame(bones[0]);
		const auto child = root * LocalFrame(bones[1], turn);
		const std::array<glm::mat4, 3> world {root, child, child * LocalFrame(bones[2])};
		const glm::vec3 joint(0.0f, 1.0f, -2.0f);
		// the child's world axes are x along +x, y up and z along -z, so a quarter about its y takes its x to world -z...
		const auto about = [&](glm::vec3 point) {
			const glm::mat3 axes(glm::vec3(1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, 0, -1));
			return joint + (axes * glm::mat3(turn) * glm::transpose(axes)) * (point - joint);
		};
		EXPECT_NEAR(glm::distance(drawn(world, 0), glm::vec3(0, 2, 0)), 0.0f, 1e-5f);
		EXPECT_NEAR(glm::distance(drawn(world, 1), about({0, 1, -3})), 0.0f, 1e-5f);
		EXPECT_NEAR(glm::distance(drawn(world, 2), about({1, 2, -2})), 0.0f, 1e-5f);
		// and they moved: the turn is not lost on them
		EXPECT_GT(glm::distance(drawn(world, 1), glm::vec3(0, 1, -3)), 0.5f);
	}
}

namespace
{
/// A cube's 8 corners and 12 triangles, a closed surface; its first `drop` triangles left out
struct Cube
{
	std::vector<ModSdkVertex> vertices;
	std::vector<uint16_t> indices;
	explicit Cube(size_t drop = 0, float side = 1.0f)
	{
		for (int i = 0; i < 8; ++i)
		{
			vertices.push_back(
			    {.position = {(i & 1) != 0 ? side : 0.0f, (i & 2) != 0 ? side : 0.0f, (i & 4) != 0 ? side : 0.0f},
			     .texCoord = {0.0f, 0.0f},
			     .normal = {0.0f, 1.0f, 0.0f}});
		}
		const std::vector<uint16_t> all = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1,
		                                   2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
		indices.assign(all.begin() + static_cast<std::ptrdiff_t>(drop * 3), all.end());
	}
	[[nodiscard]] ModSdkPrimitive Primitive(uint32_t image = k_ModSdkNoImage) const
	{
		return {.vertices = vertices.data(),
		        .vertexCount = static_cast<uint32_t>(vertices.size()),
		        .indices = indices.data(),
		        .indexCount = static_cast<uint32_t>(indices.size()),
		        .image = image,
		        .colour = {255, 255, 255, 255},
		        .alphaMode = k_ModSdkOpaque,
		        .joints = nullptr,
		        .material = "",
		        .secondJoints = nullptr,
		        .secondShares = nullptr};
	}
};
} // namespace

TEST(ModModelCheck, APartsNameFollowsTheModdersRule)
{
	using openblack::mod_model::PartName;
	using openblack::mod_model::PartNameOf;
	EXPECT_EQ(PartNameOf("BW_s01_p02"), (PartName {.submesh = 1, .part = 2}));
	EXPECT_EQ(PartNameOf("BW_phys"), (PartName {.physics = true}));
	EXPECT_EQ(PartNameOf("BW_s03_phys"), (PartName {.physics = true, .submesh = 3}));
	EXPECT_FALSE(PartNameOf("BW_s1_p2").has_value());
	EXPECT_FALSE(PartNameOf("BW_s01_p02x").has_value());
	EXPECT_FALSE(PartNameOf("BW_s00_b004").has_value());
	EXPECT_FALSE(PartNameOf("Chest").has_value());
}

TEST(ModModelCheck, APhysicsPartMustBeClosed)
{
	const Cube closed;
	const Cube open(1);
	const auto closedPrimitive = closed.Primitive();
	const auto openPrimitive = open.Primitive();
	EXPECT_EQ(
	    openblack::mod_model::OpenEdges({.name = "BW_phys", .path = "", .primitives = &closedPrimitive, .primitiveCount = 1}),
	    0u);
	// a triangle taken off a cube leaves its three edges open
	EXPECT_EQ(
	    openblack::mod_model::OpenEdges({.name = "BW_phys", .path = "", .primitives = &openPrimitive, .primitiveCount = 1}),
	    3u);
}

TEST(ModModelCheck, AReplacementsFindingsSayWhatIsWrong)
{
	using openblack::mod_model::Check;
	using openblack::mod_model::Collision;
	using openblack::mod_model::Finding;
	const Cube cube;
	const Cube open(1);
	const Cube big(0, 10.0f);
	const std::vector<uint8_t> texels(64 * 64 * 4, 255);
	const std::vector<ModSdkImage> images = {{.width = 64, .height = 64, .rgba = texels.data()},
	                                         {.width = 100, .height = 64, .rgba = texels.data()}};
	const auto part = cube.Primitive(0);
	const auto openPhysics = open.Primitive();
	const auto badPicture = cube.Primitive(5);
	const auto large = big.Primitive();
	const openblack::mod_model::OriginalShape original {.submeshes = 2, .triangles = 12, .bones = 4, .extent = {1, 1, 1}};
	// a good part and its closed physics: nothing to say, whatever the collision
	{
		const auto physics = cube.Primitive();
		const std::vector<ModSdkSubmesh> parts = {{.name = "BW_s00_p00", .path = "", .primitives = &part, .primitiveCount = 1},
		                                          {.name = "BW_phys", .path = "", .primitives = &physics, .primitiveCount = 1}};
		const ModSdkModel model {.submeshes = parts.data(), .submeshCount = 2, .images = images.data(), .imageCount = 1};
		EXPECT_TRUE(Check(model, original, Collision::Own).empty());
		EXPECT_TRUE(Check(model, original, Collision::Original).empty());
	}
	// its own collision with no physics part; a name off the rule; a submesh the original lacks; an open physics part
	{
		const std::vector<ModSdkSubmesh> parts = {{.name = "Roof", .path = "", .primitives = &part, .primitiveCount = 1},
		                                          {.name = "BW_s02_p00", .path = "", .primitives = &part, .primitiveCount = 1}};
		const ModSdkModel model {.submeshes = parts.data(), .submeshCount = 2, .images = images.data(), .imageCount = 1};
		EXPECT_EQ(Check(model, original, Collision::Own),
		          (std::vector<Finding> {
		              {.error = true,
		               .text = "Roof: a part is named BW_sNN_pMM (a part MM of the original's submesh NN), the "
		                       "physics BW_phys"},
		              {.error = true, .text = "BW_s02_p00: the original has 2 submeshes, not 3"},
		              {.error = true, .text = "collision = \"own\", but the model has no physics part (BW_phys)"}}));
		const std::vector<ModSdkSubmesh> leaky = {
		    {.name = "BW_phys", .path = "", .primitives = &openPhysics, .primitiveCount = 1}};
		const ModSdkModel leakyModel {.submeshes = leaky.data(), .submeshCount = 1};
		EXPECT_EQ(Check(leakyModel, original, Collision::Own),
		          (std::vector<Finding> {{.error = true, .text = "BW_phys: the physics part is not closed (3 open edges)"}}));
	}
	// a picture missing and one not a power of two; a model ten times the size: a warning
	{
		const std::vector<ModSdkSubmesh> parts = {
		    {.name = "BW_s00_p00", .path = "", .primitives = &badPicture, .primitiveCount = 1},
		    {.name = "BW_s01_p00", .path = "", .primitives = &large, .primitiveCount = 1}};
		const ModSdkModel model {.submeshes = parts.data(), .submeshCount = 2, .images = images.data(), .imageCount = 2};
		EXPECT_EQ(
		    Check(model, original, Collision::Original),
		    (std::vector<Finding> {{.error = true, .text = "BW_s00_p00: its picture 5 is missing"},
		                           {.error = true, .text = "picture 1 is 100 x 64: each side is a power of two, 64 to 4096"},
		                           {.error = false, .text = "it is more than twice the original's size along x"}}));
	}
}

// a part named BW_phys is the mesh's physics: flagged so, not drawn, its collision
TEST(ModModelCheck, APhysicsPartIsTheMeshsPhysics)
{
	const Cube cube;
	const auto primitive = cube.Primitive();
	const std::vector<ModSdkSubmesh> parts = {{.name = "BW_s00_p00", .path = "", .primitives = &primitive, .primitiveCount = 1},
	                                          {.name = "BW_phys", .path = "", .primitives = &primitive, .primitiveCount = 1}};
	const ModSdkModel model {.submeshes = parts.data(), .submeshCount = 2};
	const auto file = openblack::mod_model::ToL3D(model, {});
	ASSERT_EQ(file.GetSubmeshHeaders().size(), 2u);
	EXPECT_EQ(file.GetSubmeshHeaders()[0].flags.isPhysics, 0u);
	EXPECT_EQ(file.GetSubmeshHeaders()[1].flags.isPhysics, 1u);
}

namespace
{
/// Each triangle as its corners' positions, turned to start at its least corner (its winding kept), sorted
std::vector<std::array<std::array<float, 3>, 3>> TrianglesOf(std::span<const ModSdkVertex> vertices,
                                                             std::span<const uint16_t> indices)
{
	std::vector<std::array<std::array<float, 3>, 3>> triangles;
	for (size_t i = 0; i + 2 < indices.size(); i += 3)
	{
		std::array<std::array<float, 3>, 3> corners {vertices[indices[i]].position, vertices[indices[i + 1]].position,
		                                             vertices[indices[i + 2]].position};
		std::ranges::rotate(corners, std::ranges::min_element(corners));
		triangles.push_back(corners);
	}
	std::ranges::sort(triangles);
	return triangles;
}
} // namespace

// a grid's split vertices welded, its triangles kept with their winding and ordered for the vertex cache
TEST(ModModelOptimise, AMeshIsWeldedAndOrderedForTheCacheKeepingEachTriangle)
{
	// a 16 by 16 grid of quads, each quad's four corners its own (so 1024 vertices, 289 positions), the quads in a
	// scattered order
	constexpr int k_Side = 16;
	std::vector<ModSdkVertex> vertices;
	std::vector<uint16_t> indices;
	for (int n = 0; n < k_Side * k_Side; ++n)
	{
		const int quad = (n * 37) % (k_Side * k_Side);
		const auto x = static_cast<float>(quad % k_Side);
		const auto z = static_cast<float>(quad / k_Side);
		const auto first = static_cast<uint16_t>(vertices.size());
		for (const auto& [dx, dz] : std::array<std::pair<float, float>, 4> {{{0, 0}, {1, 0}, {1, 1}, {0, 1}}})
		{
			vertices.push_back({.position = {x + dx, 0.0f, z + dz}, .texCoord = {0.0f, 0.0f}, .normal = {0.0f, 1.0f, 0.0f}});
		}
		for (const auto corner : {0, 1, 2, 0, 2, 3})
		{
			indices.push_back(static_cast<uint16_t>(first + corner));
		}
	}
	const ModSdkPrimitive primitive {.vertices = vertices.data(),
	                                 .vertexCount = static_cast<uint32_t>(vertices.size()),
	                                 .indices = indices.data(),
	                                 .indexCount = static_cast<uint32_t>(indices.size()),
	                                 .image = k_ModSdkNoImage,
	                                 .colour = {255, 255, 255, 255},
	                                 .alphaMode = k_ModSdkOpaque,
	                                 .joints = nullptr,
	                                 .material = "",
	                                 .secondJoints = nullptr,
	                                 .secondShares = nullptr};
	const auto optimised = openblack::mod_model::Optimise(primitive);
	EXPECT_EQ(optimised.vertices.size(), static_cast<size_t>((k_Side + 1) * (k_Side + 1)));
	EXPECT_EQ(optimised.indices.size(), indices.size());
	EXPECT_EQ(TrianglesOf(optimised.vertices, optimised.indices), TrianglesOf(vertices, indices));
	// fewer misses than the scattered order's, in a cache of 16
	EXPECT_LT(openblack::mod_model::CacheMisses(optimised.indices, 16), openblack::mod_model::CacheMisses(indices, 16) / 2);
	// the same every time
	EXPECT_EQ(openblack::mod_model::Optimise(primitive).indices, optimised.indices);
}

// a vertex of another joint or share is not welded with one of the same place
TEST(ModModelOptimise, VerticesOfOtherJointsStayApart)
{
	const std::vector<ModSdkVertex> vertices(3, ModSdkVertex {.position = {0, 0, 0}, .texCoord = {0, 0}, .normal = {0, 1, 0}});
	const std::vector<uint16_t> indices = {0, 1, 2};
	const std::vector<uint16_t> joints = {0, 0, 1};
	const ModSdkPrimitive primitive {.vertices = vertices.data(),
	                                 .vertexCount = 3,
	                                 .indices = indices.data(),
	                                 .indexCount = 3,
	                                 .image = k_ModSdkNoImage,
	                                 .colour = {255, 255, 255, 255},
	                                 .alphaMode = k_ModSdkOpaque,
	                                 .joints = joints.data(),
	                                 .material = "",
	                                 .secondJoints = nullptr,
	                                 .secondShares = nullptr};
	const auto optimised = openblack::mod_model::Optimise(primitive);
	EXPECT_EQ(optimised.vertices.size(), 2u);
	EXPECT_EQ(optimised.joints, (std::vector<uint16_t> {0, 1}));
	EXPECT_EQ(optimised.indices, (std::vector<uint16_t> {0, 0, 1}));
}

// the logic reads a replacement's model only when it is given (its own collision) and loaded; else the thing's own mesh
TEST(LogicMesh, TheLogicReadsTheModelOnlyWithItsOwnCollisionAndLoaded)
{
	using openblack::ecs::LogicMeshOf;
	EXPECT_EQ(LogicMeshOf(7, std::nullopt, false), 7u);
	EXPECT_EQ(LogicMeshOf(7, std::nullopt, true), 7u);
	EXPECT_EQ(LogicMeshOf(7, 42u, false), 7u);
	EXPECT_EQ(LogicMeshOf(7, 42u, true), 42u);
}

// the animals' preview: the base's stand clip (a puzzle animal's its species'), looped at the page's time, the camera
// framed to the model's box and turned by the yaw
TEST(ModAnimalPreview, ItPlaysTheBasesStandClipLoopedAndFramesTheModel)
{
	using namespace openblack::graphics::animal_preview;
	EXPECT_EQ(openblack::ecs::AnimalStandClip(openblack::AnimalInfo::Cow), 42);
	EXPECT_EQ(openblack::ecs::AnimalStandClip(openblack::AnimalInfo::PuzzleCow), 42);
	EXPECT_EQ(openblack::ecs::AnimalStandClip(openblack::AnimalInfo::Sheep), 142);
	EXPECT_FLOAT_EQ(LoopedMilliseconds(0.25f, 1000), 250.0f);
	EXPECT_FLOAT_EQ(LoopedMilliseconds(2.5f, 1000), 500.0f);
	EXPECT_FLOAT_EQ(LoopedMilliseconds(3.0f, 0), 0.0f);
	EXPECT_FLOAT_EQ(LoopedMilliseconds(-1.0f, 1000), 0.0f);
	const auto front = FrameOf(glm::vec3(-1.0f, 0.0f, -2.0f), glm::vec3(1.0f, 2.0f, 2.0f), 0.0f);
	EXPECT_EQ(front.target, glm::vec3(0.0f, 1.0f, 0.0f));
	// the largest side, 4, fills 60% of a 45 degree view: 4 / (1.2 tan 22.5) back, 20 degrees up, along z at yaw 0
	const float distance = 4.0f / (1.2f * std::tan(0.392699081699f));
	EXPECT_NEAR(glm::length(front.eye - front.target), distance, 1e-4f);
	EXPECT_NEAR(front.eye.x, 0.0f, 1e-5f);
	EXPECT_GT(front.eye.z, 0.0f);
	EXPECT_NEAR(front.eye.y - front.target.y, distance * std::sin(glm::radians(20.0f)), 1e-4f);
	const auto side = FrameOf(glm::vec3(-1.0f, 0.0f, -2.0f), glm::vec3(1.0f, 2.0f, 2.0f), 1.5707963f);
	EXPECT_GT(side.eye.x, 0.0f);
	EXPECT_NEAR(side.eye.z, 0.0f, 1e-4f);
}
