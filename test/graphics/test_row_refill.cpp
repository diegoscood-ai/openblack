/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "Graphics/RowRefill.h"

using namespace openblack::graphics;
using row_inputs::BitOf;
using row_inputs::FrameInput;

namespace
{
entt::entity E(uint32_t index)
{
	return static_cast<entt::entity>(index);
}
} // namespace

TEST(RowRefill, NothingMarkedAndNoInputMovedWritesNoRow)
{
	const std::vector<entt::entity> entities {E(1), E(2), E(3)};
	const std::vector<row_inputs::Mask> inputs {BitOf(FrameInput::HazeFrame), 0, 0};
	const auto out = row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = {}}, {}, 0);
	EXPECT_EQ(out.Count(), 0u);
	EXPECT_EQ(out.rows, (std::vector<uint8_t> {0, 0, 0}));
}

TEST(RowRefill, AMarkedEntityWritesItsRowAndTheRowsThatReadIt)
{
	const std::vector<entt::entity> entities {E(1), E(2), E(3), E(4)};
	const std::vector<row_inputs::Mask> inputs(4, 0);
	// row 3's entity (4) reads 2; row 1's entity (2) is marked
	const std::vector<std::pair<entt::entity, entt::entity>> reads {{E(2), E(4)}};
	const std::vector<entt::entity> marked {E(2)};
	const auto out = row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = reads}, marked, 0);
	EXPECT_EQ(out.rows, (std::vector<uint8_t> {0, 1, 0, 1}));
	EXPECT_EQ(out.own, 1u);
	EXPECT_EQ(out.read, 1u);
	EXPECT_EQ(out.inputs, 0u);
}

TEST(RowRefill, AMovedInputWritesTheRowsThatReadItAndIsCountedByInput)
{
	const std::vector<entt::entity> entities {E(1), E(2), E(3)};
	const std::vector<row_inputs::Mask> inputs {BitOf(FrameInput::GameClock),
	                                            BitOf(FrameInput::GameClock) | BitOf(FrameInput::HazeFrame), 0};
	const auto out =
	    row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = {}}, {}, BitOf(FrameInput::GameClock));
	EXPECT_EQ(out.rows, (std::vector<uint8_t> {1, 1, 0}));
	EXPECT_EQ(out.inputs, 2u);
	EXPECT_EQ(out.byInput.at(static_cast<size_t>(FrameInput::GameClock)), 2u);
	EXPECT_EQ(out.byInput.at(static_cast<size_t>(FrameInput::HazeFrame)), 0u);
}

TEST(RowRefill, ARowIsCountedOnceUnderItsFirstReason)
{
	const std::vector<entt::entity> entities {E(1), E(2)};
	const std::vector<row_inputs::Mask> inputs {BitOf(FrameInput::GameClock), BitOf(FrameInput::GameClock)};
	// entity 1 is marked and also reads 2, which is marked: row 0 is "own"; row 1 is "own" too
	const std::vector<std::pair<entt::entity, entt::entity>> reads {{E(2), E(1)}};
	const std::vector<entt::entity> marked {E(1), E(2)};
	const auto out =
	    row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = reads}, marked, BitOf(FrameInput::GameClock));
	EXPECT_EQ(out.own, 2u);
	EXPECT_EQ(out.read, 0u);
	EXPECT_EQ(out.inputs, 0u);
	EXPECT_EQ(out.Count(), 2u);
}

TEST(RowRefill, AMarkedEntityThatNoRowDrawsWritesOnlyItsReaders)
{
	const std::vector<entt::entity> entities {E(1), E(2)};
	const std::vector<row_inputs::Mask> inputs(2, 0);
	// entity 9 (no row) is read by entity 2
	const std::vector<std::pair<entt::entity, entt::entity>> reads {{E(9), E(2)}};
	const std::vector<entt::entity> marked {E(9)};
	const auto out = row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = reads}, marked, 0);
	EXPECT_EQ(out.rows, (std::vector<uint8_t> {0, 1}));
	EXPECT_EQ(out.read, 1u);
}

namespace
{
/// Every reader's reads of other entities this frame, as (source, reader) sorted, as a whole write gathers them
std::vector<std::pair<entt::entity, entt::entity>> AllReads(const std::vector<std::vector<uint32_t>>& readsOf)
{
	std::vector<std::pair<entt::entity, entt::entity>> out;
	for (uint32_t reader = 0; reader < readsOf.size(); ++reader)
	{
		for (const auto source : readsOf[reader])
		{
			out.emplace_back(E(source), E(reader));
		}
	}
	std::ranges::sort(
	    out, {}, [](const auto& edge) { return std::pair(entt::to_integral(edge.first), entt::to_integral(edge.second)); });
	const auto [from, to] = std::ranges::unique(out);
	out.erase(from, to);
	return out;
}
} // namespace

TEST(RowRefill, ReadsPatchedFrameAfterFrameStayTheReadsMadeAgainAndALostOneShowsTheFrameAfter)
{
	// 12 rows, entity i at row i; each frame a few entities are marked, and every row that is written again (its own
	// mark, or a read of a marked one) reads again a new set of others. The kept reads, patched frame after frame, must
	// stay the reads gathered from every row; one read lost at frame 20 must leave a row out of the next frame's write
	constexpr uint32_t k_Rows = 12;
	constexpr uint32_t k_Frames = 50;
	constexpr uint32_t k_LostAt = 20;
	std::mt19937 random(20261218u);
	std::vector<entt::entity> entities;
	for (uint32_t i = 0; i < k_Rows; ++i)
	{
		entities.push_back(E(i));
	}
	const std::vector<row_inputs::Mask> inputs(k_Rows, 0);
	std::vector<std::vector<uint32_t>> readsOf(k_Rows);
	const auto newReads = [&](uint32_t reader) {
		readsOf[reader].clear();
		for (uint32_t k = 0; k < 2; ++k)
		{
			if (const auto source = random() % k_Rows; source != reader)
			{
				readsOf[reader].push_back(source);
			}
		}
	};
	for (uint32_t reader = 0; reader < k_Rows; ++reader)
	{
		newReads(reader);
	}
	auto kept = AllReads(readsOf);
	std::optional<std::pair<entt::entity, entt::entity>> lost;
	for (uint32_t frame = 0; frame < k_Frames; ++frame)
	{
		std::vector<entt::entity> marked {E(random() % k_Rows), E(random() % k_Rows)};
		// after the loss: only the lost read's source marked, so its reader must be written for that read alone
		if (lost.has_value())
		{
			marked = {lost->first};
		}
		const auto truth = AllReads(readsOf);
		const auto fromKept = row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = kept}, marked, 0);
		const auto fromTruth = row_refill::Of({.entities = entities, .inputs = inputs, .readsBySource = truth}, marked, 0);
		if (lost.has_value())
		{
			// the frame after the loss: the reader the lost read named is written by the truth's rule, not the kept's
			const auto reader = static_cast<size_t>(entt::to_integral(lost->second));
			EXPECT_EQ(fromTruth.rows[reader], 1);
			EXPECT_EQ(fromKept.rows[reader], 0) << "the lost read shows the frame after: frame " << frame;
			return;
		}
		ASSERT_EQ(fromKept.rows, fromTruth.rows) << "frame " << frame;
		// the rows written again read anew, and the kept reads are patched with theirs
		std::vector<uint8_t> readerWritten(k_Rows, 0);
		std::vector<std::pair<entt::entity, entt::entity>> added;
		for (uint32_t row = 0; row < k_Rows; ++row)
		{
			if (fromKept.rows[row] != 0)
			{
				readerWritten[row] = 1;
				newReads(row);
				for (const auto source : readsOf[row])
				{
					added.emplace_back(E(source), E(row));
				}
			}
		}
		row_refill::PatchReads(kept, readerWritten, std::move(added));
		ASSERT_EQ(kept, AllReads(readsOf)) << "frame " << frame;
		if (frame == k_LostAt && !kept.empty())
		{
			// one read lost from the kept ones (as a patch that dropped it), its reader not written again since
			lost = kept.front();
			kept.erase(kept.begin());
		}
	}
	FAIL() << "no read was lost to look for";
}
