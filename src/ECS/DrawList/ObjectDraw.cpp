/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectDraw.h"

#include <cassert>

#include "3D/AffineMatrix.h"
#include "3D/L3DMesh.h"
#include "3D/ObjectMatrix.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBodyPlacement.h"
#include "ECS/Components/DontDraw.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/FireFlyObject.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/LastDrawnMatrix.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ObjectMatrix.h"
#include "ECS/Components/PuzzleTotem.h"
#include "ECS/Components/TownDesireFlag.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/MobileDrawing.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/ObjectPlacement.h"
#include "ECS/Registry.h"
#include "ECS/SnowLevels.h"
#include "ECS/Systems/FieldSystemInterface.h"
#include "Locator.h"
#include "Resources/ResourcesInterface.h"

namespace openblack::ecs::draw_list
{

OnScreenInputs OnScreenInputsFrom(const object_placement::Placed& placed, const AxisAlignedBoundingBox& box, bool dontDraw)
{
	const glm::vec3 centre = affine::BoxCentreThroughObject(affine::FromModel(placed.cells), box.Center());
	return {
	    .boxCentreWorld = centre,
	    .origin = glm::vec3(placed.cells[3]),
	    // the placement's one scale times the mesh's half diagonal, as the field of view's test takes it
	    .radius = placed.scale * object::HalfDiagonal(object::HalfExtents(box)),
	    .dontDraw = dontDraw,
	};
}

std::optional<OnScreenInputs> OnScreenInputsOf(const Registry& registry, entt::entity object)
{
	const auto* transform = registry.TryGet<const components::Transform>(object);
	const auto* mesh = registry.TryGet<const components::Mesh>(object);
	if (transform == nullptr || mesh == nullptr || !Locator::resources::has_value())
	{
		return std::nullopt;
	}
	auto& meshes = Locator::resources::value().GetMeshes();
	if (!meshes.Contains(mesh->id))
	{
		return std::nullopt;
	}
	// a bird tests the screen with the matrix its draw rolls by its bank, for the draw alone
	auto placed = object_placement::Of(registry, object);
	if (const auto banked = BankedForItsDraw(registry, object); banked.has_value())
	{
		placed.cells = *banked;
	}
	return OnScreenInputsFrom(placed, meshes.Handle(mesh->id)->GetBoundingBox(), registry.AllOf<components::DontDraw>(object));
}

template <typename Component>
const Component* OnScreenLookups::Get(entt::entity object, size_t slot) const
{
	auto& storage = _storages.at(slot);
	if (storage == nullptr)
	{
		storage = _registry.StorageIfAny<Component>();
	}
	const auto* found = Registry::TryGetIn<Component>(storage, object);
	assert(found == _registry.TryGet<const Component>(object));
	return found;
}

template <typename Component>
bool OnScreenLookups::Has(entt::entity object, size_t slot) const
{
	auto& storage = _storages.at(slot);
	if (storage == nullptr)
	{
		storage = _registry.StorageIfAny<Component>();
	}
	const bool has = storage != nullptr && storage->contains(object);
	assert(has == _registry.AllOf<Component>(object));
	return has;
}

template <typename Component>
const entt::sparse_set* DrawKindLookups::Storage(size_t slot) const
{
	auto& storage = _storages.at(slot);
	if (storage == nullptr)
	{
		storage = _registry.StorageIfAny<Component>();
	}
	return storage;
}

template <typename Component>
bool DrawKindLookups::Has(entt::entity object, size_t slot) const
{
	const auto* storage = Storage<Component>(slot);
	const bool has = storage != nullptr && storage->contains(object);
	assert(has == _registry.AllOf<Component>(object));
	return has;
}

bool DrawKindLookups::IsFireFly(entt::entity object) const
{
	return Has<components::FireFlyObject>(object, 0);
}

bool DrawKindLookups::IsDesireFlag(entt::entity object) const
{
	return Has<components::TownDesireFlag>(object, 1);
}

const components::PuzzleTotem* DrawKindLookups::TotemOf(entt::entity object) const
{
	const auto* found = Registry::TryGetIn<components::PuzzleTotem>(Storage<components::PuzzleTotem>(2), object);
	assert(found == _registry.TryGet<const components::PuzzleTotem>(object));
	return found;
}

bool DrawKindLookups::IsCreature(entt::entity object) const
{
	return Has<components::Creature>(object, 3);
}

bool DrawKindLookups::IsMobile(entt::entity object) const
{
	return Has<components::Villager>(object, 4) || Has<components::Animal>(object, 5);
}

bool DrawKindLookups::IsFragment(entt::entity object) const
{
	return Has<components::Fragment>(object, 6);
}

std::optional<OnScreenInputs> OnScreenLookups::Of(entt::entity object) const
{
	// the same reads as OnScreenInputsOf's, in its order
	const auto* transform = Get<components::Transform>(object, 0);
	const auto* mesh = Get<components::Mesh>(object, 1);
	if (transform == nullptr || mesh == nullptr || !Locator::resources::has_value())
	{
		return std::nullopt;
	}
	// one lookup of the mesh (an empty handle when the cache does not hold it)
	const auto model = Locator::resources::value().GetMeshes().Handle(mesh->id);
	if (!model)
	{
		return std::nullopt;
	}
	// object_placement::Of: a creature's body placement, the hand's pose, the matrix its last draw left, its own
	object_placement::Placed placed {};
	if (const auto* body = Get<components::CreatureBodyPlacement>(object, 2); body != nullptr)
	{
		placed = {body->cells, body->scale};
	}
	else if (Has<components::HandDrawPose>(object, 3))
	{
		placed = object_placement::Of(_registry, object);
	}
	else if (const auto* drawn = Get<components::LastDrawnMatrix>(object, 4); drawn != nullptr)
	{
		placed = {glm::mat4(drawn->cells), drawn->scale};
	}
	else
	{
		placed = object_placement::OwnOf(_registry, object, *transform, Get<components::ObjectMatrix>(object, 5));
	}
	// a bird's banked matrix (BankedForItsDraw reads only an animal's)
	if (Has<components::Animal>(object, 6))
	{
		if (const auto banked = BankedForItsDraw(_registry, object); banked.has_value())
		{
			placed.cells = *banked;
		}
	}
	return OnScreenInputsFrom(placed, model->GetBoundingBox(), Has<components::DontDraw>(object, 7));
}

bool DrawOnScreen(const std::optional<OnScreenInputs>& inputs, const OnScreenView& view)
{
	return !inputs.has_value() || OnScreen(*inputs, view);
}

std::optional<bool> DrawField(const Registry& registry, systems::FieldSystemInterface& fields, entt::entity object,
                              uint32_t frameGameMs, const OnScreenView& view)
{
	if (!registry.AllOf<components::Field>(object))
	{
		return std::nullopt;
	}
	if (!fields.Draw(object, frameGameMs))
	{
		return true;
	}
	// a crop that shows takes its step of the snow where it stands
	snow_levels::Drawn(object, frameGameMs);
	// the crop is queued with its matrix risen by the sink, so its screen test is made there
	auto inputs = OnScreenInputsOf(registry, object);
	if (inputs.has_value())
	{
		const float rise = registry.Get<const components::Field>(object).drawnRise;
		inputs->boxCentreWorld.y += rise;
		inputs->origin.y += rise;
	}
	return DrawOnScreen(inputs, view);
}

} // namespace openblack::ecs::draw_list
