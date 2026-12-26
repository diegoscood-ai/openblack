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

#include <optional>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>

#include "ECS/PlacementVerify.h"

// (openblack engine) The hand's pick's grid: each thing's pick circle seen from above, filed in the square cells its
// reach covers, so that the pick tests only the things whose circle a ray's line seen from above may pass within,
// not every thing on the land. The pick's own first test (hand_pick::MissesFromAbove: the line's distance from the
// circle's centre against 1.1 radius + 1) still decides each one; the grid only leaves out things that test cannot
// keep. The things that move every frame (the living, the creature, what the hand holds) are kept in a list of their
// own, tested at every pick. Pure: values only; the hand's pick fills it from the placement log.
namespace openblack::ecs::hand_pick_grid
{

/// A cell's side in metres (8 map cells)
constexpr float k_CellMetres = 80.0f;
/// Added to every filed reach, past the pick's own: the line's test is in floats
constexpr float k_FiledMargin = 0.5f;

/// The reach seen from above within which the pick's first test keeps a thing (hand_pick::MissesFromAbove)
[[nodiscard]] constexpr float ReachOf(float radius) noexcept
{
	return radius * 1.1f + 1.0f;
}

class Grid
{
public:
	/// The cells a side for a map of that many map cells a side (10 m each): enough to cover it whole
	[[nodiscard]] static constexpr int32_t SideFor(uint32_t mapCells) noexcept
	{
		return static_cast<int32_t>((static_cast<uint64_t>(mapCells) * 10u + static_cast<uint64_t>(k_CellMetres) - 1u) /
		                            static_cast<uint64_t>(k_CellMetres));
	}
	/// Every thing taken out, and the cells made for a map of that many map cells a side
	void Reset(uint32_t mapCells);
	/// The cells a side
	[[nodiscard]] int32_t Side() const noexcept { return _side; }
	/// The thing filed with its circle (its place seen from above, plus its mesh box's centre turned and scaled, and
	/// its radius): in its own list when `linear` or when its reach is not wholly on the grid, else in the cells its
	/// reach covers. A thing already filed is taken out first
	void File(entt::entity entity, glm::vec2 centreXZ, float radius, bool linear);
	/// The thing taken out, if it was filed
	void Unfile(entt::entity entity);
	/// The things the line through `originXZ` along `directionXZ` (both ways) may pass within the reach of: those of
	/// the cells it crosses and the list's, each once, appended to `out` in no set order. With no direction seen from
	/// above, those of the origin's cell and the list's
	void Along(glm::vec2 originXZ, glm::vec2 directionXZ, std::vector<entt::entity>& out) const;
	/// What a thing was filed with (placement_verify's check), none when it is not filed
	[[nodiscard]] std::optional<placement_verify::FiledGeometry> Filed(entt::entity entity) const;
	/// The things filed, in the cells and in the list
	[[nodiscard]] size_t Count() const noexcept { return _count; }
	[[nodiscard]] size_t LinearCount() const noexcept { return _linear.size(); }

private:
	struct Entry
	{
		entt::entity entity {entt::null};
		placement_verify::FiledGeometry filed;
		/// its place in the list, when linear
		uint32_t linearAt {0};
	};
	[[nodiscard]] const Entry* EntryOf(entt::entity entity) const;
	std::vector<entt::entity>& CellAt(int32_t x, int32_t z) { return _cells[static_cast<size_t>(z * _side + x)]; }
	void Collect(const std::vector<entt::entity>& from, std::vector<entt::entity>& out) const;

	int32_t _side {0};
	std::vector<std::vector<entt::entity>> _cells;
	std::vector<entt::entity> _linear;
	/// by entity index
	std::vector<Entry> _entries;
	size_t _count {0};
	/// each entity index's last query that took it, so a thing in many cells is taken once
	mutable std::vector<uint32_t> _seen;
	mutable uint32_t _query {0};
};

} // namespace openblack::ecs::hand_pick_grid
