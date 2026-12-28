/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModModelCheck.h"

#include <charconv>

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <map>
#include <utility>

#include <glm/common.hpp>

#include "ModModel.h"

namespace openblack::mod_model
{
namespace
{
/// Two decimal digits at the start of `text`, taken off it
std::optional<uint32_t> TwoDigits(std::string_view& text)
{
	if (text.size() < 2 || !std::ranges::all_of(text.substr(0, 2), [](char c) { return c >= '0' && c <= '9'; }))
	{
		return std::nullopt;
	}
	uint32_t value = 0;
	std::from_chars(text.data(), text.data() + 2, value);
	text.remove_prefix(2);
	return value;
}

bool PowerSide(uint32_t side)
{
	constexpr uint32_t k_Least = 64;
	constexpr uint32_t k_Most = 4096;
	return side >= k_Least && side <= k_Most && std::has_single_bit(side);
}
} // namespace

std::optional<PartName> PartNameOf(std::string_view name)
{
	if (name == "BW_phys")
	{
		return PartName {.physics = true};
	}
	if (!name.starts_with("BW_s"))
	{
		return std::nullopt;
	}
	name.remove_prefix(4);
	const auto submesh = TwoDigits(name);
	if (!submesh.has_value())
	{
		return std::nullopt;
	}
	if (name == "_phys")
	{
		return PartName {.physics = true, .submesh = submesh};
	}
	if (!name.starts_with("_p"))
	{
		return std::nullopt;
	}
	name.remove_prefix(2);
	const auto part = TwoDigits(name);
	if (!part.has_value() || !name.empty())
	{
		return std::nullopt;
	}
	return PartName {.submesh = submesh, .part = *part};
}

size_t OpenEdges(const ModSdkSubmesh& submesh)
{
	// each position its number, so a seam's split vertices are one; then each undirected edge's count
	std::map<std::array<float, 3>, uint32_t> numbers;
	std::map<std::pair<uint32_t, uint32_t>, uint32_t> edges;
	for (uint32_t p = 0; p < submesh.primitiveCount; ++p)
	{
		const auto& primitive = submesh.primitives[p];
		const auto numberOf = [&](uint16_t index) {
			return numbers.try_emplace(primitive.vertices[index].position, static_cast<uint32_t>(numbers.size())).first->second;
		};
		for (uint32_t i = 0; i + 2 < primitive.indexCount; i += 3)
		{
			const std::array corners {numberOf(primitive.indices[i]), numberOf(primitive.indices[i + 1]),
			                          numberOf(primitive.indices[i + 2])};
			for (size_t e = 0; e < 3; ++e)
			{
				const auto a = corners.at(e);
				const auto b = corners.at((e + 1) % 3);
				++edges[std::minmax(a, b)];
			}
		}
	}
	return static_cast<size_t>(std::ranges::count_if(edges, [](const auto& edge) { return edge.second == 1; }));
}

std::vector<Finding> Check(const ModSdkModel& model, const OriginalShape& original, Collision collision)
{
	std::vector<Finding> found;
	const auto error = [&found](std::string text) { found.push_back({.error = true, .text = std::move(text)}); };
	const auto warning = [&found](std::string text) { found.push_back({.error = false, .text = std::move(text)}); };
	bool physics = false;
	uint32_t triangles = 0;
	glm::vec3 least(std::numeric_limits<float>::max());
	glm::vec3 most(std::numeric_limits<float>::lowest());
	for (uint32_t s = 0; s < model.submeshCount; ++s)
	{
		const auto& submesh = model.submeshes[s];
		const std::string name = submesh.name != nullptr ? submesh.name : "";
		const auto part = PartNameOf(name);
		if (!part.has_value())
		{
			error(name + ": a part is named BW_sNN_pMM (a part MM of the original's submesh NN), the physics BW_phys");
			continue;
		}
		if (part->submesh.has_value() && *part->submesh >= original.submeshes)
		{
			error(name + ": the original has " + std::to_string(original.submeshes) + " submeshes, not " +
			      std::to_string(*part->submesh + 1));
		}
		uint32_t own = 0;
		for (uint32_t p = 0; p < submesh.primitiveCount; ++p)
		{
			const auto& primitive = submesh.primitives[p];
			own += primitive.indexCount / 3;
			if (primitive.image != k_ModSdkNoImage && primitive.image >= model.imageCount)
			{
				error(name + ": its picture " + std::to_string(primitive.image) + " is missing");
			}
			for (uint32_t v = 0; !part->physics && v < primitive.vertexCount; ++v)
			{
				const auto& at = primitive.vertices[v].position;
				least = glm::min(least, glm::vec3(at[0], at[1], at[2]));
				most = glm::max(most, glm::vec3(at[0], at[1], at[2]));
			}
		}
		if (part->physics)
		{
			physics = true;
			if (own == 0)
			{
				error(name + ": the physics part has no triangles");
			}
			else if (const auto open = OpenEdges(submesh); open > 0)
			{
				error(name + ": the physics part is not closed (" + std::to_string(open) + " open edges)");
			}
		}
		else
		{
			triangles += own;
		}
	}
	if (collision == Collision::Own && !physics)
	{
		error("collision = \"own\", but the model has no physics part (BW_phys)");
	}
	for (uint32_t i = 0; i < model.imageCount; ++i)
	{
		const auto& image = model.images[i];
		if (!PowerSide(image.width) || !PowerSide(image.height))
		{
			error("picture " + std::to_string(i) + " is " + std::to_string(image.width) + " x " + std::to_string(image.height) +
			      ": each side is a power of two, 64 to 4096");
		}
	}
	constexpr uint32_t k_MostTriangles = 4;
	if (original.triangles > 0 && triangles > k_MostTriangles * original.triangles)
	{
		warning("it has " + std::to_string(triangles) + " triangles, more than 4 times the original's " +
		        std::to_string(original.triangles));
	}
	for (uint32_t j = 0; j < model.jointCount; ++j)
	{
		const std::string joint = model.jointNames[j] != nullptr ? model.jointNames[j] : "";
		if (const auto bone = BoneOfJoint(joint); !bone.has_value() || *bone >= original.bones)
		{
			warning(joint + ": names no bone of the original's (" + std::to_string(original.bones) +
			        "); its vertices go to the first");
		}
	}
	constexpr float k_MostSize = 2.0f;
	const auto extent = most - least;
	for (int axis = 0; axis < 3 && triangles > 0; ++axis)
	{
		if (original.extent[axis] > 0.0f && extent[axis] > k_MostSize * original.extent[axis])
		{
			warning("it is more than twice the original's size along " + std::string(1, "xyz"[axis]));
			break;
		}
	}
	return found;
}

} // namespace openblack::mod_model
