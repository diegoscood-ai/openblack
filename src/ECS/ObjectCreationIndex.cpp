/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ObjectCreationIndex.h"

#include <cstdio>
#include <cstdlib>

#include <limits>

#include <entt/entity/entity.hpp>

#include "ECS/Registry.h"
#include "ECS/Systems/ObjectCreationIndexSystemInterface.h"
#include "Locator.h"

namespace openblack::ecs::object_index
{
namespace
{
/// The game's creation counter; stops with a message when there is none (before the game or after it has gone)
systems::ObjectCreationIndexSystemInterface& Counter()
{
	if (!Locator::objectCreationIndexSystem::has_value())
	{
		std::fputs("ecs::object_index: no creation counter (Locator::objectCreationIndexSystem)\n", stderr);
		std::abort();
	}
	return Locator::objectCreationIndexSystem::value();
}
} // namespace

void OnLoadMap()
{
	Counter().OnLoadMap();
}

void Assign(entt::entity entity)
{
	const uint32_t value = Counter().Next();
	Locator::entitiesRegistry::value().AssignOrReplace<components::ObjectCreationIndex>(entity, value);
}

void Skip(uint32_t count)
{
	Counter().Skip(count);
}

void Restore(uint32_t next)
{
	Counter().Restore(next);
}

uint32_t Peek()
{
	return Counter().Peek();
}

int64_t Of(entt::entity entity)
{
	const auto* index = Locator::entitiesRegistry::value().TryGet<const components::ObjectCreationIndex>(entity);
	return index != nullptr ? static_cast<int64_t>(index->value) : -1;
}

std::pair<int64_t, uint32_t> CreationKey(entt::entity entity)
{
	const auto index = Of(entity);
	return {index < 0 ? std::numeric_limits<int64_t>::max() : index, entt::to_integral(entity)};
}

void AddTownSpell(uint32_t town, const std::string& spell)
{
	Counter().AddTownSpell(town, spell);
}

void OnTownCentre(uint32_t town)
{
	Counter().OnTownCentre(town);
}

void AssignTownIcon(entt::entity icon, uint32_t town)
{
	if (const auto value = Counter().TakeTownIcon(town); value.has_value())
	{
		Locator::entitiesRegistry::value().AssignOrReplace<components::ObjectCreationIndex>(icon, *value);
		return;
	}
	// an icon beyond those its town's spells counted (one a town is given in play, or one made since a load) takes the
	// counter's next number as it is made, as every object does
	Assign(icon);
}

} // namespace openblack::ecs::object_index
