/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ECS/AnimalAIDetail.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Registry.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "InfoConstants.h"
#include "Locator.h"

namespace openblack::ecs::animal_ai::detail
{

const GAnimalInfo& InfoOf(entt::entity entity)
{
	const auto& registry = Locator::entitiesRegistry::value();
	// with no mods' scripts no thing is a variant
	if (Locator::modScripts::has_value())
	{
		if (const auto* variant = registry.TryGet<components::ModVariant>(entity); variant != nullptr)
		{
			if (const auto* row = Locator::modScripts::value().VariantAnimal(variant->index); row != nullptr)
			{
				return *row;
			}
		}
	}
	return InfoOf(registry.Get<components::Animal>(entity));
}

} // namespace openblack::ecs::animal_ai::detail
