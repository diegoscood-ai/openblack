/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModModel.h"

#include <charconv>
#include <cmath>

#include <algorithm>
#include <array>
#include <limits>
#include <numeric>
#include <optional>
#include <vector>

#include "ModModelCheck.h"

using namespace openblack;

namespace
{
/// The material of a primitive of the model
l3d::L3DMaterial MaterialOf(const ModSdkPrimitive& primitive, std::span<const uint32_t> textures)
{
	using Type = l3d::L3DMaterial::Type;
	const bool textured = primitive.image != k_ModSdkNoImage && primitive.image < textures.size();
	Type type = Type::Smooth;
	if (textured)
	{
		type = primitive.alphaMode == k_ModSdkBlend  ? Type::TexturedAlpha
		       : primitive.alphaMode == k_ModSdkMask ? Type::TexturedChroma
		                                             : Type::Textured;
	}
	else if (primitive.alphaMode == k_ModSdkBlend)
	{
		type = Type::SmoothAlpha;
	}
	l3d::L3DMaterial material {};
	material.type = type;
	// a masked material's own cut-out (glTF's alphaCutoff)
	material.alphaCutoutThreshold = primitive.alphaMode == k_ModSdkMask ? primitive.alphaCutoff : 0;
	material.skinID = textured ? textures[primitive.image] : std::numeric_limits<uint32_t>::max();
	material.color.bgra = {
	    .b = primitive.colour[2], .g = primitive.colour[1], .r = primitive.colour[0], .a = primitive.colour[3]};
	return material;
}

/// A bone's rest frame in the mesh's space, its parents' put above it: the rotation (columns) and the origin
struct Frame
{
	std::array<std::array<float, 3>, 3> axes {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}};
	std::array<float, 3> origin {};
};

/// Each bone's rest frame, as the game's mesh composes them: a bone's orientation (its nine numbers its axes) and
/// position under its parent's frame
std::vector<Frame> RestFrames(std::span<const l3d::L3DBone> bones)
{
	std::vector<Frame> frames(bones.size());
	for (size_t b = 0; b < bones.size(); ++b)
	{
		Frame own;
		for (size_t axis = 0; axis < 3; ++axis)
		{
			own.axes.at(axis) = {bones[b].orientation.at(axis * 3), bones[b].orientation.at((axis * 3) + 1),
			                     bones[b].orientation.at((axis * 3) + 2)};
		}
		own.origin = {bones[b].position.x, bones[b].position.y, bones[b].position.z};
		const auto parent = bones[b].parent;
		if (parent < b)
		{
			const auto& above = frames[parent];
			Frame placed;
			for (size_t axis = 0; axis < 3; ++axis)
			{
				for (size_t row = 0; row < 3; ++row)
				{
					placed.axes.at(axis).at(row) = (above.axes[0][row] * own.axes.at(axis)[0]) +
					                               (above.axes[1][row] * own.axes.at(axis)[1]) +
					                               (above.axes[2][row] * own.axes.at(axis)[2]);
				}
			}
			for (size_t row = 0; row < 3; ++row)
			{
				placed.origin.at(row) = above.origin.at(row) + (above.axes[0][row] * own.origin[0]) +
				                        (above.axes[1][row] * own.origin[1]) + (above.axes[2][row] * own.origin[2]);
			}
			own = placed;
		}
		frames[b] = own;
	}
	return frames;
}

/// How near a joint's bind frame must be to its bone's rest frame to count as the same: a model made on the original's
/// rest pose binds as the original's mesh does
constexpr float k_SameFrame = 1e-3f;

/// Whether two frames have the same axes, within k_SameFrame
bool SameAxes(const Frame& a, const Frame& b)
{
	for (size_t i = 0; i < 3; ++i)
	{
		for (size_t j = 0; j < 3; ++j)
		{
			if (std::abs(a.axes.at(i).at(j) - b.axes.at(i).at(j)) > k_SameFrame)
			{
				return false;
			}
		}
	}
	return true;
}

/// Whether two frames are the same, within k_SameFrame
bool SameFrame(const Frame& a, const Frame& b)
{
	for (size_t i = 0; i < 3; ++i)
	{
		if (std::abs(a.origin.at(i) - b.origin.at(i)) > k_SameFrame)
		{
			return false;
		}
		for (size_t j = 0; j < 3; ++j)
		{
			if (std::abs(a.axes.at(i).at(j) - b.axes.at(i).at(j)) > k_SameFrame)
			{
				return false;
			}
		}
	}
	return true;
}

/// The least share of a vertex's second joint that gives it a partner to blend towards: below it the vertex keeps to its
/// first joint alone
constexpr float k_LeastBlend = 0.02f;

/// A point (`w` 1) or a direction (`w` 0) of the mesh's space in a bone's rest frame
std::array<float, 3> InFrame(const Frame& frame, const std::array<float, 3>& value, float w)
{
	std::array<float, 3> moved {};
	for (size_t row = 0; row < 3; ++row)
	{
		moved.at(row) = value.at(row) - (w * frame.origin.at(row));
	}
	// the inverse of a rotation is its transpose
	std::array<float, 3> result {};
	for (size_t axis = 0; axis < 3; ++axis)
	{
		result.at(axis) =
		    (frame.axes.at(axis)[0] * moved[0]) + (frame.axes.at(axis)[1] * moved[1]) + (frame.axes.at(axis)[2] * moved[2]);
	}
	return result;
}
} // namespace

std::optional<uint16_t> mod_model::BoneOfJoint(std::string_view name)
{
	constexpr size_t k_Digits = 3;
	if (name.size() < k_Digits + 2 || name.substr(name.size() - k_Digits - 2, 2) != "_b")
	{
		return std::nullopt;
	}
	const auto digits = name.substr(name.size() - k_Digits);
	if (!std::ranges::all_of(digits, [](char c) { return c >= '0' && c <= '9'; }))
	{
		return std::nullopt;
	}
	uint16_t bone = 0;
	std::from_chars(digits.data(), digits.data() + digits.size(), bone);
	return bone;
}

l3d::L3DFile mod_model::ToL3D(const ModSdkModel& model, std::span<const uint32_t> textures, std::span<const l3d::L3DBone> bones)
{
	std::vector<l3d::L3DSubmeshHeader> submeshes;
	std::vector<l3d::L3DPrimitiveHeader> primitives;
	std::vector<l3d::L3DVertex> vertices;
	std::vector<uint16_t> indices;
	std::vector<l3d::L3DBone> fileBones;
	std::vector<l3d::L3DVertexGroup> groups;
	std::vector<l3d::L3DBlend> blends;
	// skinned onto the skeleton only when there is one and the model has a skin
	const bool skinned = !bones.empty() && model.jointCount > 0;
	const auto frames = skinned ? RestFrames(bones) : std::vector<Frame> {};
	// each joint's bone of the skeleton, the first for one that stands for none; and the frame its vertices are put in:
	// the bone's rest frame, or the joint's own bind frame when the model was bound in another pose than the original's
	// rest (its inverse bind matrices say where), so that the bone's clips move the vertex from where the model has it;
	// a joint bound unturned keeps its bone's rest axes, at the place it was bound
	std::vector<uint16_t> jointBones;
	std::vector<Frame> jointFrames;
	for (uint32_t j = 0; skinned && j < model.jointCount; ++j)
	{
		const auto bone = BoneOfJoint(model.jointNames[j] != nullptr ? model.jointNames[j] : "");
		jointBones.push_back(bone.has_value() && *bone < bones.size() ? *bone : 0);
		Frame frame = frames[jointBones.back()];
		if (bone.has_value() && *bone < bones.size() && model.jointFrames != nullptr)
		{
			Frame bound;
			const auto* numbers = model.jointFrames + (static_cast<size_t>(j) * 12);
			for (size_t axis = 0; axis < 3; ++axis)
			{
				bound.axes.at(axis) = {numbers[axis * 3], numbers[(axis * 3) + 1], numbers[(axis * 3) + 2]};
			}
			bound.origin = {numbers[9], numbers[10], numbers[11]};
			// a joint bound unturned (a rig that keeps only its joints' places, as the modders' tools export the
			// original's skeleton) says where the joint was, not how the bone is turned: its vertices are put in the
			// bone's own rest axes about the joint's place, so the bone's clips turn them as the original's mesh
			if (SameAxes(bound, Frame {}))
			{
				bound.axes = frame.axes;
			}
			if (!SameFrame(bound, frame))
			{
				frame = bound;
			}
		}
		jointFrames.push_back(frame);
	}
	for (uint32_t s = 0; s < model.submeshCount; ++s)
	{
		const auto& submesh = model.submeshes[s];
		l3d::L3DSubmeshHeader header {};
		header.numPrimitives = submesh.primitiveCount;
		// a part named BW_phys (or BW_sNN_phys) is the mesh's physics: not drawn, its collision
		if (const auto part = PartNameOf(submesh.name != nullptr ? submesh.name : ""); part.has_value() && part->physics)
		{
			header.flags.isPhysics = 1;
		}
		if (skinned)
		{
			header.flags.hasBones = 1;
			header.numBones = static_cast<uint32_t>(bones.size());
			fileBones.insert(fileBones.end(), bones.begin(), bones.end());
		}
		submeshes.push_back(header);
		for (uint32_t p = 0; p < submesh.primitiveCount; ++p)
		{
			const auto& primitive = submesh.primitives[p];
			l3d::L3DPrimitiveHeader made {};
			made.material = MaterialOf(primitive, textures);
			made.numVertices = primitive.vertexCount;
			made.verticesOffset = static_cast<uint32_t>(vertices.size());
			made.numTriangles = primitive.indexCount / 3;
			made.trianglesOffset = static_cast<uint32_t>(indices.size() / 3);
			// no blends were read for it
			made.vertexBlendsOffset = std::numeric_limits<uint32_t>::max();
			// each vertex's bone; with a second joint of a share worth drawing, a partner of the vertex on that joint's
			// bone, in no triangle, which the vertex is blended towards by its share (L3DBlend, the original's seams)
			struct Entry
			{
				uint32_t vertex;
				uint16_t bone;
				bool partner;
				/// the joint whose frame it is put in, k_ModSdkNoJoint for none (the root's rest frame)
				uint16_t joint;
			};
			std::vector<Entry> entries;
			entries.reserve(primitive.vertexCount);
			for (uint32_t v = 0; v < primitive.vertexCount; ++v)
			{
				const auto joint = skinned && primitive.joints != nullptr ? primitive.joints[v] : k_ModSdkNoJoint;
				entries.push_back({.vertex = v,
				                   .bone = joint < jointBones.size() ? jointBones[joint] : uint16_t {0},
				                   .partner = false,
				                   .joint = joint});
			}
			for (uint32_t v = 0;
			     skinned && primitive.secondJoints != nullptr && primitive.secondShares != nullptr && v < primitive.vertexCount;
			     ++v)
			{
				const auto joint = primitive.secondJoints[v];
				if (joint < jointBones.size() && primitive.secondShares[v] >= k_LeastBlend &&
				    jointBones[joint] != entries[v].bone)
				{
					entries.push_back({.vertex = v, .bone = jointBones[joint], .partner = true, .joint = joint});
				}
			}
			// the vertices in runs of one bone, each keeping its place among its bone's
			std::ranges::stable_sort(entries, {}, &Entry::bone);
			std::vector<uint16_t> placeOf(primitive.vertexCount, 0);
			std::vector<std::optional<uint16_t>> partnerOf(primitive.vertexCount);
			for (uint32_t place = 0; place < entries.size(); ++place)
			{
				if (entries[place].partner)
				{
					partnerOf[entries[place].vertex] = static_cast<uint16_t>(place);
				}
				else
				{
					placeOf[entries[place].vertex] = static_cast<uint16_t>(place);
				}
			}
			made.numVertices = static_cast<uint32_t>(entries.size());
			if (skinned)
			{
				made.groupsOffset = static_cast<uint32_t>(groups.size());
				for (const auto& entry : entries)
				{
					if (groups.size() == made.groupsOffset || groups.back().boneIndex != entry.bone)
					{
						groups.push_back({.vertexCount = 0, .boneIndex = entry.bone});
					}
					++groups.back().vertexCount;
				}
				made.numGroups = static_cast<uint32_t>(groups.size()) - made.groupsOffset;
				// each vertex with a partner moves its share of the way towards it
				const auto firstBlend = blends.size();
				for (uint32_t v = 0; v < primitive.vertexCount; ++v)
				{
					if (partnerOf[v].has_value())
					{
						blends.push_back({.indices = {placeOf[v], *partnerOf[v]}, .weight = primitive.secondShares[v]});
					}
				}
				if (blends.size() > firstBlend)
				{
					made.numVertexBlends = static_cast<uint32_t>(blends.size() - firstBlend);
					made.vertexBlendsOffset = static_cast<uint32_t>(firstBlend);
				}
			}
			primitives.push_back(made);
			for (const auto& entry : entries)
			{
				const auto& vertex = primitive.vertices[entry.vertex];
				auto position = vertex.position;
				auto normal = vertex.normal;
				if (skinned)
				{
					const auto& frame = entry.joint < jointFrames.size() ? jointFrames[entry.joint] : frames[entry.bone];
					position = InFrame(frame, position, 1.0f);
					normal = InFrame(frame, normal, 0.0f);
				}
				vertices.push_back({.position = {.x = position[0], .y = position[1], .z = position[2]},
				                    .texCoord = {.x = vertex.texCoord[0], .y = vertex.texCoord[1]},
				                    .normal = {.x = normal[0], .y = normal[1], .z = normal[2]}});
			}
			// whole triangles only, by the vertices' new places
			for (uint32_t i = 0; i < made.numTriangles * 3; ++i)
			{
				indices.push_back(primitive.indices[i] < placeOf.size() ? placeOf[primitive.indices[i]] : 0);
			}
		}
	}
	if (!skinned)
	{
		return l3d::L3DFile::Make(static_cast<l3d::L3DMeshFlags>(0), std::move(submeshes), std::move(primitives),
		                          std::move(vertices), std::move(indices));
	}
	// the header's bone flag and bone count, as a mesh with bones has them
	constexpr uint32_t k_BoneCountMask = 0xFF;
	const auto flags = static_cast<l3d::L3DMeshFlags>(static_cast<uint32_t>(l3d::L3DMeshFlags::HasBones) |
	                                                  (static_cast<uint32_t>(bones.size()) & k_BoneCountMask));
	return l3d::L3DFile::Make(flags, std::move(submeshes), std::move(primitives), std::move(vertices), std::move(indices),
	                          std::move(fileBones), std::move(groups), std::move(blends));
}
