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

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>

/// (openblack engine, debug) The check that every change of a thing's pickable geometry was told to the placement log
/// (ECS/Systems/PlacementLogInterface.h): as the hand's pick walks every thing, each thing's geometry as the walk works
/// it out is compared with what the log's reader (the pick's grid) filed it with. A thing that differs and was not
/// told is a writer the log does not hear (unstamped); a thing the reader never filed is unfiled. Nothing here knows
/// the grid: what it filed comes in through a callback. Run only behind the pick's debug switch, so the game and every
/// check are the same without it
namespace openblack::ecs::placement_verify
{

/// A thing's pick circle as the walk works it out: its centre on the map (where it is placed, plus its mesh box's
/// centre turned and scaled) and its radius
struct WalkGeometry
{
	glm::vec2 centreXZ {0.0f};
	float radius {0.0f};
};

/// What the reader filed a thing with: the same circle, the cells it filed it in (inclusive), and whether it keeps the
/// thing in a list of its own instead of its cells (the living, the creature)
struct FiledGeometry
{
	glm::vec2 centreXZ {0.0f};
	float radius {0.0f};
	glm::ivec2 firstCell {0};
	glm::ivec2 lastCell {0};
	bool linear {false};
};

/// What a check found wrong with one thing
enum class Finding : uint8_t
{
	Unstamped, ///< filed with another circle, and not told since: a writer the placement log does not hear
	Unfiled,   ///< tested by the walk, never filed by the reader
	CellsShort ///< filed with its circle, in cells that do not cover it
};

struct Report
{
	entt::entity entity {entt::null};
	Finding finding {Finding::Unstamped};
	WalkGeometry walk;
	std::optional<FiledGeometry> filed;
};

/// What the reader filed a thing with, or none
using FiledFn = std::function<std::optional<FiledGeometry>(entt::entity)>;

/// One pick's check: made with the things told since the reader's last take (they may differ: skipped), what the reader
/// filed, and its cells' size in metres (cell (x, z) covers [x, x + 1) x [z, z + 1) cells of that size)
class Check
{
public:
	Check(std::span<const entt::entity> pending, FiledFn filed, float cellSize);
	/// A thing the walk tests, with its geometry: what is wrong with it, or nothing. Compared bit for bit
	[[nodiscard]] std::optional<Report> Tested(entt::entity entity, const WalkGeometry& walk) const;

private:
	std::vector<entt::entity> _pending;
	FiledFn _filed;
	float _cellSize;
};

/// The findings told once each thing (as many picks see the same thing): whether this one is new
class Findings
{
public:
	[[nodiscard]] bool IsNew(const Report& report);
	/// The line the game log gets for a report
	[[nodiscard]] static std::string Describe(const Report& report);
	void Clear() { _told.clear(); }

private:
	/// The entity told at each index (a thing made at a gone one's index is told again)
	std::vector<entt::entity> _told;
};

} // namespace openblack::ecs::placement_verify
