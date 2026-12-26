/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModModelSlots.h"

#include <algorithm>

using namespace openblack;
using namespace openblack::mod_model;

namespace
{
std::vector<std::string> Split(std::string_view text, char separator)
{
	std::vector<std::string> parts;
	while (true)
	{
		const auto end = text.find(separator);
		parts.emplace_back(text.substr(0, end));
		if (end == std::string_view::npos)
		{
			return parts;
		}
		text.remove_prefix(end + 1);
	}
}

/// The child of `slot` a submesh lies under, when it lies under the slot; empty otherwise
std::string_view ChildUnder(const ModelCopy::Submesh& submesh, std::string_view slot)
{
	for (size_t i = 0; i + 1 < submesh.path.size(); ++i)
	{
		if (submesh.path[i] == slot)
		{
			return submesh.path[i + 1];
		}
	}
	return {};
}
} // namespace

ModelCopy mod_model::Copy(const ModSdkModel& model)
{
	ModelCopy copy;
	for (uint32_t s = 0; s < model.submeshCount; ++s)
	{
		const auto& submesh = model.submeshes[s];
		ModelCopy::Submesh made {.name = submesh.name != nullptr ? submesh.name : ""};
		made.path = Split(submesh.path != nullptr && submesh.path[0] != '\0' ? std::string_view(submesh.path)
		                                                                     : std::string_view(made.name),
		                  '/');
		for (uint32_t p = 0; p < submesh.primitiveCount; ++p)
		{
			const auto& primitive = submesh.primitives[p];
			ModelCopy::Primitive kept {.vertices = {primitive.vertices, primitive.vertices + primitive.vertexCount},
			                           .indices = {primitive.indices, primitive.indices + primitive.indexCount},
			                           .image = primitive.image,
			                           .colour = primitive.colour,
			                           .alphaMode = primitive.alphaMode,
			                           .alphaCutoff = primitive.alphaCutoff,
			                           .joints = {},
			                           .material = primitive.material != nullptr ? primitive.material : ""};
			if (primitive.joints != nullptr)
			{
				kept.joints.assign(primitive.joints, primitive.joints + primitive.vertexCount);
			}
			made.primitives.push_back(std::move(kept));
		}
		copy.submeshes.push_back(std::move(made));
	}
	for (uint32_t j = 0; j < model.jointCount; ++j)
	{
		copy.joints.emplace_back(model.jointNames[j] != nullptr ? model.jointNames[j] : "");
	}
	for (uint32_t m = 0; m < model.materialCount; ++m)
	{
		const auto& material = model.materials[m];
		copy.materials.push_back({.name = material.name != nullptr ? material.name : "",
		                          .image = material.image,
		                          .colour = material.colour,
		                          .alphaMode = material.alphaMode,
		                          .alphaCutoff = material.alphaCutoff});
	}
	for (uint32_t o = 0; o < model.objectCount; ++o)
	{
		const auto& object = model.objects[o];
		auto materials = Split(object.materials != nullptr ? object.materials : "", '\n');
		std::erase(materials, std::string {});
		copy.objects[object.name != nullptr ? object.name : ""] = std::move(materials);
	}
	return copy;
}

bool mod_model::IsSlot(const ModelCopy& model, std::string_view slot)
{
	return !slot.empty() &&
	       std::ranges::any_of(model.submeshes, [slot](const auto& submesh) { return !ChildUnder(submesh, slot).empty(); });
}

bool mod_model::IsChoice(const ModelCopy& model, std::string_view slot, std::string_view choice)
{
	return choice.empty() || std::ranges::any_of(model.submeshes, [slot, choice](const auto& submesh) {
		       return ChildUnder(submesh, slot) == choice;
	       });
}

bool mod_model::TakesMaterial(const ModelCopy& model, std::string_view object, std::string_view material)
{
	const bool isObject =
	    std::ranges::any_of(model.submeshes, [object](const auto& submesh) { return submesh.name == object; });
	const bool known = std::ranges::any_of(model.materials, [material](const auto& made) { return made.name == material; });
	if (!isObject || !known)
	{
		return false;
	}
	const auto found = model.objects.find(std::string(object));
	return found == model.objects.end() || std::ranges::find(found->second, material) != found->second.end();
}

ModelCopy mod_model::Compose(const ModelCopy& model, const Choices& choices)
{
	ModelCopy composed = model;
	std::erase_if(composed.submeshes, [&choices](const auto& submesh) {
		return std::ranges::any_of(choices.slots, [&submesh](const auto& chosen) {
			const auto child = ChildUnder(submesh, chosen.first);
			return !child.empty() && child != chosen.second;
		});
	});
	for (auto& submesh : composed.submeshes)
	{
		const auto chosen = choices.materials.find(submesh.name);
		if (chosen == choices.materials.end())
		{
			continue;
		}
		const auto material =
		    std::ranges::find_if(model.materials, [&chosen](const auto& made) { return made.name == chosen->second; });
		if (material == model.materials.end())
		{
			continue;
		}
		for (auto& primitive : submesh.primitives)
		{
			primitive.image = material->image;
			primitive.colour = material->colour;
			primitive.alphaMode = material->alphaMode;
			primitive.alphaCutoff = material->alphaCutoff;
			primitive.material = material->name;
		}
	}
	return composed;
}

ModelView mod_model::ViewOf(const ModelCopy& model)
{
	ModelView view;
	for (const auto& submesh : model.submeshes)
	{
		auto& primitives = view.primitives.emplace_back();
		for (const auto& primitive : submesh.primitives)
		{
			primitives.push_back(ModSdkPrimitive {.vertices = primitive.vertices.data(),
			                                      .vertexCount = static_cast<uint32_t>(primitive.vertices.size()),
			                                      .indices = primitive.indices.data(),
			                                      .indexCount = static_cast<uint32_t>(primitive.indices.size()),
			                                      .image = primitive.image,
			                                      .colour = primitive.colour,
			                                      .alphaMode = primitive.alphaMode,
			                                      .joints = primitive.joints.empty() ? nullptr : primitive.joints.data(),
			                                      .material = primitive.material.c_str(),
			                                      .alphaCutoff = primitive.alphaCutoff});
		}
	}
	for (size_t s = 0; s < model.submeshes.size(); ++s)
	{
		view.submeshes.push_back(ModSdkSubmesh {.name = model.submeshes[s].name.c_str(),
		                                        .path = "",
		                                        .primitives = view.primitives[s].data(),
		                                        .primitiveCount = static_cast<uint32_t>(view.primitives[s].size())});
	}
	for (const auto& joint : model.joints)
	{
		view.joints.push_back(joint.c_str());
	}
	view.model = ModSdkModel {.submeshes = view.submeshes.data(),
	                          .submeshCount = static_cast<uint32_t>(view.submeshes.size()),
	                          .images = nullptr,
	                          .imageCount = 0,
	                          .jointNames = view.joints.empty() ? nullptr : view.joints.data(),
	                          .jointCount = static_cast<uint32_t>(view.joints.size())};
	return view;
}

std::string mod_model::ComposedName(std::string_view model, const Choices& choices)
{
	// 64-bit FNV-1a over the choices in their maps' order
	uint64_t hash = 0xcbf29ce484222325ULL;
	const auto add = [&hash](std::string_view text) {
		for (const char c : text)
		{
			hash = (hash ^ static_cast<uint8_t>(c)) * 0x100000001b3ULL;
		}
		hash = (hash ^ 0xFFU) * 0x100000001b3ULL;
	};
	for (const auto& [slot, choice] : choices.slots)
	{
		add("slot");
		add(slot);
		add(choice);
	}
	for (const auto& [object, material] : choices.materials)
	{
		add("material");
		add(object);
		add(material);
	}
	return std::string(model) + "#" + std::to_string(hash);
}
