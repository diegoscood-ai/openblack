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
#include <random>
#include <vector>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/MapCellsLinkTable.h"

using namespace openblack::ecs::map_cells::lists;

namespace
{

entt::entity E(uint32_t index)
{
	return static_cast<entt::entity>(index);
}

Link Made(int64_t created, bool changed = true)
{
	Link link;
	link.created = created;
	link.changed = changed;
	return link;
}

std::vector<entt::entity> Walk(const LinkTable& table)
{
	std::vector<entt::entity> walk;
	for (const auto& [entity, link] : table.InOrder())
	{
		walk.push_back(entity);
	}
	return walk;
}

std::vector<int64_t> CreatedWalk(const LinkTable& table)
{
	std::vector<int64_t> walk;
	for (const auto& [entity, link] : table.InOrder())
	{
		walk.push_back(link->created);
	}
	return walk;
}

// The walk of every link keeping the marked ones: the first pass's whole walk
std::vector<entt::entity> MarkedInWalk(const LinkTable& table)
{
	std::vector<entt::entity> walk;
	for (const auto& [entity, link] : table.InOrder())
	{
		if (link->changed)
		{
			walk.push_back(entity);
		}
	}
	return walk;
}

} // namespace

TEST(MapCellsLinkTable, WalksInCreationOrderAndARefiledObjectKeepsItsPlace)
{
	LinkTable table;
	table.Add(E(7), Made(5));
	table.Add(E(3), Made(9));
	table.Add(E(9), Made(1));
	table.Add(E(2), Made(-1)); // none: after every one with an index
	EXPECT_EQ(Walk(table), (std::vector {E(9), E(7), E(3), E(2)}));
	// a move takes it out and files it again: the same place
	table.Remove(E(7));
	table.Add(E(7), Made(5));
	EXPECT_EQ(Walk(table), (std::vector {E(9), E(7), E(3), E(2)}));
	// one already filed keeps its fields
	Link other = Made(5);
	other.x = 5;
	const auto [kept, isNew] = table.Add(E(7), other);
	EXPECT_FALSE(isNew);
	EXPECT_EQ(kept->x, 0);
}

TEST(MapCellsLinkTable, TheOrderIsTheSameAfterASavedGamesLoad)
{
	// the live game: objects filed as made, then moved (taken out and filed again) in another order
	LinkTable live;
	for (uint32_t i = 0; i < 40; ++i)
	{
		live.Add(E(i), Made(static_cast<int64_t>(i * 3)));
	}
	for (uint32_t i = 0; i < 40; i += 3)
	{
		live.Remove(E(i));
		live.Add(E(i), Made(static_cast<int64_t>(i * 3)));
	}
	// the same objects after a load: other entities, filed again in reverse, their saved indices kept
	LinkTable loaded;
	for (uint32_t i = 40; i-- > 0;)
	{
		loaded.Add(E(500 + i), Made(static_cast<int64_t>(i * 3)));
	}
	EXPECT_EQ(CreatedWalk(live), CreatedWalk(loaded));
	const auto liveChanged = live.ChangedInOrder();
	const auto loadedChanged = loaded.ChangedInOrder();
	ASSERT_EQ(liveChanged.size(), loadedChanged.size());
	for (size_t i = 0; i < liveChanged.size(); ++i)
	{
		EXPECT_EQ(live.Find(liveChanged[i])->created, loaded.Find(loadedChanged[i])->created);
	}
}

TEST(MapCellsLinkTable, ALinksAddressStaysUntilItIsRemoved)
{
	LinkTable table;
	auto* first = table.Add(E(1), Made(1)).first;
	for (uint32_t i = 2; i < 500; ++i)
	{
		table.Add(E(i), Made(static_cast<int64_t>(i)));
		if (i % 3 == 0)
		{
			table.Remove(E(i - 1));
		}
	}
	EXPECT_EQ(table.Find(E(1)), first);
}

TEST(MapCellsLinkTable, TheChangedOnesComeInTheWalksOrderThroughChanges)
{
	LinkTable table;
	std::mt19937 random(20261217u); // the test's own sequence, not the game's
	for (int step = 0; step < 20000; ++step)
	{
		const auto index = static_cast<uint32_t>(random() % 64);
		const auto object = E(index);
		const auto op = random() % 100;
		if (op < 30)
		{
			table.Add(object, Made(index % 8 == 0 ? -1 : static_cast<int64_t>(index * 7 % 64), (random() % 2) != 0));
		}
		else if (op < 50)
		{
			table.Remove(object);
		}
		else if (op < 75)
		{
			if (auto* link = table.Find(object); link != nullptr)
			{
				table.NoteChanged(object, *link);
			}
		}
		else if (op < 95)
		{
			// the pass keeps it: no longer marked
			if (auto* link = table.Find(object); link != nullptr)
			{
				link->changed = false;
			}
		}
		else
		{
			ASSERT_EQ(table.ChangedInOrder(), MarkedInWalk(table)) << "step " << step;
		}
		if (op == 99 && step % 7 == 0)
		{
			table.Clear();
		}
	}
	ASSERT_EQ(table.ChangedInOrder(), MarkedInWalk(table));
}
