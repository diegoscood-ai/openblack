/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "AnimalTraits.h"

#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/geometric.hpp>

#include "ECS/AnimalAI.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/Registry.h"
#include "ECS/ToBeDeleted.h"
#include "Locator.h"

namespace openblack::ecs::animal_traits
{

std::optional<size_t> NearestWithin(glm::vec2 at, std::span<const glm::vec2> places, float distance)
{
	std::optional<size_t> nearest;
	float best = distance;
	for (size_t i = 0; i < places.size(); ++i)
	{
		const float d = glm::distance(at, places[i]);
		if (d <= best && (!nearest.has_value() || d < best))
		{
			nearest = i;
			best = d;
		}
	}
	return nearest;
}

void ProcessTraits(std::span<const mod_data::Variant> variants)
{
	if (!Locator::entitiesRegistry::has_value() || variants.empty())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	// the fearful things first: with none, no villager is looked at
	std::vector<std::pair<entt::entity, float>> fearful;
	registry.Each<const components::ModVariant, const components::Animal, const components::Transform>(
	    [&fearful, variants](entt::entity entity, const components::ModVariant& variant, const components::Animal& /*animal*/,
	                         const components::Transform& /*transform*/) {
		    if (variant.index < variants.size() && variants[variant.index].current)
		    {
			    if (const auto distance = mod_data::FleeDistanceOf(variants[variant.index]); distance.has_value())
			    {
				    fearful.emplace_back(entity, *distance);
			    }
		    }
	    });
	if (fearful.empty())
	{
		return;
	}
	std::vector<entt::entity> villagers;
	std::vector<glm::vec2> places;
	registry.Each<const components::Villager, const components::Transform>(
	    [&villagers, &places](entt::entity villager, const components::Villager& /*data*/,
	                          const components::Transform& transform) {
		    if (ecs::IsAvailable(villager))
		    {
			    villagers.push_back(villager);
			    places.emplace_back(transform.position.x, transform.position.z);
		    }
	    });
	for (const auto& [animal, distance] : fearful)
	{
		const auto& position = registry.Get<const components::Transform>(animal).position;
		if (const auto nearest = NearestWithin({position.x, position.z}, places, distance); nearest.has_value())
		{
			static_cast<void>(animal_ai::FleeFromThing(animal, villagers[*nearest]));
		}
	}
}

} // namespace openblack::ecs::animal_traits
