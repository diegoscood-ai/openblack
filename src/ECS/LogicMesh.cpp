/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "LogicMesh.h"

#include "3D/L3DMesh.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs
{

entt::id_type LogicMeshOf(entt::id_type mesh, std::optional<entt::id_type> replacement, bool loaded) noexcept
{
	return replacement.has_value() && loaded ? *replacement : mesh;
}

entt::id_type LogicMeshId(entt::id_type mesh)
{
	if (!Locator::modScripts::has_value())
	{
		return mesh;
	}
	const auto replacement = Locator::modScripts::value().LogicMesh(mesh);
	const bool loaded = replacement.has_value() && Locator::resources::has_value() &&
	                    Locator::resources::value().GetMeshes().Contains(*replacement);
	return LogicMeshOf(mesh, replacement, loaded);
}

} // namespace openblack::ecs
