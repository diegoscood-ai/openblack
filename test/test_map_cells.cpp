/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The ordered object lists of the map cells (ECS/MapCells): which types count as fixed, the insert of fixed objects
// (head of the fixed list) and of other objects (tail of the fixed list / head of the mobile one), the removal, the
// cells of a collide shape, FindType, IsFixed, MoveMapObject, the searches and the town walks, and what is never filed
// (a whale) or not moved by Sync (an object walking a path).

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>
#include <vector>

#include <EDTFile.h>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "3D/CameraTrack.h"
#include "Common/GameDistance.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/CarriedByTornado.h"
#include "ECS/Components/ComputerHand.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Forest.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/GroundPrint.h"
#include "ECS/Components/MagicFireBall.h"
#include "ECS/Components/MagicShield.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/OneOffSpellSeed.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Shark.h"
#include "ECS/Components/StreetLantern.h"
#include "ECS/Components/TeleportStone.h"
#include "ECS/Components/Temple.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/TownDesireFlag.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/WalkPath.h"
#include "ECS/Components/WorshipSite.h"
#include "ECS/Fire/FireObjectTraits.h"
#include "ECS/MapCells.h"
#include "ECS/MapCellsLists.h"
#include "ECS/MapCollide.h"
#include "ECS/MemberLists.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/Registry.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "support/LandFakes.h"
#include "support/MapFakes.h"
#include "support/RestoreService.h"
#include "support/TestServices.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::components;

namespace
{
/// A walk along a straight two-point track, for the things that only need to be walking one
WalkPath AStraightWalk()
{
	auto track = std::make_shared<edt::EDTTrack>();
	for (auto* way : {&track->position, &track->focus})
	{
		way->points = {std::array {0.0f, 0.0f, 0.0f}, std::array {10.0f, 0.0f, 0.0f}};
		way->handles = {{std::array {10.0f / 3.0f, 0.0f, 0.0f}, std::array {20.0f / 3.0f, 0.0f, 0.0f}}};
		way->times = {0.0f, 1000.0f};
		way->speeds = {10.0f, 10.0f};
		way->duration = 1000;
	}
	auto walk = camera_track::StartWalk(*track, true, 0.0f, 1.0f);
	return {.track = std::move(track), .walk = std::move(walk)};
}

class MapCells: public ::testing::Test
{
protected:
	void SetUp() override
	{
		test::EmplaceMapAndVillagerDefaults();
		Locator::entitiesRegistry::emplace<ecs::Registry>();
		openblack::test::EmplaceWorldSystems();
		map_cells::Clear();
		object_index::OnLoadMap();
	}
	void TearDown() override
	{
		map_cells::Clear();
		Locator::entitiesRegistry::reset();
		openblack::test::ResetWorldSystems();
		test::ResetMapAndVillagerDefaults();
	}

	static Registry& Reg() { return Locator::entitiesRegistry::value(); }

	static entt::entity Make(const glm::vec3& position)
	{
		const auto e = Reg().Create();
		object_index::Assign(e);
		Reg().Assign<Transform>(e, position, glm::mat3(1.0f), glm::vec3(1.0f));
		return e;
	}
	/// A MultiMapFixed (MobileStatic, type 28 MOBILE_STATIC without info.dat)
	static entt::entity Rock(const glm::vec3& p)
	{
		const auto e = Make(p);
		Reg().Assign<MobileStatic>(e);
		return e;
	}
	/// A SingleMapFixed (type 6 FOREST_TREE)
	static entt::entity TreeAt(const glm::vec3& p)
	{
		const auto e = Make(p);
		Reg().Assign<Tree>(e);
		return e;
	}
	/// An Object of a fixed type (21 POT: the tail of the fixed list)
	static entt::entity PotAt(const glm::vec3& p)
	{
		const auto e = Make(p);
		Reg().Assign<Pot>(e);
		return e;
	}
	/// An Object of a mobile type (4 ANIMAL)
	static entt::entity AnimalAt(const glm::vec3& p)
	{
		const auto e = Make(p);
		Reg().Assign<Animal>(e);
		return e;
	}
	static std::vector<entt::entity> Fixed(glm::ivec2 cell)
	{
		std::vector<entt::entity> list;
		for (auto e = map_cells::FirstFixed(cell); e != entt::null; e = map_cells::GetMapChild(e, cell))
		{
			list.push_back(e);
		}
		return list;
	}
	static std::vector<entt::entity> Mobile(glm::ivec2 cell)
	{
		std::vector<entt::entity> list;
		for (auto e = map_cells::FirstMobile(cell); e != entt::null; e = map_cells::GetMapChild(e, cell))
		{
			list.push_back(e);
		}
		return list;
	}
};

using V = std::vector<entt::entity>;
const glm::vec3 k_P(55.0f, 0.0f, 55.0f); // cell (5, 5)
const glm::ivec2 k_C(5, 5);
const entt::entity k_Null = entt::null; // gtest cannot print entt::null_t
} // namespace

TEST(MapCellsTable, CountsAsFixedIsTheExeTable)
{
	// the types the original game counts as fixed
	const std::vector<int> fixed = {0,  6,  7,  8,  9,  11, 12, 14, 18, 19, 21, 22, 23, 24, 25, 26,
	                                28, 29, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 43, 44};
	for (int t = 0; t < 45; ++t)
	{
		const bool expected = std::find(fixed.begin(), fixed.end(), t) != fixed.end();
		EXPECT_EQ(map_cells::CountsAsFixed(static_cast<ObjectType>(t)), expected) << t;
	}
	// an unsigned range check: -1, -2 and 45 give 0
	EXPECT_FALSE(map_cells::CountsAsFixed(ObjectType::Any));
	EXPECT_FALSE(map_cells::CountsAsFixed(ObjectType::Invalid));
	EXPECT_FALSE(map_cells::CountsAsFixed(static_cast<ObjectType>(45)));
}

TEST_F(MapCells, FixedListHeadForFixedTailForObjects)
{
	const auto a = Rock(k_P);
	const auto p1 = PotAt(k_P);
	const auto b = Rock(k_P);
	const auto p2 = PotAt(k_P);
	for (const auto e : {a, p1, b, p2})
	{
		map_cells::InsertMapObject(e);
	}
	EXPECT_EQ(Fixed(k_C), (V {b, a, p1, p2}));
	EXPECT_TRUE(Mobile(k_C).empty());
	// the walk: the fixed list, then the mobile one
	const auto animal = AnimalAt(k_P);
	map_cells::InsertMapObject(animal);
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {b, a, p1, p2, animal}));
	map_cells::RemoveMapObject(a); // the middle
	EXPECT_EQ(Fixed(k_C), (V {b, p1, p2}));
	map_cells::RemoveMapObject(b);  // the head
	map_cells::RemoveMapObject(p2); // the tail
	EXPECT_EQ(Fixed(k_C), (V {p1}));
	EXPECT_EQ(map_cells::GetMapChild(p1, k_C), k_Null);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, MobileListHeadDoublyLinked)
{
	const auto v1 = AnimalAt(k_P);
	const auto v2 = AnimalAt(k_P);
	const auto v3 = AnimalAt(k_P);
	for (const auto e : {v1, v2, v3})
	{
		map_cells::InsertMapObject(e);
	}
	EXPECT_EQ(Mobile(k_C), (V {v3, v2, v1}));
	map_cells::RemoveMapObject(v2);
	EXPECT_EQ(Mobile(k_C), (V {v3, v1}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	map_cells::RemoveMapObject(v3);
	EXPECT_EQ(Mobile(k_C), (V {v1}));
	map_cells::InsertMapObject(v2);
	EXPECT_EQ(Mobile(k_C), (V {v2, v1}));
	map_cells::RemoveMapObject(v1); // the tail
	EXPECT_EQ(Mobile(k_C), (V {v2}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, MultiCellObjectInEveryCellOfItsShape)
{
	// a circle of 3 m at (10, 10): the 7.1 m circles of the four cells around it touch it; reach 4 -> cells 0..1
	test::FakeMapShapeProvider shapeProvider;
	shapeProvider.meshShape = [](entt::entity, map_collide::Shape& shape, float& reach) {
		shape = {{10.0f, 10.0f}, 3.0f, {}, 0.0f, "test"};
		reach = 4.0f;
		return true;
	};
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapeProvider);
	const auto under = PotAt(glm::vec3(5.0f, 0.0f, 15.0f)); // cell (0, 1)
	map_cells::InsertMapObject(under);
	const auto house = Rock(glm::vec3(10.0f, 0.0f, 10.0f));
	map_cells::InsertMapObject(house);
	EXPECT_EQ(map_cells::CellsOf(house), (std::vector<glm::ivec2> {{0, 0}, {0, 1}, {1, 0}, {1, 1}}));
	for (const auto cell : {glm::ivec2(0, 0), glm::ivec2(0, 1), glm::ivec2(1, 0), glm::ivec2(1, 1)})
	{
		EXPECT_EQ(map_cells::FirstFixed(cell), house);
		EXPECT_TRUE(map_cells::IsFixed(cell));
	}
	EXPECT_EQ(map_cells::GetMapChild(house, {0, 1}), under); // its own next per cell
	EXPECT_EQ(map_cells::GetMapChild(house, {1, 1}), k_Null);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	map_cells::RemoveMapObject(house);
	EXPECT_EQ(map_cells::FirstFixed({0, 1}), under);
	EXPECT_EQ(map_cells::FirstFixed({1, 1}), k_Null);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST(MapCellsDescriptor, CellsOrderClipFallbackAndCut)
{
	// x outer, z inner
	const map_collide::Shape round {{10.0f, 10.0f}, 3.0f, {}, 0.0f, "round"};
	EXPECT_EQ(map_cells::DescriptorCells(round, 4.0f), (std::vector<glm::ivec2> {{0, 0}, {0, 1}, {1, 0}, {1, 1}}));
	// truncated towards 0: (12 - 4) * 0.1 = 0.8 -> 0, (12 + 4) * 0.1 = 1.6 -> 1
	const map_collide::Shape small {{12.0f, 12.0f}, 0.5f, {}, 0.0f, "small"};
	EXPECT_EQ(map_cells::DescriptorCells(small, 4.0f), (std::vector<glm::ivec2> {{1, 1}}));
	// x0 < 0 and x1 >= 0: x0 = 0 (only a clip, the box keeps x1)
	const map_collide::Shape edge {{2.0f, 55.0f}, 3.0f, {}, 0.0f, "edge"};
	const auto edgeCells = map_cells::DescriptorCells(edge, 15.0f);
	ASSERT_FALSE(edgeCells.empty());
	EXPECT_EQ(edgeCells.front().x, 0);
	// both < 0: x0 = x1 = 0; the circle at (5, z) misses a shape at x -15, so the middle cell (0, 5) is the fallback
	const map_collide::Shape off {{-15.0f, 55.0f}, 0.5f, {}, 0.0f, "off"};
	EXPECT_EQ(map_cells::DescriptorCells(off, 2.0f), (std::vector<glm::ivec2> {{0, 5}}));
	// no cell hits (the children are far away): the middle, ((w / 2) d) + d / 2. 3 x 2 and 2 x 3 boxes
	const map_collide::Shape miss32 {{15.0f, 10.0f}, 1.0f, {{1000.0f, 1000.0f}}, 0.1f, "miss"};
	EXPECT_EQ(map_cells::DescriptorCells(miss32, 9.0f), (std::vector<glm::ivec2> {{1, 1}}));
	const map_collide::Shape miss23 {{10.0f, 15.0f}, 1.0f, {{1000.0f, 1000.0f}}, 0.1f, "miss"};
	EXPECT_EQ(map_cells::DescriptorCells(miss23, 9.0f), (std::vector<glm::ivec2> {{1, 1}}));
	// the middle off the map (x 512): there is no cell there and InsertMapObject stops (nothing)
	const map_collide::Shape past {{5125.0f, 10.0f}, 1.0f, {{1000.0f, 1000.0f}}, 0.1f, "past"};
	EXPECT_TRUE(map_cells::DescriptorCells(past, 9.0f).empty());
	// cells past 512 are never tested: only the ones on the map are marked
	const map_collide::Shape border {{5118.0f, 10.0f}, 6.0f, {}, 0.0f, "border"};
	for (const auto cell : map_cells::DescriptorCells(border, 7.0f))
	{
		EXPECT_LT(cell.x, 512);
	}
}

TEST_F(MapCells, FindTypeTwoContracts)
{
	const auto rock = Rock(k_P);
	const auto pot = PotAt(k_P);
	const auto tree = TreeAt(k_P);
	const auto animal = AnimalAt(k_P);
	for (const auto e : {rock, pot, tree, animal})
	{
		map_cells::InsertMapObject(e);
	}
	// ANY: the fixed list (tree, rock heads; pot tail), then the mobile one
	V any;
	for (auto o = map_cells::FindType(k_C, ObjectType::Any); o != entt::null; o = map_cells::FindType(k_C, ObjectType::Any, o))
	{
		any.push_back(o);
	}
	EXPECT_EQ(any, (V {tree, rock, pot, animal}));
	// POT 21 counts as fixed: only the fixed list
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Pot), pot);
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Pot, pot), k_Null);
	// ANIMAL 4: only the mobile list
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Animal), animal);
	// after: from its child
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::MobileStatic, tree), rock);
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::ForestTree, tree), k_Null);
	// off the map
	EXPECT_EQ(map_cells::FindType({512, 0}, ObjectType::Any), k_Null);
	EXPECT_EQ(map_cells::FindFixedOnMap(k_C), rock);
}

TEST_F(MapCells, IsFixedLooksAtTheHeadOnly)
{
	const auto tree = TreeAt(k_P);
	map_cells::InsertMapObject(tree);
	EXPECT_FALSE(map_cells::IsFixed(k_C)); // a SingleMapFixed
	const auto rock = Rock(k_P);
	map_cells::InsertMapObject(rock);
	EXPECT_TRUE(map_cells::IsFixed(k_C)); // a MultiMapFixed at the head
	const auto young = TreeAt(k_P);
	map_cells::InsertMapObject(young);
	EXPECT_FALSE(map_cells::IsFixed(k_C)); // a new tree over it
	// a pot goes to the tail: the head stays
	const auto pot = PotAt(k_P);
	map_cells::InsertMapObject(pot);
	EXPECT_FALSE(map_cells::IsFixed(k_C));
}

TEST_F(MapCells, MoveMapObjectOnlyOnACellChange)
{
	const auto a = AnimalAt(k_P);
	const auto b = AnimalAt(k_P);
	map_cells::InsertMapObject(a);
	map_cells::InsertMapObject(b);
	ASSERT_EQ(Mobile(k_C), (V {b, a}));
	// the same cell: the position changes, the list doesn't
	map_cells::MoveMapObject(a, glm::vec3(58.0f, 0.0f, 51.0f));
	EXPECT_EQ(Mobile(k_C), (V {b, a}));
	EXPECT_FLOAT_EQ(Reg().Get<Transform>(a).position.x, 58.0f);
	// another cell: the head of the new one
	const auto c = AnimalAt(glm::vec3(65.0f, 0.0f, 55.0f));
	map_cells::InsertMapObject(c);
	map_cells::MoveMapObject(a, glm::vec3(66.0f, 0.0f, 55.0f));
	EXPECT_EQ(Mobile(k_C), (V {b}));
	EXPECT_EQ(Mobile({6, 5}), (V {a, c}));
	// a MultiMapFixed: the same map position does nothing; another goes to the head
	const auto r1 = Rock(k_P);
	const auto r2 = Rock(k_P);
	map_cells::InsertMapObject(r1);
	map_cells::InsertMapObject(r2);
	ASSERT_EQ(Fixed(k_C), (V {r2, r1}));
	map_cells::MoveMapObject(r1, k_P);
	EXPECT_EQ(Fixed(k_C), (V {r2, r1}));
	map_cells::MoveMapObject(r1, glm::vec3(56.0f, 0.0f, 55.0f));
	EXPECT_EQ(Fixed(k_C), (V {r1, r2}));
	// a new angle or scale: to the head even in place
	map_cells::OnAnglesOrScaleChanged(r2);
	EXPECT_EQ(Fixed(k_C), (V {r2, r1}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, APlainPositionSetLeavesTheObjectInItsCells)
{
	// a script's move of a thing that is not alive sets its position alone: a rock and a pot stay filed in the cell
	// they were in, turn after turn, while they stand there
	const auto rock = Rock(k_P);
	const auto pot = PotAt(k_P);
	map_cells::InsertMapObject(rock);
	map_cells::InsertMapObject(pot);
	ASSERT_EQ(Fixed(k_C), (V {rock, pot}));
	const glm::vec3 there(65.0f, 0.0f, 55.0f);
	map_cells::SetPositionKeepingCells(rock, there);
	map_cells::SetPositionKeepingCells(pot, there);
	EXPECT_EQ(Reg().Get<Transform>(rock).position, there);
	EXPECT_EQ(Reg().Get<Transform>(pot).position, there);
	map_cells::Sync();
	map_cells::Sync();
	EXPECT_EQ(Fixed(k_C), (V {rock, pot}));
	EXPECT_TRUE(map_cells::ObjectsInCell({6, 5}).empty());
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// moved again by anything else: refiled where it now is
	Reg().Get<Transform>(pot).position = glm::vec3(75.0f, 0.0f, 55.0f);
	map_cells::Sync();
	EXPECT_EQ(Fixed(k_C), (V {rock}));
	EXPECT_EQ(Fixed({7, 5}), (V {pot}));
	// a turn still sends the rock to the cells of where it now stands
	map_cells::OnAnglesOrScaleChanged(rock);
	EXPECT_TRUE(Fixed(k_C).empty());
	EXPECT_EQ(Fixed({6, 5}), (V {rock}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// a thing in no cell just takes the position
	const auto loose = Make(k_P);
	map_cells::SetPositionKeepingCells(loose, there);
	EXPECT_EQ(Reg().Get<Transform>(loose).position, there);
}

TEST_F(MapCells, SyncInsertsByCreationIndexAndPrunes)
{
	const auto a = AnimalAt(k_P);
	const auto b = AnimalAt(k_P);
	const auto c = AnimalAt(k_P);
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {c, b, a})); // a first (the oldest), so it ends last
	// moved by an owner without hooks: the head of the new cell at the next Sync
	Reg().Get<Transform>(a).position = glm::vec3(75.0f, 0.0f, 55.0f);
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {c, b}));
	EXPECT_EQ(Mobile({7, 5}), (V {a}));
	// deleted
	Reg().Destroy(b);
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {c})); // the readers skip it at once
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {c}));
	// held out (a tornado carries it): out at once, back at the head when let go
	const auto d = AnimalAt(k_P);
	map_cells::Sync();
	ASSERT_EQ(Mobile(k_C), (V {d, c}));
	map_cells::RemoveMapObject(c);
	Reg().Assign<components::CarriedByTornado>(c); // carried
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {d}));
	Reg().Remove<components::CarriedByTornado>(c); // let go: Sync puts it back
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {c, d}));
	// a tree felled into a dead tree (same entity, another class): out and in again as a MultiMapFixed
	const auto tree = TreeAt(k_P);
	map_cells::Sync();
	EXPECT_EQ(map_cells::KindOf(tree), map_cells::InsertKind::SingleMapFixed);
	Reg().Remove<Tree>(tree);
	Reg().Assign<DeadTree>(tree);
	map_cells::Sync();
	EXPECT_EQ(map_cells::KindOf(tree), map_cells::InsertKind::MultiMapFixed);
	EXPECT_TRUE(map_cells::IsFixed(k_C));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

// Sync's first pass over the changed links only takes out the same objects in the same order as the whole pass, for
// every kind of change it must hear of: each component it reads gained or lost, the read filter's lists entered and
// left, a deletion, an object filed by a hook between turns, and the registry emptied
TEST_F(MapCells, TheChangedLinksFirstPassIsTheWholePass)
{
	// the two passes on the same state, then the turn's sync
	const auto turn = [](const char* what) {
		const map_cells::lists::ReadFilter filter;
		const auto whole = map_cells::FirstPassOut(Reg(), filter, false);
		const auto changed = map_cells::FirstPassOut(Reg(), filter, true);
		EXPECT_EQ(changed, whole) << what;
		map_cells::Sync();
		EXPECT_EQ(map_cells::CheckConsistency(), 0u) << what;
	};
	std::vector<entt::entity> animals;
	for (int i = 0; i < 8; ++i)
	{
		animals.push_back(AnimalAt(k_P + glm::vec3(static_cast<float>(i) * 10.0f, 0.0f, 0.0f)));
	}
	const auto tree = TreeAt(k_P);
	const auto rock = Rock(k_P + glm::vec3(0.0f, 0.0f, 30.0f));
	const auto pot = PotAt(k_P + glm::vec3(0.0f, 0.0f, 50.0f));
	turn("new objects");
	turn("nothing changed");
	// each component the pass reads, gained and lost
	Reg().Assign<Unavailable>(animals[0]);
	Reg().Assign<CarriedByTornado>(animals[1]);
	Reg().Assign<MagicFireBall>(animals[2]);
	Reg().Remove<Tree>(tree);
	Reg().Assign<DeadTree>(tree);
	Reg().Assign<Shark>(pot);
	turn("components gained");
	Reg().Remove<Unavailable>(animals[0]);
	Reg().Remove<CarriedByTornado>(animals[1]);
	Reg().Remove<MagicFireBall>(animals[2]);
	Reg().Remove<Shark>(pot);
	turn("components lost");
	Reg().Remove<Transform>(animals[3]);
	turn("its transform lost");
	// the read filter's lists: a computer hand's and a creature's held object, then let go
	const auto hand = Reg().Create();
	Reg().Assign<ComputerHand>(hand).heldObject = animals[4];
	const auto creature = Reg().Create();
	Reg().Assign<CreatureHeldObject>(creature).object = animals[5];
	turn("held");
	Reg().Get<ComputerHand>(hand).heldObject = entt::null;
	Reg().Get<CreatureHeldObject>(creature).object = entt::null;
	turn("let go");
	// a deletion, and an object filed by a hook between turns that leaves the map before the next one
	Reg().Destroy(animals[6]);
	const auto hooked = AnimalAt(k_P);
	map_cells::InsertMapObject(hooked);
	Reg().Assign<Unavailable>(hooked);
	turn("deleted and hooked");
	// a component the pass does not read changes nothing it takes out
	Reg().Assign<CreatureHeldObject>(rock);
	turn("another component");
	// the registry emptied: every link is tested again
	Reg().Reset();
	turn("registry emptied");
	EXPECT_EQ(map_cells::ObjectCount(), 0u);
}

TEST_F(MapCells, SyncLeavesHookedOrderAlone)
{
	const auto old = AnimalAt(k_P);
	map_cells::Sync();
	const auto hooked = AnimalAt(k_P);
	map_cells::InsertMapObject(hooked);
	map_cells::Sync(); // nothing to do
	EXPECT_EQ(Mobile(k_C), (V {hooked, old}));
	EXPECT_EQ(map_cells::ObjectCount(), 2u);
}

TEST_F(MapCells, SyncTakesWhatKindOfAndTheFilterSay)
{
	// Sync looks each storage up once per pass: it must agree with KindOf and the read filter for every class, for the
	// entities it skips, and for a storage that only appears after an earlier Sync
	const auto with = [](auto component) {
		const auto e = Make(k_P);
		Reg().Assign<decltype(component)>(e);
		return e;
	};
	const std::vector<entt::entity> in {
	    with(Field {}), with(DeadTree {}),      with(Fragment {}), with(TeleportStone {}),   with(MobileStatic {}),
	    with(Tree {}),  with(StreetLantern {}), with(Pot {}),      with(OneOffSpellSeed {}), with(Animal {})};
	const auto bare = Make(k_P);           // no class
	const auto fireBall = with(Animal {}); // a fireball never enters the map
	Reg().Assign<MagicFireBall>(fireBall);
	const auto unavailable = with(Animal {}); // being deleted
	Reg().Assign<Unavailable>(unavailable);
	const auto carried = with(Animal {}); // out of the map while a storm carries it
	Reg().Assign<CarriedByTornado>(carried);
	map_cells::Sync();
	for (const auto e : in)
	{
		EXPECT_NE(map_cells::KindOf(e), map_cells::InsertKind::None);
		EXPECT_TRUE(map_cells::IsObjectInMap(e));
	}
	for (const auto e : {bare, fireBall, unavailable})
	{
		EXPECT_EQ(map_cells::KindOf(e), map_cells::InsertKind::None);
		EXPECT_FALSE(map_cells::IsObjectInMap(e));
	}
	EXPECT_EQ(map_cells::KindOf(carried), map_cells::InsertKind::Object);
	EXPECT_FALSE(map_cells::IsObjectInMap(carried));
	EXPECT_EQ(map_cells::ObjectCount(), in.size());
	// a class whose storage the registry did not have at the last Sync
	const auto shield = with(MagicShield {});
	map_cells::Sync();
	EXPECT_TRUE(map_cells::IsObjectInMap(shield));
	// a linked object that becomes unavailable or carried leaves at the next Sync
	Reg().Assign<Unavailable>(in.front());
	Reg().Assign<CarriedByTornado>(in.back());
	map_cells::Sync();
	EXPECT_FALSE(map_cells::IsObjectInMap(in.front()));
	EXPECT_FALSE(map_cells::IsObjectInMap(in.back()));
	EXPECT_EQ(map_cells::ObjectCount(), in.size() - 1);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, AThingShownOnlyAsAPrintNeverEntersTheMap)
{
	// the holder of a singing stone: a mobile static that shows only as a print on the land, kept out of the map's
	// cells by the hook and by Sync, so no search of the map finds it
	const auto holder = Make(k_P);
	Reg().Assign<MobileStatic>(holder, MobileStaticInfo::SingingStoneBase);
	Reg().Assign<components::GroundPrint>(holder);
	const auto stone = Make(k_P);
	Reg().Assign<MobileStatic>(stone, MobileStaticInfo::SingingStone_1);
	map_cells::InsertMapObject(holder);
	map_cells::Sync();
	EXPECT_EQ(map_cells::KindOf(holder), map_cells::InsertKind::None);
	EXPECT_FALSE(map_cells::IsObjectInMap(holder));
	EXPECT_TRUE(map_cells::IsObjectInMap(stone));
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {stone}));
	// taking it out of a map it is not in does nothing
	map_cells::RemoveMapObject(holder);
	EXPECT_EQ(map_cells::ObjectCount(), 1u);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, TownsByPlayerThenAge)
{
	const auto town = [](uint32_t id, PlayerNames owner, glm::vec3 p, Tribe tribe) {
		const auto e = Make(p);
		auto& t = Reg().Assign<Town>(e);
		t.id = id;
		t.owner = owner;
		// the order the town joined its owner's list (TownsOf sorts by it)
		t.ownerListStamp = id + 1;
		Reg().Assign<Tribe>(e, tribe);
		return e;
	};
	const auto neutral = town(0, PlayerNames::NEUTRAL, glm::vec3(100.0f, 0.0f, 0.0f), Tribe::NORSE);
	const auto p1b = town(3, PlayerNames::PLAYER_TWO, glm::vec3(100.0f, 0.0f, 0.0f), Tribe::CELTIC);
	const auto p0b = town(2, PlayerNames::PLAYER_ONE, glm::vec3(300.0f, 0.0f, 0.0f), Tribe::CELTIC);
	const auto p0a = town(1, PlayerNames::PLAYER_ONE, glm::vec3(100.0f, 0.0f, 0.0f), Tribe::NORSE);
	V order;
	map_cells::ForEachTown([&order](entt::entity t) {
		order.push_back(t);
		return true;
	});
	EXPECT_EQ(order, (V {p0a, p0b, p1b, neutral}));
	EXPECT_EQ(map_cells::TownsOf(PlayerNames::PLAYER_ONE), (V {p0a, p0b}));
	const auto at = map_coords::FromMetres(glm::vec2(0.0f, 0.0f));
	// three towns at the same distance: the first of the walk (strict <)
	EXPECT_EQ(map_cells::GetNearestTown(at, 500.0f), p0a);
	// SpellShield's 500 finds a town 300 m away; a radius at the distance does not
	const auto far = map_coords::FromMetres(glm::vec2(600.0f, 0.0f));
	EXPECT_EQ(map_cells::GetNearestTown(far, 500.0f), p0b);
	const float d = game_math::GetDistanceInMetres(far, map_coords::FromMetres(glm::vec2(300.0f, 0.0f)));
	EXPECT_EQ(map_cells::GetNearestTown(far, d), k_Null);
	// a tribe
	EXPECT_EQ(map_cells::GetNearestTownToPos(at, Tribe::CELTIC, map_cells::k_AnyAbodeType, 1e9f), p1b);
	EXPECT_EQ(map_cells::GetNearestTownToPos(at, std::nullopt, map_cells::k_AnyAbodeType, 1e9f), p0a);
	// the global list (newest first: a new town goes to the head): the first always, then strictly nearer;
	// p0a (made last) is first and the others are not nearer
	EXPECT_EQ(map_cells::FindNearestTownInList(at), p0a);
}

TEST_F(MapCells, FindNearForScriptAndSpiral)
{
	const auto near = PotAt(glm::vec3(52.0f, 0.0f, 52.0f));
	const auto farther = PotAt(glm::vec3(75.0f, 0.0f, 55.0f));
	map_cells::Sync();
	const auto at = map_coords::FromMetres(glm::vec2(55.0f, 55.0f));
	const auto any = [](entt::entity) { return true; };
	EXPECT_EQ(map_cells::FindNearForScript(at, any, 30.0f), near);
	EXPECT_EQ(map_cells::FindNearForScript(
	              at, [near](entt::entity e) { return e != near; }, 30.0f),
	          farther);
	// the square only: not cut at r inside it (the cell of 75 is within +-25 m), nothing outside it
	EXPECT_EQ(map_cells::FindNearForScript(
	              at, [near](entt::entity e) { return e != near; }, 15.0f),
	          farther);
	EXPECT_EQ(map_cells::FindNearForScript(
	              at, [near](entt::entity e) { return e != near; }, 5.0f),
	          k_Null);
	// the spiral: d < r, excluded
	EXPECT_EQ(map_cells::FindNearestInSpiral(at, any, 30.0f), near);
	EXPECT_EQ(map_cells::FindNearestInSpiral(at, any, 30.0f, near), farther);
	EXPECT_EQ(map_cells::FindNearestInSpiral(at, any, 4.0f), k_Null);
	// FindNearType: one list (POT: the fixed one), not cut at r
	EXPECT_EQ(map_cells::FindNearType(at, ObjectType::Pot, 30.0f), near);
	EXPECT_EQ(map_cells::FindNearType(at, ObjectType::Any, 30.0f), k_Null); // ANY: the mobile list only
}

// raffclar's cases (0222f9f5, test_script_find.cpp and test_nearest_search.cpp) on our searches
TEST_F(MapCells, FindNearForScriptTheNearestWinsAndTheFirstMetWinsATie)
{
	const auto any = [](entt::entity) { return true; };
	const auto from = map_coords::FromMetres(glm::vec2(25.0f, 25.0f));
	const auto a = PotAt(glm::vec3(26.0f, 0.0f, 25.0f));
	const auto b = PotAt(glm::vec3(24.0f, 0.0f, 25.0f));
	map_cells::InsertMapObject(a);
	map_cells::InsertMapObject(b);
	EXPECT_EQ(map_cells::FindNearForScript(from, any, 1.0f), a);
	const auto c = PotAt(glm::vec3(25.5f, 0.0f, 25.0f));
	map_cells::InsertMapObject(c);
	EXPECT_EQ(map_cells::FindNearForScript(from, any, 1.0f), c);
}

TEST_F(MapCells, GetNearestTownStrictlyWithinTheReach)
{
	const auto town = [](uint32_t id, glm::vec3 p) {
		const auto e = Make(p);
		auto& t = Reg().Assign<Town>(e);
		t.id = id;
		t.owner = PlayerNames::NEUTRAL;
		t.ownerListStamp = id + 1;
		Reg().Assign<Tribe>(e, Tribe::CELTIC);
		return e;
	};
	town(1, glm::vec3(110.0f, 0.0f, 100.0f));
	const auto b = town(2, glm::vec3(95.0f, 0.0f, 100.0f));
	const auto from = map_coords::FromMetres(glm::vec2(100.0f, 100.0f));
	EXPECT_EQ(map_cells::GetNearestTown(from, 10.0f), b);
	EXPECT_EQ(map_cells::GetNearestTown(from, 5.5f), b);
}

TEST_F(MapCells, FindNearestInSpiralCountsOnlyStrictlyWithinTheReach)
{
	const auto any = [](entt::entity) { return true; };
	const auto a = PotAt(glm::vec3(1050.0f, 0.0f, 1000.0f));
	map_cells::InsertMapObject(a);
	const auto from = map_coords::FromMetres(glm::vec2(1000.0f, 1000.0f));
	EXPECT_EQ(map_cells::FindNearestInSpiral(from, any, 50.0f), k_Null);
	EXPECT_EQ(map_cells::FindNearestInSpiral(from, any, 51.0f), a);
}

TEST_F(MapCells, FindNearestInSpiralTheFirstMetWinsATie)
{
	// both in the starting cell, the same distance away: the first kept wins
	const auto any = [](entt::entity) { return true; };
	const auto a = PotAt(glm::vec3(1003.0f, 0.0f, 1000.0f));
	const auto b = PotAt(glm::vec3(1000.0f, 0.0f, 1003.0f));
	map_cells::InsertMapObject(a);
	map_cells::InsertMapObject(b);
	const auto from = map_coords::FromMetres(glm::vec2(1000.0f, 1000.0f));
	EXPECT_EQ(map_cells::FindNearestInSpiral(from, any, 50.0f), a);
}

TEST_F(MapCells, ClassesAsTheVtables)
{
	// MultiMapFixed for the abodes (fields too), the mobile statics and the rocks (DeadTree, Fragment), MagicTeleport
	// (a mobile static); SingleMapFixed for trees and shields; Object for the street lanterns, pots and animals
	const auto with = [](auto component) {
		const auto e = Make(k_P);
		Reg().Assign<decltype(component)>(e);
		return e;
	};
	const auto field = with(Field {});
	const auto dead = with(DeadTree {});
	const auto fragment = with(Fragment {});
	const auto stone = with(TeleportStone {});
	const auto rock = Rock(k_P);
	const auto tree = TreeAt(k_P);
	const auto shield = with(MagicShield {});
	const auto lantern = with(StreetLantern {});
	const auto pot = PotAt(k_P);
	for (const auto e : {field, dead, fragment, stone, rock})
	{
		EXPECT_EQ(map_cells::KindOf(e), map_cells::InsertKind::MultiMapFixed);
	}
	EXPECT_EQ(map_cells::KindOf(tree), map_cells::InsertKind::SingleMapFixed);
	EXPECT_EQ(map_cells::KindOf(shield), map_cells::InsertKind::SingleMapFixed);
	EXPECT_EQ(map_cells::KindOf(lantern), map_cells::InsertKind::Object);
	EXPECT_EQ(map_cells::KindOf(pot), map_cells::InsertKind::Object);
	// the fire's trait is the same class list
	for (const auto e : {field, dead, fragment, stone, rock, tree, shield, lantern, pot})
	{
		EXPECT_EQ(fire::traits::IsMultiCellStatic(e), map_cells::IsMultiCellStaticClass(e));
	}
	// a street lantern is type 28 (inferred): the tail of the fixed list
	map_cells::InsertMapObject(rock);
	map_cells::InsertMapObject(lantern);
	map_cells::InsertMapObject(tree);
	EXPECT_EQ(Fixed(k_C), (V {tree, rock, lantern}));
}

TEST_F(MapCells, AWorshipSitesAltarIsAMultiCellFixedObjectOfItsSitesType)
{
	// the altar is a citadel part, filed as the site is: at the head of the fixed list, of the site's type
	const auto site = Make(k_P);
	Reg().Assign<WorshipSite>(site);
	const auto totem = Make(k_P);
	Reg().Assign<WorshipTotem>(totem, site);
	EXPECT_EQ(map_cells::KindOf(totem), map_cells::InsertKind::MultiMapFixed);
	EXPECT_EQ(map_cells::TypeOf(totem), map_cells::TypeOf(site));
	map_cells::Sync();
	EXPECT_EQ(Fixed(k_C), (V {totem, site}));
}

TEST_F(MapCells, ATownDesireFlagIsAnObjectOfTypePrayerAtTheTailOfTheFixedList)
{
	// a town desire flag's class is a plain object and its type 24 PRAYER (the prayer site's row) counts as fixed
	const auto flag = Make(k_P);
	Reg().Assign<TownDesireFlag>(flag);
	EXPECT_EQ(map_cells::KindOf(flag), map_cells::InsertKind::Object);
	EXPECT_EQ(map_cells::TypeOf(flag), ObjectType::Prayer);
	const auto rock = Rock(k_P);
	const auto pot = PotAt(k_P);
	const auto pot2 = PotAt(k_P);
	const auto animal = AnimalAt(k_P);
	const auto tree = TreeAt(k_P);
	for (const auto e : {rock, pot, flag, pot2, animal, tree})
	{
		map_cells::InsertMapObject(e);
	}
	EXPECT_TRUE(map_cells::IsObjectInMap(flag));
	EXPECT_EQ(Fixed(k_C), (V {tree, rock, pot, flag, pot2}));
	EXPECT_EQ(Mobile(k_C), (V {animal}));
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {tree, rock, pot, flag, pot2, animal}));
	EXPECT_EQ(map_cells::CellsOf(flag), (std::vector<glm::ivec2> {k_C}));
	// no collide data, as the original's object class builds none
	EXPECT_EQ(map_cells::CollideDataOf(flag), nullptr);
	// the walkers that look for a type or a class pass over it; ANY meets it and goes on to the mobile list after the
	// last fixed one
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Pot, pot), pot2);
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Prayer), flag);
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Animal), animal);
	EXPECT_EQ(map_cells::FindFixedOnMap(k_C, tree), rock);
	EXPECT_EQ(map_cells::FindFixedOnMap(k_C, rock), k_Null);
	EXPECT_EQ(map_cells::FindType(k_C, ObjectType::Any, flag), pot2);

	// a storage pit takes it: out of the map, the new position, in again, so at the tail even in the same cell
	map_cells::RemoveMapObject(flag);
	EXPECT_FALSE(map_cells::IsObjectInMap(flag));
	Reg().Get<Transform>(flag).position = glm::vec3(52.0f, 3.0f, 57.0f);
	map_cells::InsertMapObject(flag);
	EXPECT_EQ(Fixed(k_C), (V {tree, rock, pot, pot2, flag}));
	// and to another cell
	map_cells::RemoveMapObject(flag);
	Reg().Get<Transform>(flag).position = glm::vec3(75.0f, 3.0f, 55.0f); // cell (7, 5)
	map_cells::InsertMapObject(flag);
	EXPECT_EQ(Fixed(k_C), (V {tree, rock, pot, pot2}));
	EXPECT_EQ(Fixed({7, 5}), (V {flag}));
	// its draw only raises it and turns it to the eye: the turn's sync leaves it where it is
	auto& transform = Reg().Get<Transform>(flag);
	transform.position.y = 7.4f;
	transform.rotation = glm::mat3(0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f);
	transform.scale = glm::vec3(0.5f);
	map_cells::Sync();
	EXPECT_EQ(Fixed({7, 5}), (V {flag}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// it leaves the map as it goes
	map_cells::RemoveMapObject(flag);
	EXPECT_TRUE(Fixed({7, 5}).empty());
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, ATownDesireFlagCountsAsMovingForGoodOnceAStoreHasTakenIt)
{
	// a 2 m tall box of radius 1
	test::FakeMeshBoxProvider meshBoxes;
	meshBoxes.meshBox = [](entt::id_type) {
		return std::optional(AxisAlignedBoundingBox {{-1.0f, 0.0f, -1.0f}, {1.0f, 2.0f, 1.0f}});
	};
	Locator::meshBoxProvider::emplace<test::FakeMeshBoxProvider>(meshBoxes);
	const auto flag = Make(k_P);
	Reg().Assign<Mesh>(flag, entt::id_type {1}, static_cast<int8_t>(0), static_cast<int8_t>(0));
	Reg().Assign<TownDesireFlag>(flag, TownDesireFlag {.place = k_P, .madeAt = k_P});
	map_cells::InsertMapObject(flag);
	const auto coords = map_coords::FromWorld(k_P);
	const float top = coords.altitude + 2.0f;
	// where it was made it stands in the way of what lands over it
	EXPECT_FLOAT_EQ(map_cells::TallestOverlapping(coords, entt::null, coords, 0.5f, true), top);
	// a store takes it half a metre along, in the same cell: from then on the walk that leaves out moving things
	// leaves it out
	const glm::vec3 onStore(55.5f, 0.0f, 55.0f);
	map_cells::RemoveMapObject(flag);
	Reg().Get<TownDesireFlag>(flag).place = onStore;
	Reg().Get<Transform>(flag).position = onStore;
	map_cells::InsertMapObject(flag);
	EXPECT_EQ(map_cells::TallestOverlapping(coords, entt::null, coords, 0.5f, true), 0.0f);
	EXPECT_FLOAT_EQ(map_cells::TallestOverlapping(coords, entt::null, coords, 0.5f, false),
	                map_coords::FromWorld(onStore).altitude + 2.0f);
}

/// With OPENBLACK_TEST_GAME_PATH: the types come from info.dat (each row's type)
// Integration test: needs the original game data (OPENBLACK_TEST_GAME_PATH); skipped without it
TEST_F(MapCells, TypesFromInfoDat)
{
	const char* game = std::getenv("OPENBLACK_TEST_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_TEST_GAME_PATH not set";
	}
	std::ifstream file(std::filesystem::path(game) / "Scripts" / "info.dat", std::ios::binary);
	ASSERT_TRUE(file.is_open());
	const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	ASSERT_EQ(data.size(), 0x2C + sizeof(InfoConstants));
	auto info = std::make_unique<InfoConstants>();
	std::memcpy(info.get(), data.data() + 0x2C, sizeof(InfoConstants));
	Locator::infoConstants::reset(info.release());
	const auto& c = Locator::infoConstants::value();
	for (const auto& row : c.fieldType)
	{
		EXPECT_EQ(row.type, ObjectType::Field); // so FindType(ABODE) does not see a field (SpellForest NoAbodeCovers)
	}
	for (const auto& row : c.mobileStatic)
	{
		EXPECT_EQ(row.type, ObjectType::MobileStatic);
	}
	for (const auto& row : c.pot)
	{
		EXPECT_EQ(row.type, ObjectType::Pot);
	}
	for (const auto& row : c.tree)
	{
		EXPECT_EQ(row.type, ObjectType::ForestTree);
	}
	for (const auto& row : c.animal)
	{
		EXPECT_EQ(row.type, ObjectType::Animal);
	}
	for (const auto& row : c.villager)
	{
		EXPECT_EQ(row.type, ObjectType::Villager);
	}
	for (const auto& row : c.mapShield)
	{
		EXPECT_EQ(row.type, ObjectType::MapShield);
	}
	EXPECT_EQ(c.fishFarm.type, ObjectType::FishFarm);
	// the town desire flags' row: 24 PRAYER, a type that counts as fixed
	EXPECT_EQ(c.prayerSite.type, ObjectType::Prayer);
	for (const auto& row : c.abode)
	{
		EXPECT_EQ(row.type, ObjectType::Abode);
	}
	// what each class reads
	const auto pot = PotAt(k_P);
	Reg().Get<Pot>(pot).type = PotInfo::FoodPile;
	EXPECT_EQ(map_cells::TypeOf(pot), ObjectType::Pot);
	const auto rock = Rock(k_P);
	EXPECT_EQ(map_cells::TypeOf(rock), ObjectType::MobileStatic);
	const auto tree = TreeAt(k_P);
	EXPECT_EQ(map_cells::TypeOf(tree), ObjectType::ForestTree);
	const auto animal = AnimalAt(k_P);
	EXPECT_EQ(map_cells::TypeOf(animal), ObjectType::Animal);
	// the one-off orb: mobile object row 25 is type 20, so the head of the mobile list
	EXPECT_EQ(c.mobileObject[static_cast<size_t>(MobileObjectInfo::OneOffSpellSeed)].type, ObjectType::MobileObject);
	// the scaffold's row too: a scaffold is no abode to a search for buildings
	EXPECT_EQ(c.mobileObject[static_cast<size_t>(MobileObjectInfo::OldScaffold)].type, ObjectType::MobileObject);
	const auto orb = Make(k_P);
	Reg().Assign<OneOffSpellSeed>(orb);
	EXPECT_EQ(map_cells::TypeOf(orb), ObjectType::MobileObject);
	map_cells::InsertMapObject(orb);
	EXPECT_EQ(map_cells::FirstMobile(k_C), orb);
	// the rows the code takes as (inferred): print them for the record
	std::printf(
	    "mobileObject[OneOffSpellSeed].type %d, mobileObject[Whale].type %d, totemStatue[0] %d, bigForest[0] %d, "
	    "citadelHeart %d, worshipSite[0] %d, spellIcon[0] %d, spellIcon[1] %d, animatedStatic[0] %d, feature[0] %d, "
	    "creature[0] %d\n",
	    static_cast<int>(c.mobileObject[static_cast<size_t>(MobileObjectInfo::OneOffSpellSeed)].type),
	    static_cast<int>(c.mobileObject[static_cast<size_t>(MobileObjectInfo::Whale)].type),
	    static_cast<int>(c.totemStatue[0].type), static_cast<int>(c.bigForest[0].type), static_cast<int>(c.citadelHeart.type),
	    static_cast<int>(c.worshipSite[0].type), static_cast<int>(c.spellIcon[0].type), static_cast<int>(c.spellIcon[1].type),
	    static_cast<int>(c.animatedStatic[0].type), static_cast<int>(c.feature[0].type), static_cast<int>(c.creature[0].type));
	Locator::infoConstants::reset();
}

/// The class part of TypesFromInfoDat on an info table built here: with info constants present, each class takes the
/// type of its own info row (the pot of its pot row, the rock, tree and animal of row 0, the one-off orb of its mobile
/// object row), and the orb's row type puts it at the head of the mobile list
TEST_F(MapCells, TypesFromInfoDatSynthetic)
{
	auto info = std::make_unique<InfoConstants>(); // every row zeroed
	info->pot[static_cast<size_t>(PotInfo::FoodPile)].type = ObjectType::Pot;
	info->mobileStatic[0].type = ObjectType::MobileStatic;
	info->tree[0].type = ObjectType::ForestTree;
	info->animal[0].type = ObjectType::Animal;
	info->mobileObject[static_cast<size_t>(MobileObjectInfo::OneOffSpellSeed)].type = ObjectType::MobileObject;
	info->prayerSite.type = ObjectType::Prayer;
	// the locator only hands out a const table: keep a way to change a row in the middle of the test
	InfoConstants* table = info.get();
	Locator::infoConstants::reset(info.release());

	const auto pot = PotAt(k_P);
	Reg().Get<Pot>(pot).type = PotInfo::FoodPile;
	EXPECT_EQ(map_cells::TypeOf(pot), ObjectType::Pot);
	const auto rock = Rock(k_P);
	EXPECT_EQ(map_cells::TypeOf(rock), ObjectType::MobileStatic);
	const auto tree = TreeAt(k_P);
	EXPECT_EQ(map_cells::TypeOf(tree), ObjectType::ForestTree);
	const auto animal = AnimalAt(k_P);
	EXPECT_EQ(map_cells::TypeOf(animal), ObjectType::Animal);
	// a town desire flag takes the prayer site's row
	const auto flag = Make(k_P);
	Reg().Assign<TownDesireFlag>(flag);
	EXPECT_EQ(map_cells::TypeOf(flag), ObjectType::Prayer);
	table->prayerSite.type = ObjectType::Feature;
	EXPECT_EQ(map_cells::TypeOf(flag), ObjectType::Feature);
	// the row decides, not the class: a tree whose row says another type takes that type
	table->tree[0].type = ObjectType::BigForest;
	EXPECT_EQ(map_cells::TypeOf(tree), ObjectType::BigForest);
	// a dead tree takes the static row "Dead Tree", not its tree's row nor the first static row
	const auto dead = Make(k_P);
	Reg().Assign<DeadTree>(dead, DeadTree {.type = static_cast<TreeInfo>(0)});
	table->mobileStatic[static_cast<size_t>(MobileStaticInfo::DeadTree)].type = ObjectType::Feature;
	EXPECT_EQ(map_cells::TypeOf(dead), ObjectType::Feature);

	const auto orb = Make(k_P);
	Reg().Assign<OneOffSpellSeed>(orb);
	EXPECT_EQ(map_cells::TypeOf(orb), ObjectType::MobileObject);
	map_cells::InsertMapObject(orb);
	EXPECT_EQ(map_cells::FirstMobile(k_C), orb);
	Locator::infoConstants::reset();
}

TEST_F(MapCells, MultiCellRemovalKeepsTheOthersInEveryCell)
{
	// the rock of MultiCellObjectInEveryCellOfItsShape (cells 0..1 x 0..1) between trees: removed from each of its
	// cells (the previous one in a fixed list is found by a walk from the head)
	test::FakeMapShapeProvider shapeProvider;
	shapeProvider.meshShape = [](entt::entity, map_collide::Shape& shape, float& reach) {
		shape = {{10.0f, 10.0f}, 3.0f, {}, 0.0f, "test"};
		reach = 4.0f;
		return true;
	};
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapeProvider);
	const auto below00 = TreeAt(glm::vec3(5.0f, 0.0f, 5.0f));
	const auto below11 = TreeAt(glm::vec3(15.0f, 0.0f, 15.0f));
	map_cells::InsertMapObject(below00);
	map_cells::InsertMapObject(below11);
	const auto rock = Rock(glm::vec3(10.0f, 0.0f, 10.0f));
	map_cells::InsertMapObject(rock);
	const auto above00 = TreeAt(glm::vec3(5.0f, 0.0f, 5.0f));
	map_cells::InsertMapObject(above00);
	ASSERT_EQ(Fixed({0, 0}), (V {above00, rock, below00}));
	ASSERT_EQ(Fixed({1, 1}), (V {rock, below11}));
	ASSERT_EQ(Fixed({0, 1}), (V {rock}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	map_cells::RemoveMapObject(rock);
	EXPECT_EQ(Fixed({0, 0}), (V {above00, below00}));
	EXPECT_EQ(Fixed({1, 1}), (V {below11}));
	EXPECT_TRUE(Fixed({0, 1}).empty());
	EXPECT_TRUE(Fixed({1, 0}).empty());
	EXPECT_FALSE(map_cells::IsObjectInMap(rock));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST(MapCellsFiling, EveryMapClassIsFiledButAWhale)
{
	using map_cells::InsertKind;
	for (const auto kind : {InsertKind::Object, InsertKind::SingleMapFixed, InsertKind::MultiMapFixed, InsertKind::FishFarm})
	{
		EXPECT_TRUE(map_cells::IsFiledInMapCells(kind, false));
		EXPECT_FALSE(map_cells::IsFiledInMapCells(kind, true));
	}
	EXPECT_FALSE(map_cells::IsFiledInMapCells(InsertKind::None, false));
	EXPECT_FALSE(map_cells::IsFiledInMapCells(InsertKind::None, true));
	// a move refiles everything but what walks a path
	EXPECT_TRUE(map_cells::IsRefiledWhenMoved(false));
	EXPECT_FALSE(map_cells::IsRefiledWhenMoved(true));
}

TEST_F(MapCells, AWhaleIsNeverFiled)
{
	// openblack's shark: its class is an Object, but neither the hook nor Sync puts it in a cell
	const auto shark = Make(k_P);
	Reg().Assign<Shark>(shark, k_P, 0.0f);
	EXPECT_EQ(map_cells::KindOf(shark), map_cells::InsertKind::Object);
	map_cells::InsertMapObject(shark);
	EXPECT_FALSE(map_cells::IsObjectInMap(shark));
	map_cells::Sync();
	EXPECT_FALSE(map_cells::IsObjectInMap(shark));
	// and moving it files nothing either
	map_cells::MoveMapObject(shark, glm::vec3(65.0f, 0.0f, 55.0f));
	map_cells::Sync();
	EXPECT_FALSE(map_cells::IsObjectInMap(shark));
	EXPECT_EQ(Reg().Get<Transform>(shark).position, glm::vec3(65.0f, 0.0f, 55.0f));
	EXPECT_TRUE(Mobile(k_C).empty());
	EXPECT_TRUE(Mobile({6, 5}).empty());
	EXPECT_EQ(map_cells::ObjectCount(), 0u);
}

TEST_F(MapCells, AnObjectWalkingAPathStaysInItsCellUntilTheWalkEnds)
{
	// a mobile object filed when it is made, then walked across a cell edge: the walk only sets its position. Its list
	// is the one its type gives; the cell walk reads both
	const auto ball = Make(k_P);
	Reg().Assign<MobileObject>(ball, MobileObjectInfo::Ball);
	map_cells::InsertMapObject(ball);
	ASSERT_EQ(map_cells::ObjectsInCell(k_C), (V {ball}));
	Reg().Assign<WalkPath>(ball, AStraightWalk());
	Reg().Get<Transform>(ball).position = glm::vec3(65.0f, 0.0f, 55.0f);
	map_cells::Sync();
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {ball}));
	EXPECT_TRUE(map_cells::ObjectsInCell({6, 5}).empty());
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// openblack drops the walk when it ends; the next Sync then refiles it
	Reg().Remove<WalkPath>(ball);
	map_cells::Sync();
	EXPECT_TRUE(map_cells::ObjectsInCell(k_C).empty());
	EXPECT_EQ(map_cells::ObjectsInCell({6, 5}), (V {ball}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, MobileMiddleRemovalAndSyncMove)
{
	// the middle of the mobile list (its previous is relinked), then a cell change found by Sync:
	// out of the middle of the old cell, at the head of the new one
	const auto a = AnimalAt(k_P);
	const auto b = AnimalAt(k_P);
	const auto c = AnimalAt(k_P);
	const auto d = AnimalAt(k_P);
	for (const auto e : {a, b, c, d})
	{
		map_cells::InsertMapObject(e);
	}
	ASSERT_EQ(Mobile(k_C), (V {d, c, b, a}));
	map_cells::RemoveMapObject(c);
	EXPECT_EQ(Mobile(k_C), (V {d, b, a}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	const auto there = AnimalAt(glm::vec3(65.0f, 0.0f, 55.0f));
	map_cells::InsertMapObject(there);
	map_cells::InsertMapObject(c);
	ASSERT_EQ(Mobile(k_C), (V {c, d, b, a}));
	Reg().Get<Transform>(b).position = glm::vec3(66.0f, 0.0f, 54.0f);
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {c, d, a}));
	EXPECT_EQ(Mobile({6, 5}), (V {b, there}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// the tail, then the head
	map_cells::RemoveMapObject(a);
	map_cells::RemoveMapObject(c);
	EXPECT_EQ(Mobile(k_C), (V {d}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, HeldOutThenDestroyed)
{
	// a storm carries it (out of the map, CarriedByTornado) and it is deleted before it lands
	const auto a = AnimalAt(k_P);
	const auto b = AnimalAt(k_P);
	const auto rock = Rock(k_P);
	map_cells::Sync();
	ASSERT_EQ(map_cells::ObjectCount(), 3u);
	map_cells::RemoveMapObject(b);
	Reg().Assign<components::CarriedByTornado>(b); // carried
	map_cells::RemoveMapObject(rock);
	Reg().Assign<components::CarriedByTornado>(rock); // carried
	EXPECT_EQ(Mobile(k_C), (V {a}));
	EXPECT_TRUE(Fixed(k_C).empty());
	Reg().Destroy(b);
	Reg().Destroy(rock);
	map_cells::Sync();
	EXPECT_EQ(map_cells::ObjectCount(), 1u);
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {a}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
	// a new entity that reuses a slot is a new object: it enters as one
	const auto fresh = AnimalAt(k_P);
	map_cells::Sync();
	EXPECT_EQ(Mobile(k_C), (V {fresh, a}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, ReadBatchSharesOneSnapshot)
{
	const auto a = AnimalAt(k_P);
	const auto b = AnimalAt(k_P);
	map_cells::Sync();
	{
		const map_cells::ReadBatch outer;
		const map_cells::ReadBatch inner; // nests
		EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {b, a}));
		// held out and invalid are still read live inside a batch
		map_cells::RemoveMapObject(b);
		Reg().Assign<components::CarriedByTornado>(b); // carried
		EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {a}));
		Reg().Remove<components::CarriedByTornado>(b); // let go: Sync puts it back
		Reg().Destroy(a);
		EXPECT_FALSE(map_cells::IsReadable(a));
	}
	map_cells::Sync();
	EXPECT_EQ(map_cells::ObjectsInCell(k_C), (V {b}));
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST(MapCellsReadBatch, WithoutMapCellsItDoesNothing)
{
	// a search that reads no cell (none in bounds) still runs without the game's map cells
	if (Locator::mapCellsSystem::has_value())
	{
		GTEST_SKIP() << "another test left the map cells in the locator";
	}
	{
		const map_cells::ReadBatch batch;
		const map_cells::ReadBatch nested;
	}
	EXPECT_FALSE(Locator::mapCellsSystem::has_value());
}

TEST_F(MapCells, CollideBitsFromTheFixedList)
{
	// no island here, so the landscape part is 1 (no block = water); a type 6 in the fixed list gives 0x20, a type 0x12
	// gives 4; nothing from the mobile list nor the tail's pots
	test::FakeMapShapeProvider shapeProvider;
	shapeProvider.meshShape = [](entt::entity, map_collide::Shape& shape, float& reach) {
		shape = {{10.0f, 10.0f}, 3.0f, {}, 0.0f, "test"};
		reach = 4.0f;
		return true;
	};
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapeProvider);
	const auto at = [](float x, float z) { return map_coords::FromMetres(glm::vec2(x, z)); };
	const auto tree = TreeAt(k_P);
	const auto pot = PotAt(k_P);
	const auto animal = AnimalAt(glm::vec3(65.0f, 0.0f, 55.0f));
	const auto field = Make(glm::vec3(10.0f, 0.0f, 10.0f));
	Reg().Assign<Field>(field);
	for (const auto e : {tree, pot, animal, field})
	{
		map_cells::InsertMapObject(e);
	}
	EXPECT_EQ(map_cells::Collide(at(55.0f, 55.0f)), 0x21u);
	EXPECT_EQ(map_cells::Collide(at(65.0f, 55.0f)), 0x01u); // an animal only
	EXPECT_EQ(map_cells::Collide(at(85.0f, 85.0f)), 0x01u); // nothing
	for (const auto cell : {glm::vec2(5.0f, 5.0f), glm::vec2(5.0f, 15.0f), glm::vec2(15.0f, 5.0f), glm::vec2(15.0f, 15.0f)})
	{
		EXPECT_EQ(map_cells::Collide(at(cell.x, cell.y)), 0x05u); // the field is in its four cells
	}
	// bit 8 never: Collide never tests against the collide data, even right on the tree
	EXPECT_EQ(map_cells::Collide(at(55.0f, 55.0f)) & 8u, 0u);
	// off the map: every bit
	EXPECT_EQ(map_cells::Collide(at(-5.0f, 55.0f)), 0xFFFFFFFFu);
	EXPECT_EQ(map_cells::Collide(at(55.0f, 5125.0f)), 0xFFFFFFFFu);
	// what the original has out of the list does not count (held out by a storm)
	map_cells::RemoveMapObject(tree);
	Reg().Assign<components::CarriedByTornado>(tree); // carried
	EXPECT_EQ(map_cells::Collide(at(55.0f, 55.0f)), 0x01u);
}

TEST_F(MapCells, CollideWithFixedAgainstTheCollideData)
{
	// a 0.5 circle against the collide data of each object of the fixed list
	test::FakeMapShapeProvider shapeProvider;
	shapeProvider.meshShape = [](entt::entity, map_collide::Shape& shape, float& reach) {
		shape = {{10.0f, 10.0f}, 3.0f, {}, 0.0f, "test"};
		reach = 4.0f;
		return true;
	};
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapeProvider);
	const auto at = [](float x, float z) { return map_coords::FromMetres(glm::vec2(x, z)); };
	const auto tree = TreeAt(k_P);
	const auto pot = PotAt(glm::vec3(52.0f, 0.0f, 52.0f));
	const auto rock = Rock(glm::vec3(10.0f, 0.0f, 10.0f));
	for (const auto e : {tree, pot, rock})
	{
		map_cells::InsertMapObject(e);
	}
	// the tree's 0.3 circle: 0.4 m away hits (0.3 + 0.5), 1 m away does not
	ASSERT_NE(map_cells::CollideDataOf(tree), nullptr);
	EXPECT_FLOAT_EQ(map_cells::CollideDataOf(tree)->radius, 0.3f);
	EXPECT_EQ(map_cells::CollideWithFixed(at(55.4f, 55.0f)), 0x29u);
	EXPECT_EQ(map_cells::CollideWithFixed(at(56.0f, 55.0f)), 0x21u);
	// a pot has no collide data: never, even on it
	EXPECT_EQ(map_cells::CollideDataOf(pot), nullptr);
	EXPECT_EQ(map_cells::CollideWithFixed(at(52.0f, 52.0f)) & 8u, 0u);
	// the rock's shape, in every cell of the rock
	ASSERT_NE(map_cells::CollideDataOf(rock), nullptr);
	EXPECT_EQ(map_cells::CollideWithFixed(at(13.2f, 10.0f)), 0x09u); // 3.2 < 3 + 0.5, cell (1, 1)
	EXPECT_EQ(map_cells::CollideWithFixed(at(9.0f, 9.0f)), 0x09u);   // cell (0, 0)
	EXPECT_EQ(map_cells::CollideWithFixed(at(14.0f, 10.0f)), 0x01u); // 4 > 3.5
	EXPECT_EQ(map_cells::CollideWithFixed(at(-5.0f, 10.0f)), 0xFFFFFFFFu);
	// a BigForest has none
	const auto forest = Make(glm::vec3(10.0f, 0.0f, 10.0f));
	Reg().Assign<BigForest>(forest);
	map_cells::InsertMapObject(forest);
	EXPECT_EQ(map_cells::CollideDataOf(forest), nullptr);
	// out of the map: no data, and the cell no longer collides
	map_cells::RemoveMapObject(rock);
	EXPECT_EQ(map_cells::CollideDataOf(rock), nullptr);
	EXPECT_EQ(map_cells::CollideWithFixed(at(13.2f, 10.0f)), 0x01u);
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

TEST_F(MapCells, ForEachFixedWalksTheFixedListOnly)
{
	const auto rock = Rock(k_P);
	const auto pot = PotAt(k_P);
	const auto tree = TreeAt(k_P);
	const auto animal = AnimalAt(k_P);
	for (const auto e : {rock, pot, tree, animal})
	{
		map_cells::InsertMapObject(e);
	}
	V seen;
	map_cells::ForEachFixed(k_C, [&seen](entt::entity e) {
		seen.push_back(e);
		return true;
	});
	EXPECT_EQ(seen, (V {tree, rock, pot}));
	// stops when fn says so; filtered like the other readers
	seen.clear();
	map_cells::RemoveMapObject(tree);
	Reg().Assign<components::CarriedByTornado>(tree); // carried
	map_cells::ForEachFixed(k_C, [&seen](entt::entity e) {
		seen.push_back(e);
		return false;
	});
	EXPECT_EQ(seen, (V {rock}));
	seen.clear();
	map_cells::ForEachFixed({512, 0}, [&seen](entt::entity e) {
		seen.push_back(e);
		return true;
	});
	EXPECT_TRUE(seen.empty());
}

TEST_F(MapCells, FindPlayerTownAtPosOnePlayerAndTiesToTheLater)
{
	const auto town = [](uint32_t id, PlayerNames owner, glm::vec3 p) {
		const auto e = Make(p);
		auto& t = Reg().Assign<Town>(e);
		t.id = id;
		t.owner = owner;
		Reg().Assign<Tribe>(e, Tribe::NORSE);
		return e;
	};
	const auto other = town(0, PlayerNames::PLAYER_TWO, glm::vec3(110.0f, 0.0f, 100.0f));
	const auto first = town(1, PlayerNames::PLAYER_ONE, glm::vec3(150.0f, 0.0f, 100.0f));
	const auto second = town(2, PlayerNames::PLAYER_ONE, glm::vec3(50.0f, 0.0f, 100.0f));
	const auto at = map_coords::FromMetres(glm::vec2(100.0f, 100.0f));
	// the same distance (50): <=, the later one of the player's list wins; the other player's nearer town is
	// not looked at
	EXPECT_EQ(map_cells::FindPlayerTownAtPos(at, 1000.0f, PlayerNames::PLAYER_ONE), second);
	EXPECT_EQ(map_cells::FindPlayerTownAtPos(at, 1000.0f, PlayerNames::PLAYER_TWO), other);
	// r itself counts; below it, nothing
	const float d = game_math::GetDistanceInMetres(at, map_coords::FromMetres(glm::vec2(150.0f, 100.0f)));
	EXPECT_EQ(map_cells::FindPlayerTownAtPos(at, d, PlayerNames::PLAYER_ONE), second);
	EXPECT_EQ(map_cells::FindPlayerTownAtPos(at, d - 1.0f, PlayerNames::PLAYER_ONE), k_Null);
	EXPECT_EQ(map_cells::FindPlayerTownAtPos(at, 1000.0f, PlayerNames::PLAYER_THREE), k_Null);
	// GetNearestTown (strict <, every player) would give the other one
	EXPECT_EQ(map_cells::GetNearestTown(at, 1000.0f), other);
	(void)first;
}

TEST_F(MapCells, NearestTownWithCentreFromAbodesOrPlanned)
{
	// the town's centre, or else a TownCentre among its abodes or a planned abode info of number 12
	auto info = std::make_unique<InfoConstants>();
	const auto plannedCentre = AbodeInfo::CelticTownCentre;
	const auto plannedHouse = AbodeInfo::CelticTempleY;
	info->abode[static_cast<size_t>(plannedCentre)].abodeNumber = AbodeNumber::TownCentre;
	info->abode[static_cast<size_t>(plannedHouse)].abodeNumber = AbodeNumber::F;
	Locator::infoConstants::reset(info.release());
	const auto town = [](uint32_t id, glm::vec3 p) {
		const auto e = Make(p);
		auto& t = Reg().Assign<Town>(e);
		t.id = id;
		t.owner = PlayerNames::PLAYER_ONE;
		Reg().Assign<Tribe>(e, Tribe::NORSE);
		return e;
	};
	const auto abode = [](uint32_t townId, AbodeNumber number) {
		const auto e = Reg().Create();
		Reg().Assign<Abode>(e, number, townId, 0u, 0u);
		return e;
	};
	const auto at = map_coords::FromMetres(glm::vec2(0.0f, 0.0f));
	const auto bare = town(1, glm::vec3(10.0f, 0.0f, 0.0f));
	abode(1, AbodeNumber::A);
	Reg().Get<Town>(bare).plannedAbodes.push_back({plannedHouse, glm::vec3(0.0f), 0.0f, 1.0f, false});
	const auto planned = town(2, glm::vec3(20.0f, 0.0f, 0.0f));
	Reg().Get<Town>(planned).plannedAbodes.push_back({plannedCentre, glm::vec3(0.0f), 0.0f, 1.0f, true});
	const auto built = town(3, glm::vec3(30.0f, 0.0f, 0.0f));
	abode(3, AbodeNumber::TownCentre);
	const auto scripted = town(4, glm::vec3(40.0f, 0.0f, 0.0f));
	Reg().Get<Town>(scripted).centre = Reg().Create(); // only the centre set
	// an abode of another town (by Abode::townId) does not count
	abode(9, AbodeNumber::TownCentre);

	EXPECT_FALSE(map_cells::TownHasCentre(bare));
	EXPECT_TRUE(map_cells::TownHasCentre(planned));
	EXPECT_TRUE(map_cells::TownHasCentre(built));
	EXPECT_FALSE(map_cells::TownHasCentre(scripted)); // TownHasCentre does not read the centre field
	EXPECT_EQ(map_cells::GetNearestTownWithCentre(at, 1000.0f), planned);
	EXPECT_EQ(map_cells::GetNearestTown(at, 1000.0f), bare);
	Reg().Get<Town>(planned).plannedAbodes.clear();
	EXPECT_EQ(map_cells::GetNearestTownWithCentre(at, 1000.0f), built);
	Reg().Destroy(built);
	EXPECT_EQ(map_cells::GetNearestTownWithCentre(at, 1000.0f), scripted);
	Locator::infoConstants::reset();
}

// TownHasCentre reads the town's own list of abodes (by Abode::townId), not every abode: the same answer as a walk of
// every abode, as abodes are made, destroyed and taken out of their town
TEST_F(MapCells, TownHasCentreReadsTheTownsOwnAbodesAsAWalkOfEveryAbode)
{
	const auto town = [](uint32_t id) {
		const auto e = Make(glm::vec3(static_cast<float>(id) * 10.0f, 0.0f, 0.0f));
		Reg().Assign<Town>(e).id = id;
		return e;
	};
	const auto abode = [](uint32_t townId, AbodeNumber number) {
		const auto e = Reg().Create();
		Reg().Assign<Abode>(e, number, townId, 0u, 0u);
		return e;
	};
	// the old walk: every abode, one of this town's number that is a town centre (no planned abodes here, no info
	// constants needed)
	const auto everyAbode = [](entt::entity t) {
		const auto id = Reg().Get<const Town>(t).id;
		bool found = false;
		Reg().Each<const Abode>(
		    [&](const Abode& a) { found = found || (a.townId == id && a.type == AbodeNumber::TownCentre); });
		return found;
	};
	const auto five = town(5);
	const auto six = town(6);
	abode(5, AbodeNumber::A);
	abode(5, AbodeNumber::F);
	const auto sixCentre = abode(6, AbodeNumber::TownCentre);
	// other towns' centres, and one with no town, do not count for 5
	abode(7, AbodeNumber::TownCentre);
	abode(Abode::k_NoTown, AbodeNumber::TownCentre);
	// 5: A and F, no centre -> false (the walk: none of number 5 is a centre); 6: its centre -> true
	EXPECT_FALSE(map_cells::TownHasCentre(five));
	EXPECT_EQ(map_cells::TownHasCentre(five), everyAbode(five));
	EXPECT_TRUE(map_cells::TownHasCentre(six));
	EXPECT_EQ(map_cells::TownHasCentre(six), everyAbode(six));
	// a centre made for 5 after the list was read: its making moves the list's count, so the list is made again -> true
	const auto fiveCentre = abode(5, AbodeNumber::TownCentre);
	EXPECT_TRUE(map_cells::TownHasCentre(five));
	EXPECT_EQ(map_cells::TownHasCentre(five), everyAbode(five));
	// destroyed: gone from the list -> false again, as the walk
	Reg().Destroy(fiveCentre);
	EXPECT_FALSE(map_cells::TownHasCentre(five));
	EXPECT_EQ(map_cells::TownHasCentre(five), everyAbode(five));
	// 6's centre taken out of its town as abodes::RemoveStructureFromTown does (the town number written in place, the
	// list told) -> false, as the walk
	Reg().Get<Abode>(sixCentre).townId = Abode::k_NoTown;
	Reg().MembersChanged(member_lists::List::TownAbodes);
	EXPECT_FALSE(map_cells::TownHasCentre(six));
	EXPECT_EQ(map_cells::TownHasCentre(six), everyAbode(six));
}

/// With OPENBLACK_TEST_GAME_PATH: in info.dat the abodes of type 0x404 (TownCentre: the class whose IsTownCentre is 1)
/// are exactly those of number 12 (ABODE_NUMBER_TOWN_CENTRE), so map_cells::TownHasCentre can test the Abode's number
// Integration test: needs the original game data (OPENBLACK_TEST_GAME_PATH); skipped without it
// No synthetic twin: it runs no code, it checks a property of the game's own abode rows that TownHasCentre relies on
TEST(MapCellsInfo, TownCentreInfosAreNumber12)
{
	const char* game = std::getenv("OPENBLACK_TEST_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_TEST_GAME_PATH not set";
	}
	std::ifstream file(std::filesystem::path(game) / "Scripts" / "info.dat", std::ios::binary);
	ASSERT_TRUE(file.is_open());
	const std::vector<char> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	ASSERT_EQ(data.size(), 0x2C + sizeof(InfoConstants));
	auto info = std::make_unique<InfoConstants>();
	std::memcpy(info.get(), data.data() + 0x2C, sizeof(InfoConstants));
	int centres = 0;
	for (const auto& row : info->abode)
	{
		EXPECT_EQ(row.abodeType == AbodeType::TownCentre, row.abodeNumber == AbodeNumber::TownCentre);
		centres += row.abodeType == AbodeType::TownCentre ? 1 : 0;
	}
	EXPECT_GT(centres, 0);
}

TEST(MapCollideOwnShapes, TheCitadelHeartsCirclesAreItsMiddleAndSevenArms)
{
	// (docs/wiki/magic/temple-and-citadel.md#the-hearts-and-the-worship-sites-collide-shapes)
	const glm::vec2 at {100.0f, 200.0f};
	const auto circles = map_collide::CitadelHeartCircles(at, 0.5f);
	ASSERT_EQ(circles.size(), 33u); // the middle, 2 arms of 6 and 5 of 4
	EXPECT_EQ(circles[0].centre, at);
	EXPECT_EQ(std::bit_cast<uint32_t>(circles[0].radius), 0x4170CCCDu); // 15.05
	for (size_t i = 1; i < circles.size(); ++i)
	{
		EXPECT_EQ(std::bit_cast<uint32_t>(circles[i].radius), 0x4053E76Cu) << i; // 1.4 x (21.5 x 0.11)
	}
	const auto polar = [&at](float distance, float angle) {
		return at + distance * glm::vec2(std::cos(angle), std::sin(angle));
	};
	const auto near = [](glm::vec2 a, glm::vec2 b) { return glm::length(a - b) < 1e-3f; };
	const float first = 0.5f + 3.83f;
	// arm 0: three straight, 4.3 m apart from 15.91 m, then turned by 0.06, 0.16 and 0.27, 2.15 and 1.505 m on
	EXPECT_TRUE(near(circles[1].centre, polar(15.91f, first)));
	EXPECT_TRUE(near(circles[3].centre, polar(24.51f, first)));
	EXPECT_TRUE(near(circles[4].centre, polar(28.81f, first + 0.06f)));
	EXPECT_TRUE(near(circles[5].centre, polar(30.96f, first + 0.16f)));
	EXPECT_TRUE(near(circles[6].centre, polar(32.465f, first + 0.27f)));
	// arm 1 turns the other way
	const float second = first + 0.8975979f;
	EXPECT_TRUE(near(circles[7].centre, polar(15.91f, second)));
	EXPECT_TRUE(near(circles[12].centre, polar(32.465f, second - 0.27f)));
	// arms 2 to 6: four straight each
	const float last = first + 6.0f * 0.8975979f;
	EXPECT_TRUE(near(circles[29].centre, polar(15.91f, last)));
	EXPECT_TRUE(near(circles[32].centre, polar(28.81f, last)));
}

TEST(MapCollideOwnShapes, TheWorshipSitesCirclesAreTenPointsOfItsModel)
{
	// unturned, scaled by 2: the points' x and z doubled from the position, the radius 1.3 x the height, unscaled
	const glm::vec3 at {50.0f, 7.0f, 60.0f};
	auto circles = map_collide::WorshipSiteCircles(glm::mat3(1.0f), glm::vec3(2.0f), at);
	ASSERT_EQ(circles.size(), 10u);
	EXPECT_FLOAT_EQ(circles[0].centre.x, 50.0f + 2.0f * 2.448f);
	EXPECT_FLOAT_EQ(circles[0].centre.y, 60.0f - 2.0f * 34.171f);
	EXPECT_FLOAT_EQ(circles[9].centre.x, 50.0f + 2.0f * 26.905f);
	EXPECT_FLOAT_EQ(circles[9].centre.y, 60.0f - 2.0f * 33.063f);
	const std::array<float, 10> radii {1.82f, 1.82f, 1.82f, 1.82f, 2.6f, 2.6f, 3.9f, 3.9f, 3.9f, 3.9f};
	for (size_t i = 0; i < radii.size(); ++i)
	{
		EXPECT_FLOAT_EQ(circles[i].radius, radii.at(i)) << i;
	}
	// a quarter turn: the model's x goes to -z and its z to x
	const glm::mat3 quarter {glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f)};
	circles = map_collide::WorshipSiteCircles(quarter, glm::vec3(1.0f), at);
	EXPECT_FLOAT_EQ(circles[0].centre.x, 50.0f - 34.171f);
	EXPECT_FLOAT_EQ(circles[0].centre.y, 60.0f - 2.448f);
}

TEST(MapCollideOwnShapes, ACircleHitsAChildByItsOwnRadius)
{
	map_collide::Shape shape {{0.0f, 0.0f}, 50.0f, {}, 0.0f, "test"};
	map_collide::SetOwnChildren(shape, {{.centre = {10.0f, 0.0f}, .radius = 1.0f}, {.centre = {-10.0f, 0.0f}, .radius = 4.0f}});
	EXPECT_FLOAT_EQ(map_collide::ChildRadius(shape, 0), 1.0f);
	EXPECT_FLOAT_EQ(map_collide::ChildRadius(shape, 1), 4.0f);
	// 3 m from each child with a 0.5 circle: only the child of 4 m is touched
	EXPECT_FALSE(map_collide::Collide({13.0f, 0.0f}, 0.5f, shape));
	EXPECT_TRUE(map_collide::Collide({-13.0f, 0.0f}, 0.5f, shape));
	// a shape with no own radii gives every child its one radius
	const map_collide::Shape row {{0.0f, 0.0f}, 50.0f, {{10.0f, 0.0f}}, 2.5f, "row"};
	EXPECT_FLOAT_EQ(map_collide::ChildRadius(row, 0), 2.5f);
}

TEST_F(MapCells, TheCitadelHeartAndTheWorshipSiteTakeTheirOwnChildCircles)
{
	// every mesh a 60 m circle at the object's place, which gives the cells
	test::FakeMapShapeProvider shapeProvider;
	shapeProvider.meshShape = [](entt::entity object, map_collide::Shape& shape, float& reach) {
		const auto& p = Reg().Get<Transform>(object).position;
		shape = {{p.x, p.z}, 60.0f, {}, 0.0f, "mesh"};
		reach = 61.0f;
		return true;
	};
	Locator::mapShapeProvider::emplace<test::FakeMapShapeProvider>(shapeProvider);
	const auto heart = Make(glm::vec3(1000.0f, 0.0f, 1000.0f));
	Reg().Assign<Temple>(heart).owner = PlayerNames::PLAYER_ONE;
	const auto site = Make(glm::vec3(1500.0f, 0.0f, 1500.0f));
	Reg().Assign<WorshipSite>(site);
	const auto rock = Rock(glm::vec3(2000.0f, 0.0f, 2000.0f));
	for (const auto e : {heart, site, rock})
	{
		map_cells::InsertMapObject(e);
	}
	const auto* heartShape = map_cells::CollideDataOf(heart);
	ASSERT_NE(heartShape, nullptr);
	EXPECT_FLOAT_EQ(heartShape->radius, 60.0f); // the mesh's circle stays
	EXPECT_EQ(heartShape->children.size(), 33u);
	EXPECT_EQ(heartShape->childRadii.size(), 33u);
	const auto* siteShape = map_cells::CollideDataOf(site);
	ASSERT_NE(siteShape, nullptr);
	EXPECT_EQ(siteShape->children.size(), 10u);
	EXPECT_FLOAT_EQ(map_collide::ChildRadius(*siteShape, 9), 3.9f);
	const auto* rockShape = map_cells::CollideDataOf(rock);
	ASSERT_NE(rockShape, nullptr);
	EXPECT_TRUE(rockShape->children.empty());
	// the middle of the heart is in its own 15.05 m circle; 20 m out between two arms is clear, though the mesh's
	// circle holds it
	EXPECT_TRUE(map_collide::Collide({1000.0f, 1000.0f}, 0.5f, *heartShape));
	const float between = 3.83f + 0.8975979f * 2.5f;
	EXPECT_FALSE(
	    map_collide::Collide(glm::vec2(1000.0f) + 20.0f * glm::vec2(std::cos(between), std::sin(between)), 0.5f, *heartShape));
	// the cells are still the mesh's
	EXPECT_EQ(map_cells::CellsOf(heart).size(), map_cells::CellsOf(rock).size());
	EXPECT_EQ(map_cells::CheckConsistency(), 0u);
}

// The grid is the original's 512 cells a side, or a bigger land's own: on a land of 64 blocks (1 024 cells) a thing at
// cell 700 is filed and found as one within 512 is; on the original's 32 blocks, or a smaller island, the grid stays the
// original's 512 and cell 700 is off the map, as before
TEST_F(MapCells, TheGridIsABiggerLandsOwnSideAndTheOriginals512Else)
{
	const test::RestoreService<Locator::terrainSystem> keepTerrain;
	for (const uint16_t blocks : {uint16_t {20}, uint16_t {32}, uint16_t {64}})
	{
		Locator::terrainSystem::emplace<test::WaterCellIsland>(blocks);
		map_cells::Clear();
		const uint32_t side = blocks == 64 ? 1024U : 512U;
		// before the grid is made: what it would take
		EXPECT_EQ(Locator::mapCellsSystem::value().Side(), side) << blocks << " blocks";
		const auto near = AnimalAt(glm::vec3(4005.0f, 0.0f, 4005.0f)); // cell 400
		const auto far = AnimalAt(glm::vec3(7005.0f, 0.0f, 7005.0f));  // cell 700
		map_cells::InsertMapObject(near);
		map_cells::InsertMapObject(far);
		EXPECT_EQ(Locator::mapCellsSystem::value().Side(), side) << blocks << " blocks";
		EXPECT_EQ(map_cells::ObjectsInCell({400, 400}), (V {near})) << blocks << " blocks";
		EXPECT_EQ(map_cells::ObjectsInCell({700, 700}), blocks == 64 ? V {far} : V {}) << blocks << " blocks";
		EXPECT_EQ(map_cells::CheckConsistency(), 0u) << blocks << " blocks";
	}
	map_cells::Clear();
	// a grid made on the original's 32 blocks keeps its 512 when a land of 64 comes without the cells being emptied,
	// and takes the bigger land's once they are
	Locator::terrainSystem::emplace<test::WaterCellIsland>(uint16_t {32});
	map_cells::InsertMapObject(AnimalAt(glm::vec3(4005.0f, 0.0f, 4005.0f)));
	Locator::terrainSystem::emplace<test::WaterCellIsland>(uint16_t {64});
	EXPECT_EQ(Locator::mapCellsSystem::value().Side(), 512U);
	map_cells::Clear();
	EXPECT_EQ(Locator::mapCellsSystem::value().Side(), 1024U);
}
