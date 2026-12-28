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
#include <cstring>

#include <string>
#include <utility>
#include <vector>

namespace openblack::test
{

/// A binary glTF container of the JSON and binary chunks given
[[nodiscard]] inline std::vector<uint8_t> Glb(std::string json, const std::vector<uint8_t>& bin)
{
	while (json.size() % 4 != 0)
	{
		json += ' ';
	}
	std::vector<uint8_t> glb;
	const auto word = [&glb](uint32_t value) {
		for (int i = 0; i < 4; ++i)
		{
			glb.push_back(static_cast<uint8_t>(value >> (8 * i)));
		}
	};
	constexpr uint32_t k_Magic = 0x46546C67;
	constexpr uint32_t k_Json = 0x4E4F534A;
	constexpr uint32_t k_Bin = 0x004E4942;
	word(k_Magic);
	word(2);
	word(static_cast<uint32_t>(12 + 8 + json.size() + 8 + bin.size()));
	word(static_cast<uint32_t>(json.size()));
	word(k_Json);
	glb.insert(glb.end(), json.begin(), json.end());
	word(static_cast<uint32_t>(bin.size()));
	word(k_Bin);
	glb.insert(glb.end(), bin.begin(), bin.end());
	return glb;
}

/// A binary glTF file of one triangle, made in the test: three positions, three texture coordinates and three 16-bit
/// indices, with normals only when asked, under one node of the name given, moved by the translation given and, with
/// a `scaleX` other than 1, scaled along x by it (a negative one mirrors the triangle); with `doubleSided`, its
/// primitive has a material, double-sided and masked at 0.42 as the user's plants are
[[nodiscard]] inline std::vector<uint8_t> TriangleGlb(const std::string& nodeName, bool withNormals, float moveX,
                                                      float scaleX = 1.0f, bool doubleSided = false)
{
	const std::vector<float> positions {0, 0, 0, 1, 0, 0, 0, 1, 0};
	const std::vector<float> normals {0, 0, 1, 0, 0, 1, 0, 0, 1};
	const std::vector<float> texCoords {0, 0, 1, 0, 0, 1};
	const std::vector<uint16_t> indices {0, 1, 2};
	std::vector<uint8_t> bin;
	const auto add = [&bin](const void* data, size_t size) {
		const auto* bytes = static_cast<const uint8_t*>(data);
		bin.insert(bin.end(), bytes, bytes + size);
	};
	add(positions.data(), positions.size() * sizeof(float)); // 0, 36 bytes
	add(texCoords.data(), texCoords.size() * sizeof(float)); // 36, 24 bytes
	add(indices.data(), indices.size() * sizeof(uint16_t));  // 60, 6 bytes
	bin.resize(68, 0);                                       // aligned to 4
	add(normals.data(), normals.size() * sizeof(float));     // 68, 36 bytes
	std::string json = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)";
	json += R"("nodes":[{"name":")" + nodeName + R"(","mesh":0,"translation":[)" + std::to_string(moveX) + ",0,0]";
	json += scaleX != 1.0f ? R"(,"scale":[)" + std::to_string(scaleX) + ",1,1]" : std::string();
	json += "}],";
	json += R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1)";
	json += withNormals ? R"(,"NORMAL":3)" : "";
	json += doubleSided ? R"(},"indices":2,"material":0}]}],)"
	                      R"("materials":[{"name":"leaf","doubleSided":true,"alphaMode":"MASK","alphaCutoff":0.42}],)"
	                    : R"(},"indices":2}]}],)";
	json += R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + "}],";
	json += R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24},)";
	json += R"({"buffer":0,"byteOffset":60,"byteLength":6},{"buffer":0,"byteOffset":68,"byteLength":36}],)";
	json += R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},)";
	json += R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"},)";
	json += R"({"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},)";
	json += R"({"bufferView":3,"componentType":5126,"count":3,"type":"VEC3"}]})";
	return Glb(std::move(json), bin);
}

/// A binary glTF file of one skinned triangle, made in the test: two joints, BW_s00_b000 and its child BW_s00_b001 1 up
/// y, the first two corners all on the first, the third mostly (0.75) on the second; the mesh's node is moved 5 along
/// x, which a skinned mesh does not take. With `inverseBinds`, the skin gives its inverse bind matrices: the first joint
/// at the origin, the second at 0, 1, 2 turned a quarter about y (x to -z), both bound at `bindScale` (an armature
/// scaled, as a rig made in other units: its matrices' turn and move divided by it)
[[nodiscard]] inline std::vector<uint8_t> SkinnedTriangleGlb(bool inverseBinds = false, float bindScale = 1.0f)
{
	const std::vector<float> positions {0, 0, 0, 1, 0, 0, 0, 1, 0};
	const std::vector<float> texCoords {0, 0, 1, 0, 0, 1};
	const std::vector<uint16_t> indices {0, 1, 2};
	const std::vector<uint8_t> joints {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0};
	const std::vector<float> weights {1, 0, 0, 0, 1, 0, 0, 0, 0.25f, 0.75f, 0, 0};
	std::vector<uint8_t> bin;
	const auto add = [&bin](const void* data, size_t size) {
		const auto* bytes = static_cast<const uint8_t*>(data);
		bin.insert(bin.end(), bytes, bytes + size);
	};
	add(positions.data(), positions.size() * sizeof(float)); // 0, 36 bytes
	add(texCoords.data(), texCoords.size() * sizeof(float)); // 36, 24 bytes
	add(indices.data(), indices.size() * sizeof(uint16_t));  // 60, 6 bytes
	bin.resize(68, 0);                                       // aligned to 4
	add(joints.data(), joints.size());                       // 68, 12 bytes
	add(weights.data(), weights.size() * sizeof(float));     // 80, 48 bytes
	std::vector<float> binds {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0, 2, -1, 0, 1};
	for (size_t i = 0; i < binds.size(); ++i)
	{
		if (i % 16 != 15)
		{
			binds[i] /= bindScale;
		}
	}
	if (inverseBinds)
	{
		add(binds.data(), binds.size() * sizeof(float)); // 128, 128 bytes
	}
	std::string json = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,2]}],)";
	json += R"("nodes":[{"name":"BW_s00_b000","children":[1]},{"name":"BW_s00_b001","translation":[0,1,0]},)";
	json += R"({"name":"BW_Mesh_s00","mesh":0,"skin":0,"translation":[5,0,0]}],)";
	json += inverseBinds ? R"("skins":[{"joints":[0,1],"inverseBindMatrices":5}],)" : R"("skins":[{"joints":[0,1]}],)";
	json += R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1,"JOINTS_0":3,"WEIGHTS_0":4})";
	json += R"(,"indices":2}]}],)";
	json += R"("buffers":[{"byteLength":)" + std::to_string(bin.size()) + "}],";
	json += R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":24},)";
	json += R"({"buffer":0,"byteOffset":60,"byteLength":6},{"buffer":0,"byteOffset":68,"byteLength":12},)";
	json += R"({"buffer":0,"byteOffset":80,"byteLength":48})";
	json += inverseBinds ? R"(,{"buffer":0,"byteOffset":128,"byteLength":128}],)" : "],";
	json += R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},)";
	json += R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC2"},)";
	json += R"({"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},)";
	json += R"({"bufferView":3,"componentType":5121,"count":3,"type":"VEC4"},)";
	json += R"({"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"})";
	json += inverseBinds ? R"(,{"bufferView":5,"componentType":5126,"count":2,"type":"MAT4"}]})" : "]}";
	return Glb(std::move(json), bin);
}

} // namespace openblack::test
