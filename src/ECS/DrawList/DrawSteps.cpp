/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "DrawSteps.h"

#include <algorithm>

#include "ECS/Systems/ObjectDrawListSystemInterface.h"
#include "EngineConfig.h"
#include "Graphics/ZSort.h"
#include "Locator.h"

namespace openblack::ecs::draw_steps
{

const ListFrame::Lookup& ListFrame::LookupNow() const
{
	if (!lookup.has_value())
	{
		Lookup made;
		const auto fill = [&made](std::span<const entt::entity> list, std::vector<entt::entity>& at) {
			// sized once for the list's largest index, then filled
			size_t end = 0;
			for (const auto entity : list)
			{
				end = std::max(end, static_cast<size_t>(entt::to_entity(entity)) + 1);
			}
			at.assign(end, entt::null);
			for (const auto entity : list)
			{
				const auto index = static_cast<size_t>(entt::to_entity(entity));
				if (at[index] != entt::null && at[index] != entity)
				{
					made.search = true;
				}
				at[index] = entity;
			}
		};
		fill(drawn, made.drawn);
		fill(onScreen, made.onScreen);
		lookup = std::move(made);
	}
	return *lookup;
}

bool ListFrame::Drawn(entt::entity object) const
{
	const auto& found = LookupNow();
	if (found.search || object == entt::null)
	{
		return std::ranges::find(drawn, object) != drawn.end();
	}
	const auto index = static_cast<size_t>(entt::to_entity(object));
	return index < found.drawn.size() && found.drawn[index] == object;
}

bool ListFrame::OnScreen(entt::entity object) const
{
	const auto& found = LookupNow();
	if (found.search || object == entt::null)
	{
		return std::ranges::find(onScreen, object) != onScreen.end();
	}
	const auto index = static_cast<size_t>(entt::to_entity(object));
	return index < found.onScreen.size() && found.onScreen[index] == object;
}

bool ListFrame::StepsOnScreen(entt::entity object) const
{
	return Steps(everyFrame, ran, Drawn(object), OnScreen(object));
}

bool ListFrame::StepsDrawn(entt::entity object) const
{
	return Steps(everyFrame, ran, Drawn(object), true);
}

ListFrame ThisFrame()
{
	if (!Locator::objectDrawListSystem::has_value())
	{
		return {.everyFrame = true};
	}
	const auto& list = Locator::objectDrawListSystem::value();
	return {
	    .everyFrame = Locator::config::has_value() && Locator::config::value().effectsSteppedEveryFrame,
	    .ran = list.RanThisFrame(),
	    .drawn = list.DrawnThisFrame(),
	    .onScreen = list.OnScreenThisFrame(),
	};
}

std::vector<size_t> DrainOrder(std::span<const glm::vec3> points, const glm::vec3& camera)
{
	graphics::zsort::Queue<size_t> queue;
	for (size_t i = 0; i < points.size(); ++i)
	{
		queue.Submit(i, graphics::zsort::Key(points[i], camera));
	}
	std::vector<size_t> order;
	order.reserve(points.size());
	for (const auto& entry : queue.Ordered())
	{
		order.push_back(*entry.item);
	}
	return order;
}

} // namespace openblack::ecs::draw_steps
