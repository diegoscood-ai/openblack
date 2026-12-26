/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <thread>
#include <vector>

#include "ECS/Systems/PlacementLogInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{
class PlacementLog final: public PlacementLogInterface
{
public:
	PlacementLog();

	void Moved(entt::entity entity) override;
	void Everything() override;
	[[nodiscard]] Taken Take() override;
	[[nodiscard]] std::span<const entt::entity> Pending() const override { return _pick.moved; }
	void ListForMapCells() override;
	[[nodiscard]] Taken TakeForMapCells() override;

private:
	/// One reader's list
	struct List
	{
		/// The things told this list, and the list taken last (kept until the next take, so the span given stays valid)
		std::vector<entt::entity> moved;
		std::vector<entt::entity> taken;
		/// The entity listed at each index this list, or null: a thing listed once, and one made at a gone thing's index
		/// listed too
		std::vector<entt::entity> listed;
		bool everything {false};

		void Add(entt::entity entity);
		Taken Take();
	};
	/// The hand's pick's list, and (only once ListForMapCells is called) the map cells' sync's
	List _pick;
	List _cells;
	bool _cellsListed {false};
	/// The thread the game logic tells it from (the game's thread)
	std::thread::id _thread;
};
} // namespace openblack::ecs::systems
