/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec3.hpp>

#include "ModSdk/ModSdkModel.h"

/// A mod's model that replaces one of the original's meshes (serapeum_library.models, docs/wiki/sdk/models.md), checked
/// before it is used: its parts' names, its physics part, its pictures and its size against the original's. Pure,
/// tested with made models
namespace openblack::mod_model
{

/// Where the replacement's collision comes from: the original mesh's (the replacement then changes only the look), or
/// the model's own physics part (it changes play)
enum class Collision : uint8_t
{
	Original,
	Own,
};

/// A part's name by the modders' rule: `BW_sNN_pMM` a part MM of the original's submesh NN, `BW_phys` or `BW_sNN_phys`
/// the physics part; nothing for another name
struct PartName
{
	bool physics {false};
	std::optional<uint32_t> submesh;
	uint32_t part {0};

	bool operator==(const PartName&) const = default;
};
[[nodiscard]] std::optional<PartName> PartNameOf(std::string_view name);

/// What the check needs of the original mesh
struct OriginalShape
{
	uint32_t submeshes {0};
	uint32_t triangles {0};
	uint32_t bones {0};
	glm::vec3 extent {0.0f};
};

/// A finding: an error refuses the replacement (the original draws on), a warning only says it
struct Finding
{
	bool error {false};
	std::string text;

	bool operator==(const Finding&) const = default;
};

/// The model's findings, each its part's or picture's name first:
/// errors: a part not named by the rule; a part of a submesh the original lacks; with its own collision, no physics
/// part, a physics part with no triangles or not closed; a picture missing or with a side not a power of two from 64
/// to 4096. Warnings: more than 4 times the original's triangles, a joint naming no bone of the original's, more than
/// twice its size along an axis
[[nodiscard]] std::vector<Finding> Check(const ModSdkModel& model, const OriginalShape& original, Collision collision);

/// The edges of a part's triangles that only one triangle has, its vertices taken by their positions (a closed
/// surface has none)
[[nodiscard]] size_t OpenEdges(const ModSdkSubmesh& submesh);

} // namespace openblack::mod_model
