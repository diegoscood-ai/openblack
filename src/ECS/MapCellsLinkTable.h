/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <unordered_map>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>

#include "ECS/MapCellsLists.h"

namespace openblack::ecs::map_cells::lists
{

/// Every object in the map with its fields. Its walk goes in the order the objects were created (their creation
/// index, as the link keeps it, then the entity for the rare thing without one): the same on every platform and
/// library, kept through a move (a refiled object keeps its place), through a saved game's load (the index is saved
/// and the link takes it again as the load gives it back) and for a thing already gone (the link still has it), so
/// the turn sync's removals in that order are too. A link's address stays the same until it is removed
class LinkTable
{
public:
	using Walk = std::vector<std::pair<entt::entity, const Link*>>;

	[[nodiscard]] Link* Find(entt::entity object);
	[[nodiscard]] const Link* Find(entt::entity object) const;
	/// Keeps the object's fields; an object already in the table keeps its own. The kept fields, and whether they are
	/// new
	std::pair<Link*, bool> Add(entt::entity object, Link link);
	void Remove(entt::entity object);
	void Clear();
	/// Every link, in creation order (made for the walk: the verify, the checks)
	[[nodiscard]] Walk InOrder() const;
	[[nodiscard]] size_t size() const { return _links.size(); }
	[[nodiscard]] bool empty() const { return _links.empty(); }

	/// The object's link (one in the table) may have changed for the turn sync's first pass: marked, and noted once
	void NoteChanged(entt::entity object, Link& link);
	/// The objects whose links are marked changed, in creation order, each once (the walk of InOrder() keeping only
	/// those marked gives the same objects in the same order); the notes of links no longer marked or gone are dropped
	[[nodiscard]] std::vector<entt::entity> ChangedInOrder();

private:
	std::unordered_map<entt::entity, Link> _links;
	/// The objects marked changed since the last ChangedInOrder kept them, maybe twice or gone
	std::vector<entt::entity> _changed;
};

/// The walk's order of two links: by creation index (a link without one, -1, after every one with one), then by entity
[[nodiscard]] bool CreatedBefore(entt::entity a, const Link& linkA, entt::entity b, const Link& linkB);

} // namespace openblack::ecs::map_cells::lists
