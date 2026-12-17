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

#include "ModLoader.h"

// A mod's model, imported by the mod loader library from a binary glTF file (.glb) of the mod's (D15): plain C data the
// game makes its own mesh of (src/3D/ModModel.h), so that neither glTF nor PNG reading is in the game. Everything lives
// only for the call that gives it. This header is part of the SDK's version, as every header of src/ModSdk is.

/// A vertex as the game's meshes hold it: a position, one texture coordinate and a normal, in the game's axes (a glTF
/// file's z turned the other way: glTF's axes are right-handed, the game's left-handed)
struct ModSdkVertex
{
	std::array<float, 3> position;
	std::array<float, 2> texCoord;
	std::array<float, 3> normal;
};

/// How a primitive's material treats its texture's alpha, from the glTF material's alphaMode
constexpr int k_ModSdkOpaque = 0;
constexpr int k_ModSdkMask = 1;
constexpr int k_ModSdkBlend = 2;

/// glTF's cut-out of a masked material that gives none, 0.5, of 255
constexpr uint8_t k_ModSdkHalfAlpha = 128;

/// Triangles of one material: its vertices, three indices into them a triangle, and its texture (an image of the
/// model's) or none, with its colour
struct ModSdkPrimitive
{
	const ModSdkVertex* vertices;
	uint32_t vertexCount;
	const uint16_t* indices;
	uint32_t indexCount;
	/// the model's image it is textured with, k_ModSdkNoImage for none
	uint32_t image;
	/// its colour, red, green, blue and alpha
	std::array<uint8_t, 4> colour;
	int alphaMode;
	/// For a skinned model, each vertex's joint, the one that weighs on it the most, as its index among the model's
	/// joints (k_ModSdkNoJoint for none); null for a model without a skin
	const uint16_t* joints;
	/// its material's name, as the file names it; empty for none
	const char* material;
	/// For a skinned model, each vertex's second joint (k_ModSdkNoJoint for none) and its share of the weight of its two
	/// strongest joints, from 0 to a half: the vertex is drawn that far from where its first joint puts it towards where
	/// its second does; null for a model without a skin
	const uint16_t* secondJoints;
	const float* secondShares;
	/// a masked material's cut-out: the alpha below which a texel is not drawn, of 255 (glTF's alphaCutoff, 0.5 when
	/// the file gives none)
	uint8_t alphaCutoff {k_ModSdkHalfAlpha};
};
constexpr uint32_t k_ModSdkNoImage = 0xFFFFFFFF;
constexpr uint16_t k_ModSdkNoJoint = 0xFFFF;

/// A part of the model, one glTF node with a mesh, in the nodes' order: the game's submesh
struct ModSdkSubmesh
{
	const char* name;
	/// its node's path from the model's root, the nodes' names joined by `/` (`Cart_Root/Cargo_System/Place_1/Chest`)
	const char* path;
	const ModSdkPrimitive* primitives;
	uint32_t primitiveCount;
};

/// A picture, 8-bit red, green, blue and alpha, row by row from the top
struct ModSdkImage
{
	uint32_t width;
	uint32_t height;
	const uint8_t* rgba;
};

/// A material a thing of a modular model may take
struct ModSdkMaterial
{
	const char* name;
	uint32_t image;
	std::array<uint8_t, 4> colour;
	int alphaMode;
	/// a masked material's cut-out: the alpha below which a texel is not drawn, of 255 (glTF's alphaCutoff, 0.5 when
	/// the file gives none)
	uint8_t alphaCutoff {k_ModSdkHalfAlpha};
};

/// An object of a modular model's catalog: its node's name and the materials it may take, one a line
struct ModSdkObject
{
	const char* name;
	const char* materials;
};

struct ModSdkModel
{
	const ModSdkSubmesh* submeshes;
	uint32_t submeshCount;
	const ModSdkImage* images;
	uint32_t imageCount;
	/// The skin's joints by their nodes' names, in the skin's order; none for a model without a skin. A skinned
	/// model's vertices are where the skin's bind pose has them
	const char* const* jointNames;
	uint32_t jointCount;
	/// The materials a thing of the model may take (a modular pack's): the file's own and its catalog's
	/// (modular_catalog.json, beside the file), each by its name with its image (k_ModSdkNoImage for none), colour and
	/// alpha mode
	const ModSdkMaterial* materials;
	uint32_t materialCount;
	/// The catalog's objects, each by its node's name with the materials it may take, their names one a line
	const ModSdkObject* objects;
	uint32_t objectCount;
	/// What the catalog says could not be made (an image it lists but could not extract), one line each
	const char* const* warnings;
	uint32_t warningCount;
	/// For a skinned model whose skin gives its inverse bind matrices, each joint's frame in the bind pose, in the game's
	/// axes: twelve numbers a joint, its x, y and z axes, then its origin; null when the skin gives none
	const float* jointFrames;
};

/// Receives an imported model
using ModLoaderModelFn = void (*)(const ModSdkModel* model, void* context);

constexpr const char* k_ModLoaderImportModelSymbol = "ModLoader_ImportModel";
using ModLoaderImportModelFn = int (*)(const char* modsFolder, const char* modFolder, const char* path, ModLoaderModelFn each,
                                       ModLoaderLogFn log, void* context);

extern "C" {
/// Imports a mod's model, `<mods folder>/<mod folder>/<path>.glb` (path such as `assets/BuildingCeltic1`), with the
/// modular_catalog.json of its folder when there is one (format bw-modular-catalog, version 1: its materials' images
/// read from the folder's files): 0 when given,
/// 1 when there is no such file, 2 when it is not a glTF model the game can take; the reason is the one line given to
/// `log` (with the context), when it fails
MODLOADER_API int ModLoader_ImportModel(const char* modsFolder, const char* modFolder, const char* path, ModLoaderModelFn each,
                                        ModLoaderLogFn log, void* context) noexcept;
}
