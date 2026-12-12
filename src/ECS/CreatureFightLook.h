/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <entt/entity/entity.hpp>

#include "Creature/CreatureFight.h"

namespace openblack::ecs
{
class Registry;
} // namespace openblack::ecs

/// A fighter's look in its fight's set-up, read from where its fight is
namespace openblack::ecs::fight_look
{
/// What the creature looks at in its fight's set-up (creature_fight::SetUpLookOf): about it outside the set-up or
/// with no fight
[[nodiscard]] creature_fight::SetUpLook SetUpLookOf(const Registry& registry, entt::entity creature);
} // namespace openblack::ecs::fight_look
