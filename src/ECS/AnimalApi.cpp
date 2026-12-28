/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <optional>
#include <vector>

#include "Common/GameDistance.h"
#include "ECS/AnimalAIDetail.h"
#include "ECS/AnimalAnimations.h"
#include "ECS/Archetypes/AnimalArchetype.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/Transform.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/Registry.h"
#include "ECS/ToBeDeleted.h"
#include "ECS/WalkArrival.h"
#include "InfoConstants.h"
#include "Locator.h"

/// The animals' functions the spells and scripts use (ECS/AnimalAI.h).
namespace openblack::ecs::animal_ai
{
using components::Alpha;
using components::Animal;
using components::AnimalBrain;
using components::Transform;

entt::entity CreateAnimal(const glm::vec3& position, AnimalInfo type, entt::entity flock, uint32_t age, int32_t player)
{
	const auto entity = archetypes::AnimalArchetype::Create(position, type, entt::null, flock, age);
	if (entity != entt::null)
	{
		Locator::entitiesRegistry::value().Get<Animal>(entity).player = player;
	}
	return entity;
}

void MoveTo(entt::entity entity, glm::vec2 position, float altitude, AnimalState final)
{
	auto* brain = detail::BrainOf(entity);
	if (brain == nullptr)
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto& animal = registry.Get<Animal>(entity);
	detail::Context ctx {entity, animal, *brain, registry.Get<Transform>(entity), detail::InfoOf(entity)};
	brain->goalAltitude = altitude;
	detail::SetupMoveToPos(ctx, position, final);
}

std::optional<wall_hug::TrialCopy> TrialCopyOf(entt::entity animal)
{
	auto* brain = detail::BrainOf(animal);
	if (brain == nullptr)
	{
		return std::nullopt;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto& data = registry.Get<Animal>(animal);
	const detail::Context ctx {animal, data, *brain, registry.Get<Transform>(animal), detail::InfoOf(animal)};
	return detail::TrialCopyOf(ctx);
}

void TurnRoundAfterTrial(entt::entity animal)
{
	if (auto* brain = detail::BrainOf(animal); brain != nullptr)
	{
		auto& registry = Locator::entitiesRegistry::value();
		auto& data = registry.Get<Animal>(animal);
		detail::Context ctx {animal, data, *brain, registry.Get<Transform>(animal), detail::InfoOf(animal)};
		detail::TurnRoundAfterTrial(ctx);
	}
}

void FaceAlongCircleAfterTrial(entt::entity animal)
{
	if (auto* brain = detail::BrainOf(animal); brain != nullptr)
	{
		auto& registry = Locator::entitiesRegistry::value();
		auto& data = registry.Get<Animal>(animal);
		detail::Context ctx {animal, data, *brain, registry.Get<Transform>(animal), detail::InfoOf(animal)};
		detail::FaceAlongCircleAfterTrial(ctx);
	}
}

void SetState(entt::entity entity, AnimalState state)
{
	if (auto* brain = detail::BrainOf(entity); brain != nullptr)
	{
		detail::SetTopState(entity, *brain, state);
	}
}

void SetStateRaw(entt::entity entity, AnimalState state)
{
	if (auto* brain = detail::BrainOf(entity); brain != nullptr)
	{
		brain->topState = static_cast<uint8_t>(state);
		brain->turnsSinceStateChange = 0;
	}
}

void SetFinalDestination(entt::entity entity, glm::vec2 position)
{
	if (auto* brain = detail::BrainOf(entity); brain != nullptr)
	{
		const auto units = map_coords::FromMetres(position);
		brain->finalDestination = {units.x, units.z};
	}
}

std::optional<map_coords::MapCoords> DestinationUnits(entt::entity entity)
{
	const auto* brain = detail::BrainOf(entity);
	if (brain == nullptr)
	{
		return std::nullopt;
	}
	// the saved or set whole units while the goal is still theirs, else its metres'
	if (const auto& at = brain->goalUnitsAt;
	    at.has_value() && std::bit_cast<uint64_t>(*at) == std::bit_cast<uint64_t>(brain->goal))
	{
		return map_coords::MapCoords {.x = brain->goalUnits.x, .z = brain->goalUnits.y, .altitude = brain->goalAltitude};
	}
	auto coords = map_coords::FromMetres(brain->goal);
	coords.altitude = brain->goalAltitude;
	return coords;
}

std::optional<glm::vec3> Destination(entt::entity entity)
{
	const auto* brain = detail::BrainOf(entity);
	if (brain == nullptr)
	{
		return std::nullopt;
	}
	return glm::vec3(brain->goal.x, brain->goalAltitude, brain->goal.y);
}

void SetSpeedInMetresPerSecond(entt::entity entity, float metresPerSecond)
{
	SetSpeedInMetres(entity, metresPerSecond / 10.0f);
}

uint16_t GameAngle(entt::entity entity)
{
	const auto* brain = detail::BrainOf(entity);
	return brain != nullptr ? brain->angle : uint16_t {0};
}

void TurnTowards(entt::entity entity, uint16_t angle)
{
	auto* brain = detail::BrainOf(entity);
	if (brain == nullptr)
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto& animal = registry.Get<Animal>(entity);
	detail::Context ctx {entity, animal, *brain, registry.Get<Transform>(entity), detail::InfoOf(entity)};
	// the turning circle is measured to the target it has, else to its goal
	const auto at = object::MapCoordsOf(entity);
	const auto towards = brain->target != entt::null && registry.Valid(brain->target) ? object::MapCoordsOf(brain->target)
	                                                                                  : map_coords::FromMetres(brain->goal);
	detail::SetTowardsAngle(ctx, angle, game_math::GetDistanceInMetres(at, towards));
	detail::FaceAngle(ctx.transform, brain->angle);
	registry.SetDirty();
}

bool AreWeThere(entt::entity entity, float extra)
{
	const auto* brain = detail::BrainOf(entity);
	if (brain == nullptr)
	{
		return false;
	}
	return walk_arrival::AreWeThere(object::MapCoordsOf(entity), map_coords::FromMetres(brain->goal), brain->speed, extra);
}

void SetSpeciesDying(AnimalInfo type, SpeciesDying dying)
{
	detail::Shared().SetSpeciesDying(static_cast<size_t>(type), std::move(dying));
}

void Kill(entt::entity entity)
{
	if (auto* brain = detail::BrainOf(entity); brain != nullptr)
	{
		detail::SetDying(entity, *brain);
	}
}

void Remove(entt::entity entity)
{
	if (ecs::IsAvailable(entity))
	{
		detail::Delete(entity);
	}
}

bool IsFlyingSpecies(AnimalInfo type)
{
	return detail::IsBird(type);
}

bool IsDoveClass(AnimalInfo type)
{
	return IsFlyingSpecies(type) || type == AnimalInfo::Vulture;
}

void SetAlpha(entt::entity entity, float alpha)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (!registry.Valid(entity))
	{
		return;
	}
	if (alpha >= 1.0f)
	{
		registry.Remove<Alpha>(entity);
	}
	else
	{
		registry.AssignOrReplace<Alpha>(entity, alpha);
	}
	registry.SetDirty(entity);
}

} // namespace openblack::ecs::animal_ai
