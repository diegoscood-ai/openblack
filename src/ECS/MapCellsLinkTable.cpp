/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "MapCellsLinkTable.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace openblack::ecs::map_cells::lists
{
namespace
{
[[nodiscard]] std::pair<int64_t, uint32_t> KeyOf(entt::entity object, const Link& link)
{
	return {link.created < 0 ? std::numeric_limits<int64_t>::max() : link.created, entt::to_integral(object)};
}
} // namespace

bool CreatedBefore(entt::entity a, const Link& linkA, entt::entity b, const Link& linkB)
{
	return KeyOf(a, linkA) < KeyOf(b, linkB);
}

Link* LinkTable::Find(entt::entity object)
{
	const auto found = _links.find(object);
	return found != _links.end() ? &found->second : nullptr;
}

const Link* LinkTable::Find(entt::entity object) const
{
	const auto found = _links.find(object);
	return found != _links.end() ? &found->second : nullptr;
}

std::pair<Link*, bool> LinkTable::Add(entt::entity object, Link link)
{
	const bool changed = link.changed;
	const auto [found, inserted] = _links.emplace(object, std::move(link));
	if (inserted && changed)
	{
		_changed.push_back(object);
	}
	return {&found->second, inserted};
}

void LinkTable::Remove(entt::entity object)
{
	_links.erase(object);
}

void LinkTable::Clear()
{
	_links.clear();
	_changed.clear();
}

LinkTable::Walk LinkTable::InOrder() const
{
	Walk walk;
	walk.reserve(_links.size());
	for (const auto& [object, link] : _links)
	{
		walk.emplace_back(object, &link);
	}
	std::ranges::sort(walk, [](const auto& a, const auto& b) { return CreatedBefore(a.first, *a.second, b.first, *b.second); });
	return walk;
}

void LinkTable::NoteChanged(entt::entity object, Link& link)
{
	if (!link.changed)
	{
		link.changed = true;
		_changed.push_back(object);
	}
}

std::vector<entt::entity> LinkTable::ChangedInOrder()
{
	Walk marked;
	marked.reserve(_changed.size());
	for (const auto object : _changed)
	{
		if (const auto* link = Find(object); link != nullptr && link->changed)
		{
			marked.emplace_back(object, link);
		}
	}
	std::ranges::sort(marked,
	                  [](const auto& a, const auto& b) { return CreatedBefore(a.first, *a.second, b.first, *b.second); });
	const auto [first, last] = std::ranges::unique(marked, {}, &Walk::value_type::first);
	marked.erase(first, last);
	std::vector<entt::entity> objects;
	objects.reserve(marked.size());
	for (const auto& [object, link] : marked)
	{
		objects.push_back(object);
	}
	_changed = objects;
	return objects;
}

} // namespace openblack::ecs::map_cells::lists
