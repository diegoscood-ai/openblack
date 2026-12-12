/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <utility>

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "Creature/CreatureHandGlow.h"
#include "Debug/DebugEnv.h"
#include "ECS/Components/CreatureHandGlows.h"
#include "ECS/Registry.h"
#include "Locator.h"
#include "PlayerCreature.h"

namespace openblack::ecs::player_creature
{

void LogCreedGlows(entt::entity creature, std::string_view when)
{
	static const debug_env::Variable k_Trace("OPENBLACK_CREED_GLOW_TRACE");
	if (k_Trace.Get() == nullptr || !Locator::entitiesRegistry::has_value())
	{
		return;
	}
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	const auto* glows = registry.TryGet<const components::CreatureHandGlows>(creature);
	std::string text;
	for (size_t place = 0; place < creature_hand_glow::k_PlaceCount; ++place)
	{
		const auto& glow = glows != nullptr ? glows->glows.at(place) : std::nullopt;
		text += glow.has_value() ? fmt::format(" place {} scale {:.3f} power {:.3f};", place, glow->scale, glow->power)
		                         : fmt::format(" place {} none;", place);
	}
	SPDLOG_LOGGER_INFO(spdlog::get("game"), "Creature {} {} with its creed glows:{}", entt::to_integral(creature), when, text);
}

} // namespace openblack::ecs::player_creature
