/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <glm/mat4x4.hpp>
#include <gtest/gtest.h>

#include "Graphics/TreeSway.h"

namespace tree_sway = openblack::graphics::tree_sway;

namespace
{
tree_sway::Leans Ramp()
{
	return tree_sway::LeansOf([](uint8_t slot) { return 0.001f * static_cast<float>(slot) - 0.0075f; });
}
} // namespace

// A row names its slot by its lane and gives it back; a row without one names none
TEST(TreeSway, ARowsLaneNamesItsSlot)
{
	glm::mat4 row(1.0f);
	EXPECT_FALSE(tree_sway::SlotOf(row).has_value());
	for (uint8_t slot = 0; slot < tree_sway::k_Slots; ++slot)
	{
		row[2][3] = tree_sway::LaneOf(slot);
		ASSERT_TRUE(tree_sway::SlotOf(row).has_value());
		EXPECT_EQ(*tree_sway::SlotOf(row), slot);
	}
}

// The drawn row leans the up axis as the CPU did, z = scale y x the slot's lean, x 0, the rest and every w kept
TEST(TreeSway, TheDrawnRowLeansAsTheCpuDid)
{
	const auto leans = Ramp();
	glm::mat4 row(0.0f);
	row[0] = {0.8f, 0.0f, -0.6f, 0.25f};
	row[1] = {0.0f, 1.7f, 0.0f, 0.5f};
	row[2] = {0.6f, 0.0f, 0.8f, tree_sway::LaneOf(11)};
	row[3] = {100.0f, 20.0f, 300.0f, 1.0f};
	const auto drawn = tree_sway::RowMatrix(row, leans);
	EXPECT_EQ(drawn[1][0], 0.0f);
	EXPECT_EQ(drawn[1][1], 1.7f);
	EXPECT_EQ(drawn[1][2], 1.7f * leans.at(11));
	EXPECT_EQ(drawn[0], row[0]);
	EXPECT_EQ(drawn[2], row[2]);
	EXPECT_EQ(drawn[3], row[3]);
	EXPECT_EQ(drawn[1][3], 0.5f);
	// a row without a lane is drawn as it is
	row[2][3] = 0.0f;
	EXPECT_EQ(tree_sway::RowMatrix(row, leans), row);
}

// The uniform holds the slots four a vector, in order
TEST(TreeSway, TheUniformHoldsTheSlotsFourAVector)
{
	const auto leans = Ramp();
	const auto packed = tree_sway::UniformOf(leans);
	for (size_t slot = 0; slot < tree_sway::k_Slots; ++slot)
	{
		EXPECT_EQ(packed.at(slot / 4)[static_cast<glm::length_t>(slot % 4)], leans.at(slot));
	}
}
