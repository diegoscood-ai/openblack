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

#include <optional>

#include "ECS/Components/DetailMesh.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/Mesh.h"
#include "Visual/DetailLevel.h"

/// The model an entity's model passes draw. One choice for both the draw layout, which makes a range per drawn model,
/// and the rows written every frame into those ranges, so that each row finds its range. Pure: values only.
namespace openblack::ecs::drawn_mesh
{

/// The drawn model: a partly built building's (components::DrawMesh) when it has one; else, at the top detail level,
/// the high mesh of a villager, an animal or a bird (components::DetailMesh), with the sub-meshes of its Mesh; else
/// its Mesh
[[nodiscard]] constexpr components::Mesh Of(const components::DrawMesh* draw, const components::Mesh& mesh,
                                            const components::DetailMesh* detail, uint8_t detailLevel)
{
	if (draw != nullptr)
	{
		return {draw->id, draw->submeshId, draw->bbSubmeshId};
	}
	if (detail != nullptr && graphics::detail_level::DrawsHighMeshes(detailLevel))
	{
		return {detail->high, mesh.submeshId, mesh.bbSubmeshId};
	}
	return mesh;
}

/// A mod's building variant's model in place of its base's (components::ModVariant): only where the building is drawn
/// whole with its own mesh, so a partly built or broken one keeps the game's mesh for that state
[[nodiscard]] constexpr entt::id_type VariantLook(entt::id_type drawn, entt::id_type own, std::optional<entt::id_type> variant)
{
	return variant.has_value() && drawn == own ? *variant : drawn;
}

} // namespace openblack::ecs::drawn_mesh
