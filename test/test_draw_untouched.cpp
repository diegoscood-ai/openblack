/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Debug/DrawUntouched.h"

using namespace openblack::debug::draw_untouched;

// A phase counts each part that moved between its two snapshots, apart from the other phase, and the particle draws
// outside a step it made
TEST(DrawUntouched, APhaseCountsWhatMovedBetweenItsSnapshots)
{
	Totals totals;
	const Snapshot before {
	    .storages = 40, .synced = 7, .local = 9, .crt = 11, .outsideStepDraws = 3, .storageTypes = {{1, "Mesh"}}};
	Count(totals, Phase::PreDraw, before, before);
	EXPECT_EQ(totals.moved.at(0), (std::array<uint32_t, 4> {0, 0, 0, 0}));
	Snapshot after = before;
	after.local = 10;
	after.crt = 12;
	after.outsideStepDraws = 8;
	Count(totals, Phase::PreDraw, before, after);
	after.storages = 41;
	after.synced = 8;
	after.storageTypes = {{1, "Mesh"}, {2, "Smoke"}};
	Count(totals, Phase::DrawScene, before, after);
	EXPECT_EQ(totals.moved.at(0), (std::array<uint32_t, 4> {0, 0, 1, 1}));
	EXPECT_EQ(totals.moved.at(1), (std::array<uint32_t, 4> {1, 1, 1, 1}));
	EXPECT_EQ(totals.outsideStepDraws.at(0), 5u);
	EXPECT_EQ(totals.outsideStepDraws.at(1), 5u);
	totals.frames = 600;
	EXPECT_EQ(Line(totals),
	          "Draw untouched verify (600 frames): pre-draw: storages made in 0, synced seed moved in 0, local seed in 1, CRT "
	          "seed in 1, 5 particle draws outside a step; scene draw: storages made in 1, synced seed moved in 1, local seed "
	          "in 1, CRT seed in 1, 5 particle draws outside a step; made Smoke (1 frames);");
}
