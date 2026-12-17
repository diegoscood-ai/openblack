/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "AnimalTraits.h"

#include <cmath>

#include <algorithm>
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

uint64_t PlacesGrid::KeyOf(int64_t x, int64_t z)
{
	return (static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32U) | static_cast<uint64_t>(static_cast<uint32_t>(z));
}

PlacesGrid::PlacesGrid(std::span<const glm::vec2> places)
    : _places(places)
{
	_filed.reserve(places.size());
	for (size_t i = 0; i < places.size(); ++i)
	{
		if (!std::isfinite(places[i].x) || !std::isfinite(places[i].y))
		{
			continue;
		}
		const auto x = static_cast<int64_t>(std::floor(places[i].x / k_PlacesSquare));
		const auto z = static_cast<int64_t>(std::floor(places[i].y / k_PlacesSquare));
		_filed.push_back({.square = KeyOf(x, z), .index = i});
	}
	std::ranges::sort(
	    _filed, [](const Filed& a, const Filed& b) { return a.square != b.square ? a.square < b.square : a.index < b.index; });
}

std::optional<size_t> PlacesGrid::NearestWithin(glm::vec2 at, float distance) const
{
	if (!std::isfinite(at.x) || !std::isfinite(at.y) || !std::isfinite(distance))
	{
		return animal_traits::NearestWithin(at, _places, distance);
	}
	const auto squareOf = [](float metres) { return static_cast<int64_t>(std::floor(metres / k_PlacesSquare)); };
	const int64_t lowX = squareOf(at.x - distance);
	const int64_t highX = squareOf(at.x + distance);
	const int64_t lowZ = squareOf(at.y - distance);
	const int64_t highZ = squareOf(at.y + distance);
	if (highX < lowX || highZ < lowZ ||
	    static_cast<uint64_t>(highX - lowX + 1) * static_cast<uint64_t>(highZ - lowZ + 1) > _filed.size())
	{
		return animal_traits::NearestWithin(at, _places, distance);
	}
	// the nearest within the distance, the first of equals: what the walk of the list keeps
	std::optional<size_t> nearest;
	float best = distance;
	for (int64_t x = lowX; x <= highX; ++x)
	{
		for (int64_t z = lowZ; z <= highZ; ++z)
		{
			const uint64_t square = KeyOf(x, z);
			for (auto at_ = std::ranges::lower_bound(_filed, square, {}, &Filed::square);
			     at_ != _filed.end() && at_->square == square; ++at_)
			{
				const float d = glm::distance(at, _places[at_->index]);
				if (d <= best && (!nearest.has_value() || d < best || (d == best && at_->index < *nearest)))
				{
					nearest = at_->index;
					best = d;
				}
			}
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
	// (filed once a turn from where the villagers stand now, so each fearful thing reads only the squares near it)
	const PlacesGrid grid(places);
	for (const auto& [animal, distance] : fearful)
	{
		const auto& position = registry.Get<const components::Transform>(animal).position;
		if (const auto nearest = grid.NearestWithin({position.x, position.z}, distance); nearest.has_value())
		{
			static_cast<void>(animal_ai::FleeFromThing(animal, villagers[*nearest]));
		}
	}
}

} // namespace openblack::ecs::animal_traits
