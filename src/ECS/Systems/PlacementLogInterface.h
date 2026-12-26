/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <span>

#include <entt/entity/entity.hpp>

namespace openblack::ecs::systems
{
/// (openblack engine) The things whose pickable geometry changed: their place, turn or scale, their mesh, or where
/// they were last drawn (Locator::placementLog). Logic only tells it; it is read once a pick by the hand's pick along
/// the mouse ray, which files the things it walks by where they are and files again only those told here, so nothing
/// the game decides depends on it
class PlacementLogInterface
{
public:
	virtual ~PlacementLogInterface() = default;

	/// The thing's place, turn, scale, mesh or drawn pose changed: listed once until the next Take
	virtual void Moved(entt::entity entity) = 0;
	/// Everything changed (a load, the registry emptied, a land of another size, the meshes changed): the reader files
	/// every thing again
	virtual void Everything() = 0;

	/// What the reader takes: the things told since the last Take, each once, in the order they were first told (valid
	/// until the next Moved or Take; a thing may be gone by then), and whether Everything was told since
	struct Taken
	{
		std::span<const entt::entity> moved;
		bool everything {false};
	};
	/// The things told since the last Take; a new list starts
	[[nodiscard]] virtual Taken Take() = 0;
	/// The things told since the last Take, not taken (the verifier's, placement_verify)
	[[nodiscard]] virtual std::span<const entt::entity> Pending() const = 0;
	/// (debug, OPENBLACK_MAPCELLS_VERIFY=1) the map cells' sync's own list of the same tells, apart from the pick's: from
	/// this call on every tell is listed for it too, and TakeForMapCells takes that list alone (the pick's stays). Its
	/// first take after the first call says everything (what came before was not listed)
	virtual void ListForMapCells() {}
	/// The map cells' list since its last take, as Take gives the pick's; nothing (and not everything) before
	/// ListForMapCells. A log that keeps no such list (a test's fake) gives nothing
	[[nodiscard]] virtual Taken TakeForMapCells() { return {}; }
};
} // namespace openblack::ecs::systems
