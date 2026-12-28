/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FeatureBuild.h"

#include <cstdlib>

#include <algorithm>
#include <exception>
#include <string>
#include <vector>

#include <entt/core/hashed_string.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <spdlog/spdlog.h>

#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/ObjectMatrix.h"
#include "ECS/Archetypes/FeatureArchetype.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Feature.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/Transform.h"
#include "ECS/LandPrintMarks.h"
#include "ECS/Physics/PartialBuild.h"
#include "ECS/Registry.h"
#include "Enums.h"
#include "Locator.h"
#include "Resources/Loaders.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs::feature_build
{
namespace
{
using namespace components;

void EraseMesh(entt::id_type id)
{
	auto& meshes = Locator::resources::value().GetMeshes();
	if (id != 0 && meshes.Contains(id))
	{
		meshes.Erase(id);
	}
}

/// entt's on_destroy<Feature>: its partly built model out of the mesh cache. The model is the Feature's alone (a
/// generated name of its own, drawn only by its own Mesh), so nothing else draws it; its intact model, shared with every
/// Feature of its kind, stays. The component is still there during the signal
void OnFeatureDestroyed(entt::registry& registry, entt::entity entity)
{
	const auto& feature = registry.get<Feature>(entity);
	// (openblack, guard) a reset after the resources have gone (shutdown)
	if (feature.builtMesh != 0 && feature.builtMesh != feature.intactMesh && Locator::resources::has_value())
	{
		EraseMesh(feature.builtMesh);
	}
}

/// The model the Feature shows for its percentage
void Redraw(entt::entity entity, Feature& feature)
{
	auto& registry = Locator::entitiesRegistry::value();
	auto& meshes = Locator::resources::value().GetMeshes();
	auto* mesh = registry.TryGet<Mesh>(entity);
	if (feature.intactMesh == 0 && mesh != nullptr)
	{
		feature.intactMesh = mesh->id;
	}
	// drawn as a building: the dry dock while not built (percentage below 1)
	const bool drawBuilding = feature.type == FeatureInfo::ArkDryDock && feature.percentBuilt < 1.0f;
	const float percent = feature.percentBuilt; // min(percent built, 1)
	const auto old = feature.builtMesh;
	feature.builtMesh = 0;
	entt::id_type shown = feature.intactMesh;
	if (drawBuilding)
	{
		shown = 0; // nothing at 0
		// made again in place of the one it drew last (`old`), so the draw keeps its range and refills
		feature.builtMesh = physics::PartialBuild::BuildMesh(entity, feature.intactMesh, percent, "feature-built", {}, old);
		shown = feature.builtMesh;
	}
	if (shown == 0)
	{
		registry.Remove<Mesh>(entity);
	}
	else if (mesh != nullptr)
	{
		if (mesh->id != shown)
		{
			// drawn with another mesh: the draw lists are made again (a refill would find no range of it)
			registry.SetLayoutDirty();
		}
		mesh->id = registry.Placed(entity, shown);
		mesh->submeshId = shown != feature.intactMesh && meshes.Handle(shown)->GetNumSubMeshes() > 1 ? static_cast<int8_t>(-1)
		                                                                                             : static_cast<int8_t>(0);
	}
	else
	{
		registry.Assign<Mesh>(entity, shown, static_cast<int8_t>(0), static_cast<int8_t>(1));
	}
	if (old != feature.builtMesh)
	{
		EraseMesh(old);
	}
	registry.SetDirty();
}
} // namespace

std::optional<float> GetBuiltPercentage(entt::entity entity)
{
	const auto& registry = Locator::entitiesRegistry::value();
	if (const auto* feature = registry.TryGet<const Feature>(entity); feature != nullptr)
	{
		return feature->percentBuilt;
	}
	// a mobile static: 0 as it is made, or what a script set
	if (registry.AllOf<MobileStatic>(entity))
	{
		const auto* built = registry.TryGet<const StaticBuiltPercentage>(entity);
		return built != nullptr ? built->percent : 0.0f;
	}
	if (registry.AnyOf<Abode>(entity))
	{
		return std::nullopt; // a multi-map fixed object whose percentage openblack does not keep
	}
	return 1.0f; // not a multi-map fixed object
}

bool SetBuiltPercentage(entt::entity entity, float value)
{
	auto& registry = Locator::entitiesRegistry::value();
	// the value, 0 when negative or no number; >= 1 -> built (1)
	const float percent = value >= 0.0f ? value : 0.0f;
	if (registry.AllOf<MobileStatic>(entity))
	{
		// a static has no town and is not civic: being built only marks the blocks under it to be painted again
		auto& built = registry.AssignOrReplaceState<StaticBuiltPercentage>(entity, percent);
		if (built.percent >= 1.0f)
		{
			built.percent = 1.0f;
			land_print_marks::MarkBlocksUnder(entity);
		}
		return true;
	}
	auto* feature = registry.TryGet<Feature>(entity);
	if (feature == nullptr)
	{
		return false;
	}
	feature->percentBuilt = percent;
	if (feature->percentBuilt >= 1.0f)
	{
		feature->percentBuilt = 1.0f;
		// built: its static shadow on, and the blocks under it baked again
		if (!feature->shadowOnTexture)
		{
			feature->shadowOnTexture = true;
			land_print_marks::MarkBlocksUnder(entity);
		}
	}
	Redraw(entity, *feature);
	SPDLOG_LOGGER_DEBUG(spdlog::get("scripting"), "Feature {} built percentage {:.2f}", static_cast<int>(feature->type),
	                    feature->percentBuilt);
	return true;
}

void ConnectBuiltMeshListener()
{
	Locator::entitiesRegistry::value().OnDestroy<Feature>().connect<&OnFeatureDestroyed>();
}

void RunDebugHook()
{
	const char* test = std::getenv("OPENBLACK_TEST_BUILT_PERCENTAGE");
	if (test == nullptr || !Locator::terrainSystem::has_value())
	{
		return;
	}
	// TheMissionaries: GArk = CREATE(3 = Feature, 69 = ArkDryDock, (1881.083, 8.1316, 3154.109)), then BUILT_PERCENTAGE
	const glm::vec2 at(1881.083f, 3154.109f);
	const glm::vec3 position(at.x, Locator::terrainSystem::value().GetHeightAt(at), at.y);
	const auto dock = archetypes::FeatureArchetype::Create(position, FeatureInfo::ArkDryDock, 0.0f, 1.0f);
	SetBuiltPercentage(dock, static_cast<float>(std::atof(test)));
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Built percentage test: ArkDryDock at {:.3f}", *GetBuiltPercentage(dock));
}

} // namespace openblack::ecs::feature_build
