/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <gtest/gtest.h>

#include "ECS/GroundMarks.h"
#include "ECS/Systems/Implementations/WorldEffects.h"
#include "Locator.h"
#include "support/RestoreService.h"

using namespace openblack;
using namespace openblack::ecs;

// The draw's peek at the ground marks (its frame inputs' note, while the profile window counts or the instance verify
// runs) reads their state only once it was made, and never makes it, so a check run's state is normal play's
TEST(GroundMarksPeek, APeekNeverMakesTheMarksState)
{
	const test::RestoreService<Locator::worldEffects> restore;
	Locator::worldEffects::emplace<systems::WorldEffects>();
	EXPECT_FALSE(ground_marks::StateMade());
	EXPECT_TRUE(ground_marks::PeekNewestFirst().empty());
	EXPECT_FALSE(ground_marks::StateMade());
	// made as the game makes it, a peek reads it and leaves it as it was
	ground_marks::MakeState();
	EXPECT_TRUE(ground_marks::StateMade());
	EXPECT_EQ(ground_marks::PeekNewestFirst(), ground_marks::NewestFirst());
	EXPECT_TRUE(ground_marks::StateMade());
}
