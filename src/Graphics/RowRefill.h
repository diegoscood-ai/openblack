/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <array>
#include <span>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>

#include "Graphics/RowFrameInputs.h"

/// (openblack engine) Which of the last write's drawn rows a write of the changed rows alone writes again
/// (docs/wiki/rendering/object-draw-list.md, the frame's inputs): pure, from what the last write kept and this write's
/// marks and moved inputs
namespace openblack::graphics::row_refill
{

/// What the last write kept: each row's entity and frame inputs, by the row's place in the walk, and the reads of other
/// entities as (source, reader) pairs sorted by source
struct KeptRows
{
	std::span<const entt::entity> entities;
	std::span<const row_inputs::Mask> inputs;
	std::span<const std::pair<entt::entity, entt::entity>> readsBySource;
};

/// The rows to write again, a byte each (1: written), and why, each row counted under its first reason
struct RowsToWrite
{
	std::vector<uint8_t> rows;
	size_t own {0};                                     ///< rows whose own entity is marked
	size_t read {0};                                    ///< rows, not marked themselves, that read a marked entity
	size_t inputs {0};                                  ///< rows in neither, one of whose frame inputs moved
	std::array<size_t, row_inputs::k_Count> byInput {}; ///< those rows, by each moved input they read
	[[nodiscard]] size_t Count() const noexcept { return own + read + inputs; }
};

/// The rows whose entity is one of `marked`, that read one of `marked`, or one of whose inputs is in `moved`
[[nodiscard]] RowsToWrite Of(const KeptRows& kept, std::span<const entt::entity> marked, row_inputs::Mask moved);

/// The kept reads (source, reader) sorted by source, with the reads of the readers written again (`readerWritten`, by
/// entity index) taken out and theirs now (`added`) put in, in one pass: as the reads made again from every row
void PatchReads(std::vector<std::pair<entt::entity, entt::entity>>& readsBySource, std::span<const uint8_t> readerWritten,
                std::vector<std::pair<entt::entity, entt::entity>> added);

} // namespace openblack::graphics::row_refill
