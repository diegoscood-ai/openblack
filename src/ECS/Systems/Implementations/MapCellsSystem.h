/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <optional>
#include <unordered_map>
#include <vector>

#include "ECS/Systems/MapCellsSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::ecs::systems
{
/// The map cells kept for the whole game; magic::OnLoadMap empties them for every land (map_cells::Clear)
class MapCellsSystem final: public MapCellsSystemInterface
{
public:
	[[nodiscard]] map_cells::lists::Cell* CellAt(glm::ivec2 cell) override;
	[[nodiscard]] const map_cells::lists::Cell* CellIfAny(glm::ivec2 cell) const override;
	[[nodiscard]] std::span<const map_cells::lists::Cell> Cells() const override;

	[[nodiscard]] map_cells::lists::Link* LinkOf(entt::entity object) override;
	map_cells::lists::Link& AddLink(entt::entity object, map_cells::lists::Link link) override;
	void RemoveLink(entt::entity object) override;
	[[nodiscard]] const map_cells::lists::LinkTable& Links() const override;
	void LinkChanged(entt::entity object) override;
	[[nodiscard]] std::vector<entt::entity> ChangedLinksInOrder() override;

	void Clear() override;
	[[nodiscard]] uint32_t Side() const override;
	void UseRegistry(const Registry* registry) override;
	[[nodiscard]] uint64_t Generation() const override { return _generation; }
	void Changed() override { ++_generation; }

	void BeginReadBatch() override;
	void EndReadBatch() override;
	[[nodiscard]] const map_cells::lists::ReadFilter* BatchFilter() const override;

	void InsertInBlock(entt::entity object, std::optional<uint16_t> slot) override;
	void RemoveFromBlock(entt::entity object, std::optional<uint16_t> slot) override;
	[[nodiscard]] const draw_list::GameBlocks* Blocks() const override;
	[[nodiscard]] SyncVerifyCounts* SyncVerify() override { return &_syncVerify; }
	[[nodiscard]] std::vector<entt::entity> TakeNamedUnlinked() override;

private:
	/// One entity index's place in the flat index: the linked entity that holds it and its link (in _links, whose
	/// address stays the same until it is removed), and whether two linked entities have ever had this index at once (a
	/// recycled index linked before the old entity left), after which a miss asks _links
	struct IndexSlot
	{
		entt::entity entity {entt::null};
		map_cells::lists::Link* link {nullptr};
		bool shared {false};
	};

	std::vector<map_cells::lists::Cell> _cells;
	/// The cells a side of `_cells`, x outer and z inner (Side)
	uint32_t _side {map_coords::k_MapCells};
	/// The owner of the links, walked in their objects' creation order
	map_cells::lists::LinkTable _links;
	/// The links by entity index, so that a lookup is an array read; it only mirrors _links
	std::vector<IndexSlot> _index;
	/// The registry the links belong to
	const Registry* _registry {nullptr};
	/// The snapshot of the live read batch, if any, and how deep they nest
	std::optional<map_cells::lists::ReadFilter> _batchFilter;
	int _batchDepth {0};
	/// Every land block's objects and those outside every block, in the order they were filed
	draw_list::GameBlocks _blocks;
	/// The lists' changes (Generation)
	uint64_t _generation {0};
	SyncVerifyCounts _syncVerify;
	/// The objects not in the map named by LinkChanged since the last take, and the entity listed at each index (null:
	/// none), so each is listed once
	std::vector<entt::entity> _namedUnlinked;
	std::vector<entt::entity> _namedUnlinkedAt;
};
} // namespace openblack::ecs::systems
