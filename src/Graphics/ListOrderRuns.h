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
#include <span>
#include <vector>

#include "Graphics/InstanceRuns.h"
#include "Graphics/ObjectOrder.h"
#include "Graphics/RowMap.h"

// The drawn rows of an instanced range put in the order the object draw list draws their objects, so that the GPU
// draws them in that order. Two trees that overlap on the screen blend their leaves' edges over whatever was drawn
// before them, so their order decides those pixels at any depth, as the original draws each tree in its turn of the
// list (docs/wiki/rendering/object-draw-list.md#the-draw-order-of-the-models). Pure: values only.
namespace openblack::graphics::list_order_runs
{

/// The rows of the runs in the frame's draw order: by their keys (object_order::Places::RowKeys), rows with equal keys
/// in their row order. A row past the keys' end is taken as one of no object (NotPlaced)
[[nodiscard]] std::vector<uint32_t> InDrawOrder(std::span<const instance_runs::Run> runs,
                                                std::span<const object_order::Key> keys);
/// The same into `rows` (cleared first), whose room is kept from one call to the next
void InDrawOrder(std::span<const instance_runs::Run> runs, std::span<const object_order::Key> keys,
                 std::vector<uint32_t>& rows);

/// Whether the rows go up one after the other's row (gaps allowed): the range's own order is then the draw order,
/// and its runs draw as they are
[[nodiscard]] bool InRowOrder(std::span<const uint32_t> rows) noexcept;

/// A part of the ordered rows drawn as one batch: from `first` in the ordered rows, `count` of them, with the
/// ALPHAREF its draw forces (none for the plain rows)
struct Group
{
	uint32_t first;
	uint32_t count;
	std::optional<uint8_t> forcedAlphaRef;

	[[nodiscard]] bool operator==(const Group&) const = default;
};

/// The ordered rows split as instance_runs::Split splits a run: every row with a forced ALPHAREF (a burning tree) a
/// group of its own, the rows between them together, in order
[[nodiscard]] std::vector<Group> Groups(std::span<const uint32_t> rows, const RowMap<uint8_t>& forcedAlphaRefs);

} // namespace openblack::graphics::list_order_runs
