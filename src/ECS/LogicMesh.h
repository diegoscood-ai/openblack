/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>

#include <entt/core/fwd.hpp>

/// The mesh the game's logic reads for a thing of a mesh (docs/wiki/sdk/models.md#own-collision): its own, or a mod's
/// model that replaces it with its own collision, whose physics and the hand's pick then follow the model. Without
/// mods, or without such a replacement, it is the thing's own mesh
namespace openblack::ecs
{

/// The pure rule: the replacement's mesh when one is given (and loaded into the cache), else the thing's own
[[nodiscard]] entt::id_type LogicMeshOf(entt::id_type mesh, std::optional<entt::id_type> replacement, bool loaded) noexcept;

/// The mesh the logic reads for `mesh`, through the mods' scripts and the mesh cache
[[nodiscard]] entt::id_type LogicMeshId(entt::id_type mesh);

} // namespace openblack::ecs
