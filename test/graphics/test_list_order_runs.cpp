/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// src/Graphics/ListOrderRuns.h: an instanced range's drawn rows put in the object draw list's order. Synthetic keys.

#include <cstdint>

#include <vector>

#include <gtest/gtest.h>

#include "Graphics/ListOrderRuns.h"

// (not "Run": inside a test the name is the test's own Run)
using RowRun = openblack::graphics::instance_runs::Run;
using openblack::graphics::list_order_runs::Group;
using openblack::graphics::list_order_runs::Groups;
using openblack::graphics::list_order_runs::InDrawOrder;
using openblack::graphics::list_order_runs::InRowOrder;
using openblack::graphics::object_order::Band;
using openblack::graphics::object_order::Key;
using Rows = std::vector<uint32_t>;
using G = std::vector<Group>;

namespace
{
Key Listed(uint32_t place)
{
	return {.band = Band::List, .place = place, .step = 2};
}
} // namespace

// Rows 0 to 5, listed in the order 3, 0, 5, 1 (rows 2 and 4 are in no part of the draw): the runs' rows come out in
// the list's order, the unplaced ones after them in their row order
TEST(ListOrderRuns, theRowsComeInTheListsOrderAndTheUnplacedAfterThem)
{
	const Key unplaced {.band = Band::NotPlaced};
	const std::vector<Key> keys {Listed(1), Listed(3), unplaced, Listed(0), unplaced, Listed(2)};
	EXPECT_EQ(InDrawOrder(std::vector<RowRun> {{.offset = 0, .count = 6}}, keys), (Rows {3, 0, 5, 1, 2, 4}));
	// rows left out of the frame split the range into runs: only the runs' rows are ordered
	EXPECT_EQ(InDrawOrder(std::vector<RowRun> {{.offset = 0, .count = 2}, {.offset = 3, .count = 1}, {.offset = 5, .count = 1}},
	                      keys),
	          (Rows {3, 0, 5, 1}));
	// a row past the keys is one of no object
	EXPECT_EQ(InDrawOrder(std::vector<RowRun> {{.offset = 4, .count = 4}}, keys), (Rows {5, 4, 6, 7}));
}

// Equal keys (two rows of one object at one step) keep their row order
TEST(ListOrderRuns, equalKeysKeepTheirRowOrder)
{
	const std::vector<Key> keys {Listed(4), Listed(4), Listed(1), Listed(4)};
	EXPECT_EQ(InDrawOrder(std::vector<RowRun> {{.offset = 0, .count = 4}}, keys), (Rows {2, 0, 1, 3}));
	// into rows kept from one call to the next: cleared first, then rows 1 (key 4) and 2 (key 1) in key order
	Rows kept {9, 9, 9, 9, 9};
	InDrawOrder(std::vector<RowRun> {{.offset = 1, .count = 2}}, keys, kept);
	EXPECT_EQ(kept, (Rows {2, 1}));
}

// A range already in the list's order draws its runs as they are; one out of it is drawn from the ordered rows
TEST(ListOrderRuns, aRangeInRowOrderIsDrawnAsItIs)
{
	EXPECT_TRUE(InRowOrder(Rows {}));
	EXPECT_TRUE(InRowOrder(Rows {7}));
	EXPECT_TRUE(InRowOrder(Rows {1, 2, 5, 9}));
	EXPECT_FALSE(InRowOrder(Rows {1, 5, 2}));
}

// A burning tree's row (a forced ALPHAREF) is a group of its own; the rows between such rows stay together
TEST(ListOrderRuns, aForcedAlphaRefRowIsAGroupOfItsOwn)
{
	const openblack::graphics::RowMap<uint8_t> none;
	EXPECT_EQ(Groups(Rows {4, 1, 3}, none), (G {{.first = 0, .count = 3}}));
	EXPECT_TRUE(Groups(Rows {}, none).empty());
	const openblack::graphics::RowMap<uint8_t> forced {{1, 230}, {6, 180}};
	EXPECT_EQ(Groups(Rows {4, 1, 3, 6, 2}, forced), (G {{.first = 0, .count = 1},
	                                                    {.first = 1, .count = 1, .forcedAlphaRef = 230},
	                                                    {.first = 2, .count = 1},
	                                                    {.first = 3, .count = 1, .forcedAlphaRef = 180},
	                                                    {.first = 4, .count = 1}}));
	// two forced rows one after the other: one group each
	EXPECT_EQ(Groups(Rows {6, 1}, forced),
	          (G {{.first = 0, .count = 1, .forcedAlphaRef = 180}, {.first = 1, .count = 1, .forcedAlphaRef = 230}}));
}
