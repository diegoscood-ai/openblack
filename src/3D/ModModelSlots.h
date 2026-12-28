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
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "ModSdk/ModSdkModel.h"

/// A mod's modular model (docs/wiki/sdk/api.md#a-meshes-and-textures, D16): a copy of it the game keeps, and the model
/// a thing's choices of it make. Slots are the model's nodes: a slot's children are its alternatives, the one chosen
/// shown and the others not, none for no choice; a node no choice names shows every child, as the file has it. A
/// material is chosen per object, by its node's name, from those the pack's catalog gives it. Pure rules
namespace openblack::mod_model
{

/// A mod's model as the game keeps it, owning its data
struct ModelCopy
{
	struct Primitive
	{
		std::vector<ModSdkVertex> vertices;
		std::vector<uint16_t> indices;
		uint32_t image {k_ModSdkNoImage};
		std::array<uint8_t, 4> colour {255, 255, 255, 255};
		int alphaMode {k_ModSdkOpaque};
		uint8_t alphaCutoff {k_ModSdkHalfAlpha};
		std::vector<uint16_t> joints;
		std::string material;
	};
	struct Submesh
	{
		std::string name;
		/// its node's path, the names joined by `/`
		std::vector<std::string> path;
		std::vector<Primitive> primitives;
	};
	struct Material
	{
		std::string name;
		uint32_t image {k_ModSdkNoImage};
		std::array<uint8_t, 4> colour {255, 255, 255, 255};
		int alphaMode {k_ModSdkOpaque};
		uint8_t alphaCutoff {k_ModSdkHalfAlpha};
	};
	std::vector<Submesh> submeshes;
	std::vector<std::string> joints;
	std::vector<Material> materials;
	/// the catalog's objects: each node's name with the materials it may take
	std::map<std::string, std::vector<std::string>> objects;
};

/// A thing's choices of a modular model: each slot's chosen child (empty: none), each object's material
struct Choices
{
	std::map<std::string, std::string> slots;
	std::map<std::string, std::string> materials;

	bool operator==(const Choices&) const = default;
};

/// The imported model copied
[[nodiscard]] ModelCopy Copy(const ModSdkModel& model);

/// Whether a node is a slot of the model, a node with children that are nodes of its submeshes; and whether `choice` is
/// one of them (empty for none always is)
[[nodiscard]] bool IsSlot(const ModelCopy& model, std::string_view slot);
[[nodiscard]] bool IsChoice(const ModelCopy& model, std::string_view slot, std::string_view choice);
/// Whether an object of the model may take the material: one its catalog gives it, or, with no catalog entry, any of
/// the model's materials; the object a submesh's node
[[nodiscard]] bool TakesMaterial(const ModelCopy& model, std::string_view object, std::string_view material);

/// The model the choices make: the submeshes a chosen slot does not show left out, and each chosen object's primitives
/// in its material (its image, colour and alpha mode)
[[nodiscard]] ModelCopy Compose(const ModelCopy& model, const Choices& choices);

/// The plain data of a kept model, for ToL3D, pointing into it; it lives as long as the copy does not change
struct ModelView
{
	std::vector<std::vector<ModSdkPrimitive>> primitives;
	std::vector<ModSdkSubmesh> submeshes;
	std::vector<const char*> joints;
	ModSdkModel model {};
};
[[nodiscard]] ModelView ViewOf(const ModelCopy& model);

/// The name the model a set of choices makes goes by in the mesh cache: the model's own, `#` and a number of the choices,
/// the same for the same choices
[[nodiscard]] std::string ComposedName(std::string_view model, const Choices& choices);

} // namespace openblack::mod_model
