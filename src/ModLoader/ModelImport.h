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

#include <array>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "ModSdkModel.h"
#include "Preview.h"

// A mod's binary glTF model read into plain data the game makes its own mesh of (D15); cgltf and stb_image are the
// library's only
namespace mod_loader
{

struct ImportedPrimitive
{
	std::vector<ModSdkVertex> vertices;
	std::vector<uint16_t> indices;
	uint32_t image {k_ModSdkNoImage};
	std::array<uint8_t, 4> colour {255, 255, 255, 255};
	int alphaMode {k_ModSdkOpaque};
	/// each vertex's strongest joint, for a skinned model's primitive; empty otherwise
	std::vector<uint16_t> joints;
	/// each vertex's second strongest joint (k_ModSdkNoJoint for none) and its share of the two's weight (0 to a half)
	std::vector<uint16_t> secondJoints;
	std::vector<float> secondShares;
	/// its material's name, empty for none
	std::string material;
	/// its masked material's cut-out, of 255
	uint8_t alphaCutoff {k_ModSdkHalfAlpha};
};

struct ImportedSubmesh
{
	std::string name;
	/// its node's path from the root, the names joined by `/`
	std::string path;
	std::vector<ImportedPrimitive> primitives;
};

struct ImportedModel
{
	std::vector<ImportedSubmesh> submeshes;
	std::vector<Picture> images;
	/// the skin's joints' names, for a skinned model
	std::vector<std::string> joints;
	/// each joint's frame in the bind pose (twelve numbers: its axes, then its origin), in the game's axes, from the
	/// skin's inverse bind matrices; empty when the skin gives none
	std::vector<float> jointFrames;
	struct Material
	{
		std::string name;
		uint32_t image {k_ModSdkNoImage};
		std::array<uint8_t, 4> colour {255, 255, 255, 255};
		int alphaMode {k_ModSdkOpaque};
		uint8_t alphaCutoff {k_ModSdkHalfAlpha};
	};
	/// the materials a thing may take: the file's own, then the catalog's not among them
	std::vector<Material> materials;
	struct Object
	{
		std::string name;
		std::vector<std::string> materials;
	};
	/// the catalog's objects
	std::vector<Object> objects;
	/// what the catalog could not make
	std::vector<std::string> warnings;
};

/// A .glb file's model: each node with a mesh, in the nodes' order, a submesh, its positions and normals placed by the
/// node's whole transform (a skinned node's as its skin binds them, glTF's rule); each triangle primitive with its
/// vertices (smooth normals made from the faces when the file has none, MakeSmoothNormals; a zero texture coordinate
/// when it has none) and 16-bit indices; each image the materials use decoded from the file. Everything in the game's
/// axes: z turned the other way, and each triangle's corners in the other order, so that it still faces out. A skinned
/// model's joints are its first skin's, and each vertex's joint the one of the most weight. Nothing, with the reason in
/// `error`, when it does not read, has no triangles, a primitive has more than 65 535 vertices, or its nodes use more
/// than one skin
[[nodiscard]] std::optional<ImportedModel> ImportGlb(std::span<const uint8_t> bytes, std::string& error);

/// A modular pack's catalog (modular_catalog.json, format bw-modular-catalog version 1) put into the model: each
/// object with its available materials, each material not yet the model's with the image its first texture names
/// (read through `readFile`, by the catalog's file path, and decoded; one image per file) and its base colour, and
/// the catalog's warnings; each image that does not read is a warning too. False, with the reason, when the text is
/// not such a catalog
bool ApplyCatalog(ImportedModel& model, std::string_view catalog,
                  const std::function<std::optional<std::vector<uint8_t>>(std::string_view file)>& readFile,
                  std::string& error);

} // namespace mod_loader
