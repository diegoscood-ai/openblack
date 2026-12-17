/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "Input/EdgePointerHold.h"

namespace hold = openblack::input::edge_pointer_hold;
using hold::Step;

namespace
{
constexpr glm::ivec2 k_Screen {1536, 960};
} // namespace

TEST(EdgePointerHold, TheEdgesAreTheFirstAndLastColumnsAndRows)
{
	EXPECT_TRUE(hold::AtEdge({0, 400}, k_Screen));
	EXPECT_TRUE(hold::AtEdge({1535, 400}, k_Screen));
	EXPECT_TRUE(hold::AtEdge({700, 0}, k_Screen));
	EXPECT_TRUE(hold::AtEdge({700, 959}, k_Screen));
	EXPECT_FALSE(hold::AtEdge({1, 1}, k_Screen));
	EXPECT_FALSE(hold::AtEdge({1534, 958}, k_Screen));
	EXPECT_FALSE(hold::AtEdge({700, 400}, k_Screen));
}

TEST(EdgePointerHold, ThePointerIsHeldAtAnEdgeWhileThePushScrollWorksAndLetGoInside)
{
	const hold::Facts atEdge {.pushScrollWorks = true, .pointer = {1535, 400}, .screen = k_Screen};
	EXPECT_EQ(hold::Update(false, atEdge), Step::Hold);
	EXPECT_EQ(hold::Update(true, atEdge), Step::Keep);
	const hold::Facts inside {.pushScrollWorks = true, .pointer = {1500, 400}, .screen = k_Screen};
	EXPECT_EQ(hold::Update(true, inside), Step::LetGo);
	EXPECT_EQ(hold::Update(false, inside), Step::Keep);
}

TEST(EdgePointerHold, NoHoldWithoutThePushScrollAsInAWindow)
{
	const hold::Facts windowed {.pushScrollWorks = false, .pointer = {0, 400}, .screen = k_Screen};
	EXPECT_EQ(hold::Update(false, windowed), Step::Keep);
	// the push scroll stops working while the pointer is held: it is let go
	EXPECT_EQ(hold::Update(true, windowed), Step::LetGo);
}

TEST(EdgePointerHold, AnotherHoldOfThePointerTakesItOver)
{
	const hold::Facts turning {.pushScrollWorks = true, .pointer = {0, 400}, .screen = k_Screen, .otherHold = true};
	EXPECT_EQ(hold::Update(false, turning), Step::Keep);
	EXPECT_EQ(hold::Update(true, turning), Step::Forget);
	// once the other hold lets it go, a pointer still at the edge is held again
	EXPECT_EQ(hold::Update(false, {.pushScrollWorks = true, .pointer = {0, 400}, .screen = k_Screen}), Step::Hold);
}
