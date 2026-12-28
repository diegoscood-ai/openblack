/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <algorithm>
#include <span>
#include <vector>

#include <entt/entity/entity.hpp>

/// (openblack engine) Whether the draw layout marks since the last write of the rows changed the layout at all
/// (docs/wiki/rendering/object-draw-list.md): pure, from the marks' subjects, the entities made since that write and
/// which of them are still valid
namespace openblack::ecs::layout_marks
{

/// No change of the layout: every mark named its subject (`unnamed` false), and every subject is an entity made since
/// the last write (`made`, the full entities with their versions, so a recycled id is not its old entity) and no longer
/// valid now (`valid`). Each such entity went into every storage it joined after every entity there before the write.
/// In the storages of the layout's components, the walk's mesh and transform among them, any other entity's join or
/// removal marks the layout naming that entity, so with the marks all of gone newcomers no other entity joined them:
/// each newcomer's removal swapped in only another newcomer (or none), and with all of them gone those storages hold
/// the same entities in the same order as at the write, and so does the walk. A subject still valid, one made before
/// the write, or a mark naming none: a change
template <typename Valid>
[[nodiscard]] bool OnlyGoneNewcomers(std::span<const entt::entity> subjects, std::span<const entt::entity> made, bool unnamed,
                                     Valid&& valid)
{
	if (unnamed || subjects.empty())
	{
		return false;
	}
	// (sorted once, so a load's thousands of marks and entities made are not searched one by one)
	std::vector<entt::entity> sorted(made.begin(), made.end());
	const auto byValue = [](entt::entity a, entt::entity b) { return entt::to_integral(a) < entt::to_integral(b); };
	std::ranges::sort(sorted, byValue);
	return std::ranges::all_of(subjects, [&](entt::entity subject) {
		return subject != entt::null && !valid(subject) && std::ranges::binary_search(sorted, subject, byValue);
	});
}

/// Whether an entity whose classes changed (`now`) and another of its index marked before it since the rows were last
/// written (`marked`, null for none) make every row's classes stale. The marks are kept one an index, so `now` takes
/// `marked`'s place; that loses nothing when `marked` has no row in the rows written last, which holds for an entity
/// made since they were written (`madeSince`, by the full entity: a recycled id's older version is not it). Any other
/// `marked` (an entity that may have a row, such as one drawn then destroyed and its id given again): stale, as before
template <typename MadeSince>
[[nodiscard]] bool IndexReuseMakesClassesStale(entt::entity marked, entt::entity now, MadeSince&& madeSince)
{
	return marked != entt::null && marked != now && !madeSince(marked);
}

} // namespace openblack::ecs::layout_marks
