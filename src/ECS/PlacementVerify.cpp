/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "PlacementVerify.h"

#include <algorithm>
#include <utility>

#include <fmt/format.h>
#include <glm/common.hpp>

using namespace openblack::ecs::placement_verify;

namespace
{
const char* NameOf(Finding finding)
{
	switch (finding)
	{
	case Finding::Unstamped:
		return "moved without telling the placement log";
	case Finding::Unfiled:
		return "tested by the pick, never filed";
	case Finding::CellsShort:
		return "filed in cells that do not cover it";
	}
	return "?";
}
} // namespace

Check::Check(std::span<const entt::entity> pending, FiledFn filed, float cellSize)
    : _pending(pending.begin(), pending.end())
    , _filed(std::move(filed))
    , _cellSize(cellSize)
{
	std::ranges::sort(_pending);
}

std::optional<Report> Check::Tested(entt::entity entity, const WalkGeometry& walk) const
{
	const auto filed = _filed ? _filed(entity) : std::nullopt;
	if (!filed.has_value())
	{
		return Report {.entity = entity, .finding = Finding::Unfiled, .walk = walk, .filed = std::nullopt};
	}
	// told since the reader's last take: it may differ until the reader files it again
	if (std::ranges::binary_search(_pending, entity))
	{
		return std::nullopt;
	}
	if (filed->centreXZ != walk.centreXZ || filed->radius != walk.radius)
	{
		return Report {.entity = entity, .finding = Finding::Unstamped, .walk = walk, .filed = filed};
	}
	if (!filed->linear && _cellSize > 0.0f)
	{
		const auto low = glm::ivec2(glm::floor((walk.centreXZ - walk.radius) / _cellSize));
		const auto high = glm::ivec2(glm::floor((walk.centreXZ + walk.radius) / _cellSize));
		if (low.x < filed->firstCell.x || low.y < filed->firstCell.y || high.x > filed->lastCell.x ||
		    high.y > filed->lastCell.y)
		{
			return Report {.entity = entity, .finding = Finding::CellsShort, .walk = walk, .filed = filed};
		}
	}
	return std::nullopt;
}

bool Findings::IsNew(const Report& report)
{
	const auto index = static_cast<size_t>(entt::to_entity(report.entity));
	if (index >= _told.size())
	{
		_told.resize(index + 1, entt::null);
	}
	if (_told[index] == report.entity)
	{
		return false;
	}
	_told[index] = report.entity;
	return true;
}

std::string Findings::Describe(const Report& report)
{
	auto line = fmt::format("Pick placement: thing {} {}: the walk's circle ({:.3f}, {:.3f}) r {:.3f}",
	                        entt::to_integral(report.entity), NameOf(report.finding), report.walk.centreXZ.x,
	                        report.walk.centreXZ.y, report.walk.radius);
	if (report.filed.has_value())
	{
		line +=
		    fmt::format(", filed ({:.3f}, {:.3f}) r {:.3f} in cells ({}, {})..({}, {}){}", report.filed->centreXZ.x,
		                report.filed->centreXZ.y, report.filed->radius, report.filed->firstCell.x, report.filed->firstCell.y,
		                report.filed->lastCell.x, report.filed->lastCell.y, report.filed->linear ? " (its list)" : "");
	}
	return line;
}
