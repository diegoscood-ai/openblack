/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The placement log (ECS/Systems/PlacementLogInterface.h): the things whose pickable geometry changed, each listed once
// until the hand's pick takes them, and the registry's hooks that tell it.

#define LOCATOR_IMPLEMENTATIONS

#include <vector>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ObjectMatrix.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/Systems/Implementations/PlacementLog.h"
#include "Locator.h"
#include "support/RestoreService.h"

using namespace openblack;
using ecs::systems::PlacementLog;

namespace
{
std::vector<entt::entity> Moved(const ecs::systems::PlacementLogInterface::Taken& taken)
{
	return {taken.moved.begin(), taken.moved.end()};
}
} // namespace

TEST(PlacementLog, EachThingIsListedOnceInTheOrderFirstToldUntilTaken)
{
	PlacementLog log;
	const auto a = static_cast<entt::entity>(4);
	const auto b = static_cast<entt::entity>(9);
	log.Moved(b);
	log.Moved(a);
	log.Moved(b);
	log.Moved(entt::null);
	// the verifier's view, not taken
	EXPECT_EQ(std::vector(log.Pending().begin(), log.Pending().end()), (std::vector {b, a}));
	const auto first = log.Take();
	EXPECT_EQ(Moved(first), (std::vector {b, a}));
	EXPECT_FALSE(first.everything);
	// a new list: the same thing told again is listed again
	log.Moved(a);
	EXPECT_EQ(Moved(log.Take()), (std::vector {a}));
	EXPECT_TRUE(log.Take().moved.empty());
}

TEST(PlacementLog, TheMapCellsListIsTheSameTellsTakenApartOnceAsked)
{
	PlacementLog log;
	const auto a = static_cast<entt::entity>(4);
	const auto b = static_cast<entt::entity>(9);
	// before it is asked for, nothing is listed for the map cells, and its take is empty
	log.Moved(a);
	const auto before = log.TakeForMapCells();
	EXPECT_TRUE(before.moved.empty());
	EXPECT_FALSE(before.everything);
	// asked for: its first take says everything (what came before was not listed), whatever was told since
	log.ListForMapCells();
	log.Moved(b);
	const auto first = log.TakeForMapCells();
	EXPECT_TRUE(first.everything);
	EXPECT_TRUE(first.moved.empty());
	// then each tell goes to both lists, each taken apart: the pick's still holds a (told before) and b
	log.Moved(b);
	log.Moved(a);
	EXPECT_EQ(Moved(log.TakeForMapCells()), (std::vector {b, a}));
	EXPECT_EQ(Moved(log.Take()), (std::vector {a, b}));
	log.Moved(a);
	EXPECT_EQ(Moved(log.Take()), (std::vector {a}));
	EXPECT_EQ(Moved(log.TakeForMapCells()), (std::vector {a}));
	// everything told reaches both, and a second ask changes nothing
	log.Everything();
	log.ListForMapCells();
	EXPECT_TRUE(log.TakeForMapCells().everything);
	EXPECT_TRUE(log.Take().everything);
	EXPECT_FALSE(log.TakeForMapCells().everything);
}

TEST(PlacementLog, AThingMadeAtAGoneThingsIndexIsListedToo)
{
	PlacementLog log;
	const auto gone = entt::entity {7};
	const auto made = entt::entt_traits<entt::entity>::construct(7u, 1u);
	ASSERT_EQ(entt::to_entity(gone), entt::to_entity(made));
	log.Moved(gone);
	log.Moved(made);
	EXPECT_EQ(Moved(log.Take()), (std::vector {gone, made}));
}

TEST(PlacementLog, EverythingIsTakenOnceAndTheThingsToldWithItAreNotListed)
{
	PlacementLog log;
	log.Moved(entt::entity {1});
	log.Everything();
	log.Moved(entt::entity {2});
	const auto taken = log.Take();
	EXPECT_TRUE(taken.everything);
	EXPECT_EQ(Moved(taken), (std::vector {entt::entity {1}}));
	const auto next = log.Take();
	EXPECT_FALSE(next.everything);
	EXPECT_TRUE(next.moved.empty());
}

TEST(PlacementLog, TheRegistryTellsItOfAPlaceAndAMeshMadeReplacedAndGoneAndOfItsReset)
{
	const test::RestoreService<Locator::placementLog> keepLog;
	auto& log = Locator::placementLog::emplace<PlacementLog>();
	ecs::Registry registry;
	const auto thing = registry.Create();
	registry.Assign<ecs::components::Transform>(thing, glm::vec3(1.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	EXPECT_EQ(Moved(log.Take()), (std::vector {thing}));
	registry.AssignOrReplace<ecs::components::Transform>(thing, glm::vec3(2.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	EXPECT_EQ(Moved(log.Take()), (std::vector {thing}));
	registry.Assign<ecs::components::Mesh>(thing, ecs::components::Mesh {});
	EXPECT_EQ(Moved(log.Take()), (std::vector {thing}));
	registry.Destroy(thing);
	EXPECT_EQ(Moved(log.Take()), (std::vector {thing}));
	const auto other = registry.Create();
	registry.Assign<ecs::components::Transform>(other, glm::vec3(1.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Reset();
	EXPECT_TRUE(log.Take().everything);
}

TEST(PlacementLog, AWriteInPlaceItsPlacingAgainAndACreatureHoldingItTellItButNotALookMarked)
{
	const test::RestoreService<Locator::placementLog> keepLog;
	auto& log = Locator::placementLog::emplace<PlacementLog>();
	ecs::Registry registry;
	const auto tree = registry.Create();
	registry.Assign<ecs::components::Transform>(tree, glm::vec3(1.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	(void)log.Take();
	// a size written in place, the value given back
	auto& transform = registry.Get<ecs::components::Transform>(registry.Moving(tree));
	transform.scale = registry.Placed(tree, glm::vec3(2.0f));
	EXPECT_EQ(transform.scale, glm::vec3(2.0f));
	EXPECT_EQ(Moved(log.Take()), (std::vector {tree}));
	// a mark for the draw alone tells nothing (looks change far more often than places)
	registry.SetDirty(tree);
	EXPECT_TRUE(log.Take().moved.empty());
	// taken up by a creature, and let go
	registry.Assign<ecs::components::HeldByCreature>(tree, ecs::components::HeldByCreature {});
	EXPECT_EQ(Moved(log.Take()), (std::vector {tree}));
	registry.Remove<ecs::components::HeldByCreature>(tree);
	EXPECT_EQ(Moved(log.Take()), (std::vector {tree}));
	// put into the physics (the pick keeps it apart from then on)
	registry.Assign<ecs::components::InPhysics>(tree);
	EXPECT_EQ(Moved(log.Take()), (std::vector {tree}));
	// placed again
	registry.AssignOrReplace<ecs::components::ObjectMatrix>(tree, ecs::components::ObjectMatrix {});
	EXPECT_EQ(Moved(log.Take()), (std::vector {tree}));
}
