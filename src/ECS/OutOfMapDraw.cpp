/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "OutOfMapDraw.h"

#include <algorithm>
#include <span>

#include "ECS/Components/CarriedByTornado.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/HandDrawPose.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/OneOffSpellSeed.h"
#include "ECS/Components/ParticleDrawnMatrix.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Components/Tree.h"
#include "ECS/Registry.h"
#include "ECS/SuperVillager.h"

namespace openblack::ecs::out_of_map_draw
{

Colours ColoursOf(const Object& object) noexcept
{
	if (!object.outOfMap || object.ownDraw)
	{
		return Colours::OwnDraw;
	}
	// a pot or a pile tests the poison first, and only without a fire; every other object (and a pot otherwise) the fire
	if (object.pot && object.poisoned && !object.burning)
	{
		return Colours::Poisoned;
	}
	return object.burning ? Colours::Burning : Colours::LandLight;
}

bool DrawnOutOfMap(const Registry& registry, entt::entity entity, bool computerHeld)
{
	return DrawnOutOfMap(Storages::Of(registry), entity, computerHeld);
}

bool HasItsOwnDraw(const Registry& registry, entt::entity entity)
{
	return HasItsOwnDraw(Storages::Of(registry), entity);
}

Storages Storages::Of(const Registry& registry)
{
	return {
	    .outOfMap = {registry.StorageIfAny<components::HandDrawPose>(), registry.StorageIfAny<components::PhysicsDrawPose>(),
	                 registry.StorageIfAny<components::HeldByCreature>(), registry.StorageIfAny<components::CarriedByTornado>(),
	                 registry.StorageIfAny<components::ParticleDrawnMatrix>()},
	    .ownDraw = {registry.StorageIfAny<components::Tree>(), registry.StorageIfAny<components::SpellSeed>(),
	                registry.StorageIfAny<components::OneOffSpellSeed>(), registry.StorageIfAny<components::Creature>(),
	                registry.StorageIfAny<components::SuperVillager>(), registry.StorageIfAny<components::MagicShield>()},
	};
}

namespace
{
[[nodiscard]] bool InAny(std::span<const entt::sparse_set* const> storages, entt::entity entity)
{
	return std::ranges::any_of(storages,
	                           [entity](const entt::sparse_set* storage) { return Registry::Contains(storage, entity); });
}
} // namespace

bool DrawnOutOfMap(const Storages& storages, entt::entity entity, bool computerHeld)
{
	return computerHeld || InAny(storages.outOfMap, entity);
}

bool HasItsOwnDraw(const Storages& storages, entt::entity entity)
{
	return InAny(storages.ownDraw, entity);
}

} // namespace openblack::ecs::out_of_map_draw
