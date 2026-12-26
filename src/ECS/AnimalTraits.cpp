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
#include <limits>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/geometric.hpp>

#include "ECS/AnimalAI.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Villager.h"
#include "ECS/ObjectCreationIndex.h"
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

std::vector<std::pair<entt::entity, entt::entity>> FleePairs(std::vector<Fearful> fearful, std::vector<Standing> villagers)
{
	std::vector<std::pair<entt::entity, entt::entity>> pairs;
	if (fearful.empty() || villagers.empty())
	{
		return pairs;
	}
	const auto key = [](int64_t created, entt::entity thing) {
		return std::pair(created < 0 ? std::numeric_limits<int64_t>::max() : created, entt::to_integral(thing));
	};
	std::ranges::sort(fearful, {}, [&key](const Fearful& one) { return key(one.created, one.thing); });
	std::ranges::sort(villagers, {}, [&key](const Standing& one) { return key(one.created, one.villager); });
	std::vector<glm::vec2> places;
	places.reserve(villagers.size());
	for (const auto& standing : villagers)
	{
		places.push_back(standing.place);
	}
	// (filed once a turn from where the villagers stand now, so each fearful thing reads only the squares near it)
	const PlacesGrid grid(places);
	for (const auto& [thing, created, place, distance] : fearful)
	{
		if (const auto nearest = grid.NearestWithin(place, distance); nearest.has_value())
		{
			pairs.emplace_back(thing, villagers[*nearest].villager);
		}
	}
	return pairs;
}

TraitsLooked ProcessTraits(std::span<const mod_data::Variant> variants)
{
	if (!Locator::entitiesRegistry::has_value() || variants.empty())
	{
		return {};
	}
	// read through the const registry, which makes no storage
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	// the fearful things first: with none, no villager is looked at
	std::vector<Fearful> fearful;
	registry.Each<const components::ModVariant, const components::Animal, const components::Transform>(
	    [&fearful, variants](entt::entity entity, const components::ModVariant& variant, const components::Animal& /*animal*/,
	                         const components::Transform& transform) {
		    if (variant.index < variants.size() && variants[variant.index].current)
		    {
			    if (const auto distance = mod_data::FleeDistanceOf(variants[variant.index]); distance.has_value())
			    {
				    fearful.push_back({.thing = entity,
				                       .created = object_index::Of(entity),
				                       .place = {transform.position.x, transform.position.z},
				                       .distance = *distance});
			    }
		    }
	    });
	if (fearful.empty())
	{
		return {};
	}
	std::vector<Standing> villagers;
	registry.Each<const components::Villager, const components::Transform>(
	    [&villagers](entt::entity villager, const components::Villager& /*data*/, const components::Transform& transform) {
		    if (ecs::IsAvailable(villager))
		    {
			    villagers.push_back({.villager = villager,
			                         .created = object_index::Of(villager),
			                         .place = {transform.position.x, transform.position.z}});
		    }
	    });
	// each flight may draw on the game's stream: made in the pairs' order, the same for every player
	const TraitsLooked looked {.fearful = fearful.size(), .villagers = villagers.size()};
	for (const auto& [animal, villager] : FleePairs(std::move(fearful), std::move(villagers)))
	{
		static_cast<void>(animal_ai::FleeFromThing(animal, villager));
	}
	return looked;
}

} // namespace openblack::ecs::animal_traits
