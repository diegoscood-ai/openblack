/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A map cell read takes its snapshot of what is out of the map (held, thrown, flying) at its first test instead of as
// it starts: every read and every order stays the one of a filter made before the walk, kept here as the reference,
// with things held by a computer hand and by a creature, unavailable ones, empty cells, and a callback that takes the
// next thing out of the map while the walk goes on.

#define LOCATOR_IMPLEMENTATIONS

#include <algorithm>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "ECS/Components/Animal.h"
#include "ECS/Components/ComputerHand.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/Registry.h"
#include "ECS/Systems/Implementations/MapCellsSystem.h"
#include "Locator.h"
#include "support/MapFakes.h"
#include "support/TestServices.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::components;
using map_cells::lists::ReadFilter;

namespace
{
Registry& Reg()
{
	return Locator::entitiesRegistry::value();
}

template <typename Class>
entt::entity MakeOf(const glm::vec3& position)
{
	const auto e = Reg().Create();
	object_index::Assign(e);
	Reg().Assign<Transform>(e, position, glm::mat3(1.0f), glm::vec3(1.0f));
	Reg().Assign<Class>(e);
	map_cells::InsertMapObject(e);
	return e;
}

/// The cell walk as it was with its filter made before it: the fixed list, then the mobile one, each from its head
std::vector<entt::entity> ReferenceWalk(glm::ivec2 cellXZ, bool mobileOnly)
{
	std::vector<entt::entity> out;
	const auto* cell = Locator::mapCellsSystem::value().CellIfAny(cellXZ);
	if (cell == nullptr)
	{
		return out;
	}
	const ReadFilter filter;
	for (const auto head : {mobileOnly ? entt::null : cell->fixed, cell->mobile})
	{
		for (auto object = head; object != entt::null; object = map_cells::GetMapChild(object, cellXZ))
		{
			if (!filter.Out(object))
			{
				out.push_back(object);
			}
		}
	}
	return out;
}

class MapCellsReadFilter: public ::testing::Test
{
protected:
	void SetUp() override
	{
		test::EmplaceMapAndVillagerDefaults();
		Locator::entitiesRegistry::emplace<ecs::Registry>();
		test::EmplaceWorldSystems();
		Locator::mapCellsSystem::emplace<systems::MapCellsSystem>();
		map_cells::Clear();
		object_index::OnLoadMap();
		// three cells with things of every list, some of them held or unavailable; the cells round them are empty
		for (const auto& at : {glm::vec3(55.0f, 0.0f, 55.0f), glm::vec3(65.0f, 0.0f, 55.0f), glm::vec3(55.0f, 0.0f, 75.0f)})
		{
			made.push_back(MakeOf<Tree>(at));
			made.push_back(MakeOf<Animal>(at));
			made.push_back(MakeOf<Pot>(at));
			made.push_back(MakeOf<Animal>(at + glm::vec3(1.0f, 0.0f, 1.0f)));
			made.push_back(MakeOf<Pot>(at + glm::vec3(2.0f, 0.0f, 0.5f)));
		}
		const auto computer = Reg().Create();
		Reg().Assign<ComputerHand>(computer).heldObject = made[1];
		const auto creature = Reg().Create();
		Reg().Assign<CreatureHeldObject>(creature).object = made[7];
		Reg().Assign<Unavailable>(made[13]);
	}

	void TearDown() override
	{
		map_cells::Clear();
		Locator::entitiesRegistry::reset();
		test::ResetWorldSystems();
		test::ResetMapAndVillagerDefaults();
	}

	std::vector<entt::entity> made;
};
} // namespace

TEST_F(MapCellsReadFilter, EveryCellReadsAsWithItsFilterMadeFirst)
{
	int seen = 0;
	for (int x = 0; x < 12; ++x)
	{
		for (int z = 0; z < 12; ++z)
		{
			const glm::ivec2 cell(x, z);
			const auto all = ReferenceWalk(cell, false);
			const auto mobile = ReferenceWalk(cell, true);
			EXPECT_EQ(map_cells::ObjectsInCell(cell), all);
			EXPECT_EQ(map_cells::MobileInCell(cell), mobile);
			std::vector<entt::entity> walked;
			map_cells::ForEachInCell(cell, [&walked](entt::entity object) {
				walked.push_back(object);
				return true;
			});
			EXPECT_EQ(walked, all);
			std::vector<entt::entity> found;
			for (auto object = map_cells::FindType(cell, ObjectType::Any); object != entt::null;
			     object = map_cells::FindType(cell, ObjectType::Any, object))
			{
				found.push_back(object);
			}
			EXPECT_EQ(found, all);
			seen += static_cast<int>(all.size());
		}
	}
	// the held and unavailable ones are left out, the rest are read
	EXPECT_EQ(seen, static_cast<int>(made.size()) - 3);
	for (const auto object : made)
	{
		EXPECT_EQ(map_cells::IsReadable(object), object != made[1] && object != made[7] && object != made[13]);
	}
}

TEST_F(MapCellsReadFilter, AThingTakenOutOfTheMapDuringAWalkIsStillReadByThatWalk)
{
	// the walk's snapshot is from its first test, before any callback: a thing the first callback hands to a creature is
	// still read by the same walk, and left out by the next one
	const glm::ivec2 cell(6, 5);
	const auto before = ReferenceWalk(cell, false);
	ASSERT_GE(before.size(), 3u);
	const auto creature = Reg().Create();
	std::vector<entt::entity> walked;
	map_cells::ForEachInCell(cell, [&](entt::entity object) {
		if (walked.empty())
		{
			Reg().Assign<CreatureHeldObject>(creature).object = before[1];
		}
		walked.push_back(object);
		return true;
	});
	EXPECT_EQ(walked, before);
	const auto after = map_cells::ObjectsInCell(cell);
	EXPECT_EQ(after, ReferenceWalk(cell, false));
	EXPECT_EQ(after.size(), before.size() - 1);
}

TEST_F(MapCellsReadFilter, ReadsInsideABatchShareItsSnapshot)
{
	const map_cells::ReadBatch batch;
	for (int x = 4; x < 8; ++x)
	{
		for (int z = 4; z < 9; ++z)
		{
			const glm::ivec2 cell(x, z);
			EXPECT_EQ(map_cells::ObjectsInCell(cell), ReferenceWalk(cell, false));
		}
	}
}

TEST_F(MapCellsReadFilter, ThingsGoneInOneSyncGoOutInTheOrderTheirSavedIndicesGive)
{
	// a saved game's load gives two filed pots back their saved indices (the later made pot the earlier index), then
	// both are deleted before the turn sync: their links still know the indices, so they go out in that order
	const auto first = made[2];
	const auto second = made[4];
	Reg().AssignOrReplace<ObjectCreationIndex>(first, 900u);
	Reg().AssignOrReplace<ObjectCreationIndex>(second, 800u);
	EXPECT_EQ(Locator::mapCellsSystem::value().LinkOf(first)->created, 900);
	EXPECT_EQ(Locator::mapCellsSystem::value().LinkOf(second)->created, 800);
	Reg().Destroy(first);
	Reg().Destroy(second);
	const ReadFilter filter;
	const auto whole = map_cells::FirstPassOut(Reg(), filter, false);
	const auto changed = map_cells::FirstPassOut(Reg(), filter, true);
	EXPECT_EQ(changed, whole);
	const auto at = [&changed](entt::entity e) { return std::ranges::find(changed, e) - changed.begin(); };
	ASSERT_LT(at(second), static_cast<std::ptrdiff_t>(changed.size()));
	ASSERT_LT(at(first), static_cast<std::ptrdiff_t>(changed.size()));
	EXPECT_LT(at(second), at(first));
}
