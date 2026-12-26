/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <map>
#include <unordered_map>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/SavedWorldLoad.h"

using namespace openblack;
using namespace openblack::ecs;

TEST(SavedWorldLoadOrder, ObjectsComeInTheOrderTheirReadsEndedAndTheUnplacedLastByNumber)
{
	const std::unordered_map<gamesave::ObjectNumber, size_t> readEnds {{40, 2}, {7, 0}, {90, 1}, {12, 3}};
	const std::map<gamesave::ObjectNumber, bool> byNumber {{12, true},  {40, false}, {7, true},
	                                                       {90, false}, {5, true},   {3, false}};
	EXPECT_EQ(saved_world_load::InReadEndOrder(byNumber, readEnds),
	          (std::vector<gamesave::ObjectNumber> {7, 90, 40, 12, 3, 5}));
}

TEST(SavedWorldLoadOrder, TheOrderDoesNotDependOnTheMapsOwnOrder)
{
	const std::unordered_map<gamesave::ObjectNumber, size_t> readEnds {{1, 4}, {2, 3}, {3, 2}, {4, 1}, {5, 0}};
	std::unordered_map<gamesave::ObjectNumber, int> a;
	std::unordered_map<gamesave::ObjectNumber, int> b;
	for (gamesave::ObjectNumber n = 1; n <= 5; ++n)
	{
		a.emplace(n, 0);
	}
	for (gamesave::ObjectNumber n = 5; n >= 1; --n)
	{
		b.emplace(n, 0);
	}
	b.rehash(64);
	EXPECT_EQ(saved_world_load::InReadEndOrder(a, readEnds), saved_world_load::InReadEndOrder(b, readEnds));
	EXPECT_EQ(saved_world_load::InReadEndOrder(a, readEnds), (std::vector<gamesave::ObjectNumber> {5, 4, 3, 2, 1}));
}
