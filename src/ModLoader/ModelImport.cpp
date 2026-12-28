/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModelImport.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <iterator>
#include <limits>
#include <memory>
#include <utility>

// cgltf's reader lives in the mod loader library only, for the mods' models
#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include "Json.h"
#include "MeshNormals.h"

namespace mod_loader
{
namespace
{
/// The node's transform applied to a point (w 1) or a direction (w 0)
std::array<float, 3> Transformed(const std::array<float, 16>& matrix, const std::array<float, 3>& value, float w)
{
	// glTF matrices are column-major
	std::array<float, 3> result {};
	for (size_t row = 0; row < 3; ++row)
	{
		result.at(row) = (matrix.at(row) * value[0]) + (matrix.at(4 + row) * value[1]) + (matrix.at(8 + row) * value[2]) +
		                 (matrix.at(12 + row) * w);
	}
	return result;
}

/// A node's path from its root: the names of it and its parents, joined by `/`
std::string PathOf(const cgltf_node& node)
{
	std::string path = node.name != nullptr ? node.name : "";
	for (const auto* parent = node.parent; parent != nullptr; parent = parent->parent)
	{
		path = std::string(parent->name != nullptr ? parent->name : "") + "/" + path;
	}
	return path;
}

/// Whether the node's transform mirrors what it places (a negative determinant), which turns its triangles round
bool Mirrors(const std::array<float, 16>& matrix)
{
	// glTF matrices are column-major: the determinant of the upper 3 by 3
	const float determinant = (matrix[0] * ((matrix[5] * matrix[10]) - (matrix[9] * matrix[6]))) -
	                          (matrix[4] * ((matrix[1] * matrix[10]) - (matrix[9] * matrix[2]))) +
	                          (matrix[8] * ((matrix[1] * matrix[6]) - (matrix[5] * matrix[2])));
	return determinant < 0.0f;
}

/// From glTF's right-handed axes to the game's left-handed ones: z the other way
std::array<float, 3> Mirrored(std::array<float, 3> value)
{
	value[2] = -value[2];
	return value;
}

std::array<float, 3> Normalised(std::array<float, 3> value)
{
	const float length = std::sqrt((value[0] * value[0]) + (value[1] * value[1]) + (value[2] * value[2]));
	if (length > 0.0f)
	{
		for (auto& component : value)
		{
			component /= length;
		}
	}
	return value;
}

/// The primitive made double-sided: each vertex also copied with its normal the other way, and each triangle also
/// drawn on the copies with its corners in the other order; false, and the primitive left as it was, when the copies
/// would not fit in 16-bit indices
bool TwoSided(ImportedPrimitive& primitive)
{
	const auto count = primitive.vertices.size();
	if (count * 2 > std::numeric_limits<uint16_t>::max())
	{
		return false;
	}
	primitive.vertices.reserve(count * 2);
	for (size_t v = 0; v < count; ++v)
	{
		auto back = primitive.vertices[v];
		for (auto& component : back.normal)
		{
			component = -component;
		}
		primitive.vertices.push_back(back);
	}
	// a skinned primitive's copies move with the same joints
	for (auto* perVertex : {&primitive.joints, &primitive.secondJoints})
	{
		const auto front = *perVertex;
		perVertex->insert(perVertex->end(), front.begin(), front.end());
	}
	const auto shares = primitive.secondShares;
	primitive.secondShares.insert(primitive.secondShares.end(), shares.begin(), shares.end());
	const auto triangles = primitive.indices.size() - (primitive.indices.size() % 3);
	primitive.indices.reserve(primitive.indices.size() + triangles);
	for (size_t i = 0; i < triangles; i += 3)
	{
		const auto offset = static_cast<uint16_t>(count);
		const std::array<uint16_t, 3> back {static_cast<uint16_t>(primitive.indices[i] + offset),
		                                    static_cast<uint16_t>(primitive.indices[i + 2] + offset),
		                                    static_cast<uint16_t>(primitive.indices[i + 1] + offset)};
		primitive.indices.insert(primitive.indices.end(), back.begin(), back.end());
	}
	return true;
}

/// A material's cut-out, of 255: glTF's alphaCutoff, which cgltf gives as 0.5 when the file has none
uint8_t CutoffOf(const cgltf_material& material)
{
	return static_cast<uint8_t>(std::lround(std::clamp(material.alpha_cutoff, 0.0f, 1.0f) * 255.0f));
}

/// A material's alpha mode, from glTF's alphaMode (k_ModSdkOpaque, k_ModSdkMask or k_ModSdkBlend)
int AlphaModeOf(const cgltf_material& material)
{
	return material.alpha_mode == cgltf_alpha_mode_blend  ? k_ModSdkBlend
	       : material.alpha_mode == cgltf_alpha_mode_mask ? k_ModSdkMask
	                                                      : k_ModSdkOpaque;
}

/// A material's base colour, each channel of 255
std::array<uint8_t, 4> ColourOf(const cgltf_pbr_metallic_roughness& pbr)
{
	std::array<uint8_t, 4> colour {};
	for (size_t c = 0; c < colour.size(); ++c)
	{
		colour.at(c) = static_cast<uint8_t>(std::lround(std::clamp(pbr.base_color_factor[c], 0.0f, 1.0f) * 255.0f));
	}
	return colour;
}

/// The identity transform, column by column
constexpr std::array<float, 16> k_Identity {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                            0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

/// The image's index among the model's, its picture decoded and kept the first time; nothing when it does not decode
std::optional<uint32_t> ImageOf(const cgltf_data& data, const cgltf_image* image, ImportedModel& model,
                                std::vector<std::optional<uint32_t>>& decoded)
{
	if (image == nullptr || image->buffer_view == nullptr || image->buffer_view->buffer->data == nullptr)
	{
		return std::nullopt;
	}
	const auto index = static_cast<size_t>(image - data.images);
	if (decoded.at(index).has_value())
	{
		return decoded.at(index);
	}
	const auto* view = image->buffer_view;
	const auto* bytes = static_cast<const uint8_t*>(view->buffer->data) + view->offset;
	auto picture = DecodePng({bytes, view->size});
	if (!picture.has_value())
	{
		return std::nullopt;
	}
	decoded.at(index) = static_cast<uint32_t>(model.images.size());
	model.images.push_back(std::move(*picture));
	return decoded.at(index);
}

/// The file's own named materials, each with its image, into the model's
void ReadMaterials(const cgltf_data& data, ImportedModel& model, std::vector<std::optional<uint32_t>>& decoded)
{
	for (size_t m = 0; m < data.materials_count; ++m)
	{
		const auto& material = data.materials[m];
		ImportedModel::Material made {.name = material.name != nullptr ? material.name : ""};
		made.alphaMode = AlphaModeOf(material);
		made.alphaCutoff = CutoffOf(material);
		if (material.has_pbr_metallic_roughness)
		{
			const auto& pbr = material.pbr_metallic_roughness;
			made.colour = ColourOf(pbr);
			if (pbr.base_color_texture.texture != nullptr)
			{
				made.image = ImageOf(data, pbr.base_color_texture.texture->image, model, decoded).value_or(k_ModSdkNoImage);
			}
		}
		if (!made.name.empty())
		{
			model.materials.push_back(std::move(made));
		}
	}
}

} // namespace

std::optional<ImportedModel> ImportGlb(std::span<const uint8_t> bytes, std::string& error)
{
	cgltf_options options {};
	cgltf_data* parsed = nullptr;
	if (cgltf_parse(&options, bytes.data(), bytes.size(), &parsed) != cgltf_result_success)
	{
		error = "not a glTF model";
		return std::nullopt;
	}
	const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, &cgltf_free);
	// a .glb's binary chunk is its first buffer; a model of other files is not taken
	if (cgltf_load_buffers(&options, data.get(), nullptr) != cgltf_result_success ||
	    cgltf_validate(data.get()) != cgltf_result_success)
	{
		error = "its buffers do not read (a .glb holds them all)";
		return std::nullopt;
	}
	ImportedModel model;
	std::vector<std::optional<uint32_t>> decoded(data->images_count);
	const cgltf_skin* skin = nullptr;
	for (size_t n = 0; n < data->nodes_count; ++n)
	{
		if (const auto* used = data->nodes[n].skin; used != nullptr && data->nodes[n].mesh != nullptr)
		{
			if (skin != nullptr && skin != used)
			{
				error = "its meshes use more than one skin";
				return std::nullopt;
			}
			skin = used;
		}
	}
	if (skin != nullptr)
	{
		for (size_t j = 0; j < skin->joints_count; ++j)
		{
			model.joints.emplace_back(skin->joints[j]->name != nullptr ? skin->joints[j]->name : "");
		}
		// each joint's bind frame, the inverse of its inverse bind matrix (a rotation and a move: the rotation's inverse
		// is its transpose), its axes made unit length, then turned into the game's axes as the vertices are. A joint
		// bound scaled (an armature in other units) has its matrix's rows 1 / scale long and its move divided by the
		// scale: its origin takes each row's length back
		if (skin->inverse_bind_matrices != nullptr && skin->inverse_bind_matrices->count >= skin->joints_count)
		{
			for (size_t j = 0; j < skin->joints_count; ++j)
			{
				std::array<float, 16> inverse {};
				cgltf_accessor_read_float(skin->inverse_bind_matrices, j, inverse.data(), 16);
				// the rotation's rows of the inverse are the bind frame's axes
				std::array<std::array<float, 3>, 3> axes {};
				std::array<float, 3> lengths {};
				for (size_t axis = 0; axis < 3; ++axis)
				{
					const std::array<float, 3> row {inverse.at(axis), inverse.at(4 + axis), inverse.at(8 + axis)};
					lengths.at(axis) = std::sqrt((row[0] * row[0]) + (row[1] * row[1]) + (row[2] * row[2]));
					axes.at(axis) = Normalised(row);
				}
				// the origin: minus the axes times the inverse's move, each axis's part by its scale
				std::array<float, 3> origin {};
				for (size_t row = 0; row < 3; ++row)
				{
					for (size_t axis = 0; axis < 3; ++axis)
					{
						const float scale = lengths.at(axis) > 0.0f ? 1.0f / lengths.at(axis) : 1.0f;
						origin.at(row) -= axes.at(axis).at(row) * inverse.at(12 + axis) * scale;
					}
				}
				// into the game's axes: each axis and the origin mirrored, and the z axis the other way too
				for (size_t axis = 0; axis < 3; ++axis)
				{
					auto turned = Mirrored(axes.at(axis));
					if (axis == 2)
					{
						for (auto& component : turned)
						{
							component = -component;
						}
					}
					model.jointFrames.insert(model.jointFrames.end(), turned.begin(), turned.end());
				}
				const auto placed = Mirrored(origin);
				model.jointFrames.insert(model.jointFrames.end(), placed.begin(), placed.end());
			}
		}
	}
	for (size_t n = 0; n < data->nodes_count; ++n)
	{
		const auto& node = data->nodes[n];
		if (node.mesh == nullptr)
		{
			continue;
		}
		// a skinned mesh's vertices are where its skin binds them, whatever its node's transform (glTF's rule)
		auto world = k_Identity;
		if (node.skin == nullptr)
		{
			cgltf_node_transform_world(&node, world.data());
		}
		ImportedSubmesh submesh {.name = node.name != nullptr ? node.name : "", .path = PathOf(node)};
		for (size_t p = 0; p < node.mesh->primitives_count; ++p)
		{
			const auto& primitive = node.mesh->primitives[p];
			if (primitive.type != cgltf_primitive_type_triangles || primitive.indices == nullptr)
			{
				continue;
			}
			const cgltf_accessor* positions = nullptr;
			const cgltf_accessor* normals = nullptr;
			const cgltf_accessor* texCoords = nullptr;
			const cgltf_accessor* joints = nullptr;
			const cgltf_accessor* weights = nullptr;
			for (size_t a = 0; a < primitive.attributes_count; ++a)
			{
				const auto& attribute = primitive.attributes[a];
				if (attribute.type == cgltf_attribute_type_position)
				{
					positions = attribute.data;
				}
				else if (attribute.type == cgltf_attribute_type_normal)
				{
					normals = attribute.data;
				}
				else if (attribute.type == cgltf_attribute_type_texcoord && attribute.index == 0)
				{
					texCoords = attribute.data;
				}
				else if (attribute.type == cgltf_attribute_type_joints && attribute.index == 0)
				{
					joints = attribute.data;
				}
				else if (attribute.type == cgltf_attribute_type_weights && attribute.index == 0)
				{
					weights = attribute.data;
				}
			}
			if (positions == nullptr || positions->count == 0)
			{
				continue;
			}
			if (positions->count > std::numeric_limits<uint16_t>::max())
			{
				error = "a primitive has more than 65535 vertices";
				return std::nullopt;
			}
			ImportedPrimitive imported;
			imported.vertices.resize(positions->count);
			for (size_t v = 0; v < positions->count; ++v)
			{
				auto& vertex = imported.vertices[v];
				std::array<float, 3> position {};
				cgltf_accessor_read_float(positions, v, position.data(), 3);
				vertex.position = Mirrored(Transformed(world, position, 1.0f));
				if (normals != nullptr)
				{
					std::array<float, 3> normal {};
					cgltf_accessor_read_float(normals, v, normal.data(), 3);
					vertex.normal = Normalised(Mirrored(Transformed(world, normal, 0.0f)));
				}
				if (texCoords != nullptr)
				{
					cgltf_accessor_read_float(texCoords, v, vertex.texCoord.data(), 2);
				}
			}
			if (node.skin != nullptr && joints != nullptr)
			{
				imported.joints.assign(positions->count, k_ModSdkNoJoint);
				imported.secondJoints.assign(positions->count, k_ModSdkNoJoint);
				imported.secondShares.assign(positions->count, 0.0f);
				for (size_t v = 0; v < positions->count && v < joints->count; ++v)
				{
					std::array<cgltf_uint, 4> joint {};
					std::array<float, 4> weight {1.0f, 0.0f, 0.0f, 0.0f};
					cgltf_accessor_read_uint(joints, v, joint.data(), 4);
					if (weights != nullptr)
					{
						cgltf_accessor_read_float(weights, v, weight.data(), 4);
					}
					const auto strongest = static_cast<size_t>(std::distance(weight.begin(), std::ranges::max_element(weight)));
					if (weight.at(strongest) > 0.0f && joint.at(strongest) < skin->joints_count)
					{
						imported.joints[v] = static_cast<uint16_t>(joint.at(strongest));
						// the second strongest, another joint, with its share of the two's weight
						size_t second = strongest;
						for (size_t w = 0; w < weight.size(); ++w)
						{
							if (w != strongest && joint.at(w) != joint.at(strongest) && joint.at(w) < skin->joints_count &&
							    weight.at(w) > 0.0f && (second == strongest || weight.at(w) > weight.at(second)))
							{
								second = w;
							}
						}
						if (second != strongest)
						{
							imported.secondJoints[v] = static_cast<uint16_t>(joint.at(second));
							imported.secondShares[v] = weight.at(second) / (weight.at(strongest) + weight.at(second));
						}
					}
				}
			}
			imported.indices.resize(primitive.indices->count);
			for (size_t i = 0; i < primitive.indices->count; ++i)
			{
				imported.indices[i] = static_cast<uint16_t>(cgltf_accessor_read_index(primitive.indices, i));
			}
			// the mirror turns each triangle round: its corners in the other order face out again; a node that mirrors
			// them itself has turned them round already (glTF's rule), so they keep the file's order
			if (!Mirrors(world))
			{
				for (size_t i = 0; i + 2 < imported.indices.size(); i += 3)
				{
					std::swap(imported.indices[i + 1], imported.indices[i + 2]);
				}
			}
			if (normals == nullptr)
			{
				MakeSmoothNormals(imported.vertices, imported.indices);
			}
			if (const auto* material = primitive.material; material != nullptr)
			{
				imported.material = material->name != nullptr ? material->name : "";
				imported.alphaMode = AlphaModeOf(*material);
				imported.alphaCutoff = CutoffOf(*material);
				if (material->has_pbr_metallic_roughness)
				{
					const auto& pbr = material->pbr_metallic_roughness;
					imported.colour = ColourOf(pbr);
					if (pbr.base_color_texture.texture != nullptr)
					{
						imported.image =
						    ImageOf(*data, pbr.base_color_texture.texture->image, model, decoded).value_or(k_ModSdkNoImage);
					}
				}
			}
			// a double-sided material's triangles are seen from both sides: each also turned round with its corners'
			// normals the other way, so that the back is drawn and lit as the side it is (glTF's rule) while the draw
			// still culls the faces turned away
			if (primitive.material != nullptr && primitive.material->double_sided && !TwoSided(imported))
			{
				model.warnings.push_back(submesh.name + ": a double-sided primitive over 32767 vertices is one-sided");
			}
			submesh.primitives.push_back(std::move(imported));
		}
		if (!submesh.primitives.empty())
		{
			model.submeshes.push_back(std::move(submesh));
		}
	}
	if (model.submeshes.empty())
	{
		error = "it has no triangles";
		return std::nullopt;
	}
	ReadMaterials(*data, model, decoded);
	return model;
}

bool ApplyCatalog(ImportedModel& model, std::string_view catalog,
                  const std::function<std::optional<std::vector<uint8_t>>(std::string_view file)>& readFile, std::string& error)
{
	auto parsed = json::Parse(catalog, error);
	if (!parsed.has_value())
	{
		return false;
	}
	const auto* format = parsed->Member("format");
	const auto* version = parsed->Member("version");
	if (format == nullptr || format->TextOr("") != "bw-modular-catalog" || version == nullptr ||
	    version->kind != json::Value::Kind::Number || version->number != 1.0)
	{
		error = "not a bw-modular-catalog of version 1";
		return false;
	}
	if (const auto* objects = parsed->Member("objects"); objects != nullptr && objects->kind == json::Value::Kind::Array)
	{
		for (const auto& object : objects->items)
		{
			const auto* name = object.Member("name");
			if (name == nullptr || name->kind != json::Value::Kind::Text)
			{
				continue;
			}
			ImportedModel::Object made {.name = name->text};
			if (const auto* available = object.Member("available_materials"); available != nullptr)
			{
				for (const auto& material : available->items)
				{
					if (material.kind == json::Value::Kind::Text)
					{
						made.materials.push_back(material.text);
					}
				}
			}
			model.objects.push_back(std::move(made));
		}
	}
	const auto* images = parsed->Member("images");
	// each image file once
	std::vector<std::pair<std::string, uint32_t>> read;
	if (const auto* materials = parsed->Member("materials"); materials != nullptr)
	{
		for (const auto& [key, material] : materials->members)
		{
			const auto name = std::string(material.Member("name") != nullptr ? material.Member("name")->TextOr(key) : key);
			if (std::ranges::any_of(model.materials, [&name](const auto& own) { return own.name == name; }))
			{
				continue;
			}
			ImportedModel::Material made {.name = name};
			if (const auto* pbr = material.Member("pbr"); pbr != nullptr)
			{
				if (const auto* colour = pbr->Member("base_color"); colour != nullptr && colour->items.size() == 4)
				{
					for (size_t c = 0; c < 4; ++c)
					{
						made.colour.at(c) = static_cast<uint8_t>(
						    std::lround(std::clamp(static_cast<float>(colour->items[c].number), 0.0f, 1.0f) * 255.0f));
					}
				}
			}
			const auto* textures = material.Member("textures");
			const auto texture = textures != nullptr && !textures->items.empty() ? textures->items[0].TextOr("") : "";
			const auto* image = images != nullptr && !texture.empty() ? images->Member(texture) : nullptr;
			const auto file = image != nullptr && image->Member("file") != nullptr ? image->Member("file")->TextOr("") : "";
			if (!file.empty())
			{
				const auto known = std::ranges::find_if(read, [file](const auto& done) { return done.first == file; });
				if (known != read.end())
				{
					made.image = known->second;
				}
				else if (const auto bytes = readFile(file); bytes.has_value())
				{
					if (auto picture = DecodePng(*bytes); picture.has_value())
					{
						made.image = static_cast<uint32_t>(model.images.size());
						model.images.push_back(std::move(*picture));
						read.emplace_back(std::string(file), made.image);
					}
					else
					{
						model.warnings.push_back(std::string(file) + " is not a PNG image it reads");
					}
				}
				else
				{
					model.warnings.push_back(std::string(file) + " is not there");
				}
			}
			model.materials.push_back(std::move(made));
		}
	}
	if (const auto* warnings = parsed->Member("warnings"); warnings != nullptr)
	{
		for (const auto& warning : warnings->items)
		{
			if (warning.kind == json::Value::Kind::Text)
			{
				model.warnings.push_back("the catalog says: " + warning.text);
			}
		}
	}
	return true;
}

} // namespace mod_loader
