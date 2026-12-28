/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <array>
#include <random>
#include <utility>
#include <vector>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/Components/Abode.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/LivingReaction.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Villager.h"
#include "ECS/MemberLists.h"
#include "ECS/Registry.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::components;

namespace town_lists
{
namespace
{

// The walks the towns' queries made before the census, kept as they were
std::vector<entt::entity> FrozenPeople(const Registry& registry, entt::entity town)
{
	std::vector<entt::entity> found;
	registry.Each<const Villager>([&](entt::entity entity, const Villager& villager) {
		if (villager.town == town)
		{
			found.push_back(entity);
		}
	});
	return found;
}

std::vector<entt::entity> FrozenAbodes(const Registry& registry, uint32_t townId)
{
	std::vector<entt::entity> found;
	registry.Each<const Abode>([&](entt::entity entity, const Abode& abode) {
		if (abode.townId == townId)
		{
			found.push_back(entity);
		}
	});
	return found;
}

std::vector<entt::entity> FrozenFields(const Registry& registry, int townId)
{
	std::vector<entt::entity> found;
	registry.Each<const Field>([&](entt::entity entity, const Field& field) {
		if (field.town == townId)
		{
			found.push_back(entity);
		}
	});
	return found;
}

std::vector<entt::entity> AsVector(std::span<const entt::entity> span)
{
	return {span.begin(), span.end()};
}

struct World
{
	Registry registry;
	std::vector<entt::entity> towns;
	std::vector<entt::entity> villagers;
	std::vector<entt::entity> abodes;
	std::vector<entt::entity> fields;
	std::mt19937 random {1234u};

	entt::entity AnyTown()
	{
		const auto pick = std::uniform_int_distribution<size_t>(0, towns.size())(random);
		return pick == towns.size() ? entt::null : towns[pick];
	}
	uint32_t AnyTownId() { return std::uniform_int_distribution<uint32_t>(0, 4)(random); }

	void Step()
	{
		const auto action = std::uniform_int_distribution<int>(0, 9)(random);
		if (action == 8)
		{
			// a field made for a town id (-1: none), or one gone
			const auto entity = registry.Create();
			registry.Assign<Field>(entity, static_cast<int>(AnyTownId()) - 1);
			fields.push_back(entity);
		}
		else if (action == 9 && !fields.empty())
		{
			const auto at = std::uniform_int_distribution<size_t>(0, fields.size() - 1)(random);
			registry.Destroy(fields[at]);
			fields.erase(fields.begin() + static_cast<std::ptrdiff_t>(at));
		}
		else if (action == 0 || villagers.empty())
		{
			const auto entity = registry.Create();
			registry.Assign<Villager>(entity).town = AnyTown();
			villagers.push_back(entity);
		}
		else if (action == 1 || abodes.empty())
		{
			const auto entity = registry.Create();
			registry.Assign<Abode>(entity, AbodeNumber {}, AnyTownId());
			abodes.push_back(entity);
		}
		else if (action == 2)
		{
			const auto at = std::uniform_int_distribution<size_t>(0, villagers.size() - 1)(random);
			registry.Destroy(villagers[at]);
			villagers.erase(villagers.begin() + static_cast<std::ptrdiff_t>(at));
		}
		else if (action == 3)
		{
			const auto at = std::uniform_int_distribution<size_t>(0, abodes.size() - 1)(random);
			registry.Remove<Abode>(abodes[at]);
			registry.Destroy(abodes[at]);
			abodes.erase(abodes.begin() + static_cast<std::ptrdiff_t>(at));
		}
		else if (action <= 5)
		{
			const auto at = std::uniform_int_distribution<size_t>(0, villagers.size() - 1)(random);
			registry.Get<Villager>(villagers[at]).town = AnyTown();
			registry.MembersChanged(member_lists::List::TownPeople);
		}
		else
		{
			const auto at = std::uniform_int_distribution<size_t>(0, abodes.size() - 1)(random);
			registry.Get<Abode>(abodes[at]).townId = AnyTownId();
			registry.MembersChanged(member_lists::List::TownAbodes);
		}
	}

	void ExpectSameAsWalk()
	{
		for (const auto town : towns)
		{
			ASSERT_EQ(AsVector(town_census::PeopleOf(registry, town)), FrozenPeople(registry, town));
		}
		ASSERT_EQ(AsVector(town_census::PeopleOf(registry, entt::null)), FrozenPeople(registry, entt::null));
		for (uint32_t id = 0; id <= 5; ++id)
		{
			ASSERT_EQ(AsVector(town_census::AbodesOf(registry, id)), FrozenAbodes(registry, id));
		}
		ASSERT_EQ(AsVector(town_census::AbodesOf(registry, Abode::k_NoTown)), FrozenAbodes(registry, Abode::k_NoTown));
		for (int id = -1; id <= 5; ++id)
		{
			ASSERT_EQ(AsVector(town_census::FieldsOf(registry, id)), FrozenFields(registry, id));
		}
	}
};

} // namespace

TEST(MemberListsOfTowns, ListsMatchTheWalkThroughChanges)
{
	World world;
	for (int i = 0; i < 3; ++i)
	{
		world.towns.push_back(world.registry.Create());
	}
	for (int step = 0; step < 2000; ++step)
	{
		world.Step();
		if (step % 3 == 0)
		{
			world.ExpectSameAsWalk();
		}
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfTowns, ListsMatchTheWalkAfterAReset)
{
	World world;
	world.towns.push_back(world.registry.Create());
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
	world.registry.Reset();
	world.villagers.clear();
	world.abodes.clear();
	world.fields.clear();
	world.towns = {world.registry.Create(), world.registry.Create()};
	world.ExpectSameAsWalk();
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfTowns, ATownsPeopleKeepTheStorageOrderAfterRemovals)
{
	// a villager gone from the middle of the storage moves the last one into its place: the list follows
	Registry registry;
	const auto town = registry.Create();
	std::vector<entt::entity> villagers;
	for (int i = 0; i < 6; ++i)
	{
		villagers.push_back(registry.Create());
		registry.Assign<Villager>(villagers.back()).town = town;
	}
	ASSERT_EQ(AsVector(town_census::PeopleOf(registry, town)), FrozenPeople(registry, town));
	registry.Destroy(villagers[1]);
	registry.Remove<Villager>(villagers[3]);
	ASSERT_EQ(AsVector(town_census::PeopleOf(registry, town)), FrozenPeople(registry, town));
	registry.Assign<Villager>(villagers[3]).town = town;
	EXPECT_EQ(AsVector(town_census::PeopleOf(registry, town)), FrozenPeople(registry, town));
}

TEST(MemberListsOfTowns, AWriteWithoutTheBumpIsSeenByTheCheck)
{
	Registry registry;
	const auto town = registry.Create();
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager).town = town;
	registry.MembersChanged(member_lists::List::TownPeople);
	EXPECT_EQ(town_census::PeopleOf(registry, town).size(), 1u);
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::TownPeople));
	registry.Get<Villager>(villager).town = entt::null;
	EXPECT_FALSE(member_lists::MatchesWalk(registry, member_lists::List::TownPeople));
	registry.MembersChanged(member_lists::List::TownPeople);
	EXPECT_TRUE(town_census::PeopleOf(registry, town).empty());
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::TownPeople));
}
} // namespace town_lists

namespace forest_lists
{
namespace
{

// The walk the forests' queries made before the census, kept as it was
std::vector<entt::entity> FrozenTrees(const Registry& registry, uint32_t forestId)
{
	std::vector<entt::entity> found;
	registry.Each<const Tree>([&](entt::entity entity, const Tree& tree) {
		if (tree.forestId == forestId)
		{
			found.push_back(entity);
		}
	});
	return found;
}

std::vector<entt::entity> AsVector(std::span<const entt::entity> span)
{
	return {span.begin(), span.end()};
}

struct World
{
	Registry registry;
	std::vector<entt::entity> trees;
	std::mt19937 random {4321u};

	uint32_t AnyForest() { return std::uniform_int_distribution<uint32_t>(0, 5)(random); }

	void Step()
	{
		const auto action = std::uniform_int_distribution<int>(0, 5)(random);
		if (action <= 1 || trees.empty())
		{
			const auto entity = registry.Create();
			registry.Assign<Tree>(entity, TreeInfo {}, 1.0f, AnyForest());
			trees.push_back(entity);
		}
		else if (action == 2)
		{
			const auto at = std::uniform_int_distribution<size_t>(0, trees.size() - 1)(random);
			registry.Destroy(trees[at]);
			trees.erase(trees.begin() + static_cast<std::ptrdiff_t>(at));
		}
		else
		{
			const auto at = std::uniform_int_distribution<size_t>(0, trees.size() - 1)(random);
			registry.Get<Tree>(trees[at]).forestId = AnyForest();
			registry.MembersChanged(member_lists::List::ForestTrees);
		}
	}

	void ExpectSameAsWalk()
	{
		for (uint32_t id = 0; id <= 6; ++id)
		{
			ASSERT_EQ(AsVector(forest_census::TreesOf(registry, id)), FrozenTrees(registry, id));
		}
	}
};

} // namespace

TEST(MemberListsOfForests, ListsMatchTheWalkThroughChanges)
{
	World world;
	for (int step = 0; step < 2000; ++step)
	{
		world.Step();
		if (step % 3 == 0)
		{
			world.ExpectSameAsWalk();
		}
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfForests, ListsMatchTheWalkAfterAReset)
{
	World world;
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
	world.registry.Reset();
	world.trees.clear();
	world.ExpectSameAsWalk();
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfForests, AWriteWithoutTheBumpIsSeenByTheCheck)
{
	Registry registry;
	const auto tree = registry.Create();
	registry.Assign<Tree>(tree, TreeInfo {}, 1.0f, 3u);
	EXPECT_EQ(forest_census::TreesOf(registry, 3).size(), 1u);
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::ForestTrees));
	registry.Get<Tree>(tree).forestId = 4;
	EXPECT_FALSE(member_lists::MatchesWalk(registry, member_lists::List::ForestTrees));
	registry.MembersChanged(member_lists::List::ForestTrees);
	EXPECT_TRUE(forest_census::TreesOf(registry, 3).empty());
	EXPECT_EQ(forest_census::TreesOf(registry, 4).size(), 1u);
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::ForestTrees));
}
} // namespace forest_lists

namespace follower_lists
{
namespace
{

// The walk the reactions' follower queries made before the census, kept as it was
std::vector<entt::entity> FrozenFollowers(const Registry& registry, uint32_t reaction)
{
	std::vector<entt::entity> found;
	registry.Each<const LivingReaction>([&](entt::entity entity, const LivingReaction& slot) {
		if (slot.reaction == reaction)
		{
			found.push_back(entity);
		}
	});
	return found;
}

std::vector<entt::entity> AsVector(std::span<const entt::entity> span)
{
	return {span.begin(), span.end()};
}

struct World
{
	Registry registry;
	std::vector<entt::entity> villagers;
	std::mt19937 random {777u};
	uint32_t joinOrder = 0;

	uint32_t AnyReaction() { return std::uniform_int_distribution<uint32_t>(0, 5)(random); }

	void Step()
	{
		const auto action = std::uniform_int_distribution<int>(0, 5)(random);
		if (action == 0 || villagers.empty())
		{
			villagers.push_back(registry.Create());
		}
		const auto at = std::uniform_int_distribution<size_t>(0, villagers.size() - 1)(random);
		const auto villager = villagers[at];
		if (action <= 2)
		{
			// a villager takes up a reaction, as the slot framework does: the slot made or replaced, then written
			auto& slot = registry.AssignOrReplace<LivingReaction>(villager);
			slot.reaction = AnyReaction();
			slot.joinOrder = ++joinOrder;
			registry.MembersChanged(member_lists::List::ReactionFollowers);
		}
		else if (action == 3 && registry.AllOf<LivingReaction>(villager))
		{
			registry.Remove<LivingReaction>(villager);
		}
		else if (action == 4)
		{
			registry.Destroy(villager);
			villagers.erase(villagers.begin() + static_cast<std::ptrdiff_t>(at));
		}
	}

	void ExpectSameAsWalk()
	{
		for (uint32_t reaction = 0; reaction <= 6; ++reaction)
		{
			ASSERT_EQ(AsVector(follower_census::FollowersOf(registry, reaction)), FrozenFollowers(registry, reaction));
		}
	}
};

} // namespace

TEST(MemberListsOfFollowers, ListsMatchTheWalkThroughChanges)
{
	World world;
	for (int step = 0; step < 2000; ++step)
	{
		world.Step();
		if (step % 3 == 0)
		{
			world.ExpectSameAsWalk();
		}
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfFollowers, ListsMatchTheWalkAfterAReset)
{
	World world;
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
	world.registry.Reset();
	world.villagers.clear();
	world.ExpectSameAsWalk();
	for (int step = 0; step < 200; ++step)
	{
		world.Step();
	}
	world.ExpectSameAsWalk();
}

TEST(MemberListsOfFollowers, AWriteWithoutTheBumpIsSeenByTheCheck)
{
	Registry registry;
	const auto villager = registry.Create();
	registry.Assign<LivingReaction>(villager, LivingReaction {.reaction = 3});
	EXPECT_EQ(follower_census::FollowersOf(registry, 3).size(), 1u);
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::ReactionFollowers));
	registry.Get<LivingReaction>(villager).reaction = 4;
	EXPECT_FALSE(member_lists::MatchesWalk(registry, member_lists::List::ReactionFollowers));
	registry.MembersChanged(member_lists::List::ReactionFollowers);
	EXPECT_TRUE(follower_census::FollowersOf(registry, 3).empty());
	EXPECT_EQ(follower_census::FollowersOf(registry, 4).size(), 1u);
	EXPECT_TRUE(member_lists::MatchesWalk(registry, member_lists::List::ReactionFollowers));
}
} // namespace follower_lists

namespace counts
{
namespace
{

using member_lists::List;

std::array<uint64_t, member_lists::k_ListCount> CountsOf(const Registry& registry)
{
	std::array<uint64_t, member_lists::k_ListCount> counts {};
	for (size_t i = 0; i < counts.size(); ++i)
	{
		counts[i] = registry.MemberChanges(static_cast<List>(i));
	}
	return counts;
}

// Which lists' counts moved between two readings
std::vector<List> Moved(const std::array<uint64_t, member_lists::k_ListCount>& before, const Registry& registry)
{
	std::vector<List> moved;
	const auto after = CountsOf(registry);
	for (size_t i = 0; i < after.size(); ++i)
	{
		if (after[i] != before[i])
		{
			moved.push_back(static_cast<List>(i));
		}
	}
	return moved;
}

template <typename Component, typename... Args>
std::vector<List> MovedByAssign(Args&&... args)
{
	Registry registry;
	const auto entity = registry.Create();
	const auto before = CountsOf(registry);
	registry.Assign<Component>(entity, std::forward<Args>(args)...);
	return Moved(before, registry);
}

} // namespace

TEST(MemberLists, EachComponentMovesOnlyItsOwnListsCount)
{
	EXPECT_EQ(MovedByAssign<Villager>(), (std::vector {List::TownPeople}));
	EXPECT_EQ(MovedByAssign<Abode>(AbodeNumber {}, 1u), (std::vector {List::TownAbodes}));
	EXPECT_EQ(MovedByAssign<Field>(1), (std::vector {List::TownFields}));
	EXPECT_EQ(MovedByAssign<Tree>(TreeInfo {}, 1.0f, 2u), (std::vector {List::ForestTrees}));
	EXPECT_EQ(MovedByAssign<LivingReaction>(LivingReaction {.reaction = 3}), (std::vector {List::ReactionFollowers}));
}

TEST(MemberLists, AWriteInPlaceMovesOnlyTheListItNames)
{
	Registry registry;
	for (size_t i = 0; i < member_lists::k_ListCount; ++i)
	{
		const auto before = CountsOf(registry);
		registry.MembersChanged(static_cast<List>(i));
		EXPECT_EQ(Moved(before, registry), (std::vector {static_cast<List>(i)}));
	}
}

TEST(MemberLists, ARemovalAndADestroyMoveTheirListAndAResetMovesEvery)
{
	Registry registry;
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager);
	const auto tree = registry.Create();
	registry.Assign<Tree>(tree, TreeInfo {}, 1.0f, 2u);
	auto before = CountsOf(registry);
	registry.Remove<Villager>(villager);
	EXPECT_EQ(Moved(before, registry), (std::vector {List::TownPeople}));
	before = CountsOf(registry);
	registry.Destroy(tree);
	EXPECT_EQ(Moved(before, registry), (std::vector {List::ForestTrees}));
	before = CountsOf(registry);
	registry.Reset();
	EXPECT_EQ(Moved(before, registry).size(), member_lists::k_ListCount);
}

TEST(MemberLists, AChangeOfOneListLeavesTheOthersKept)
{
	// a villager's town written in place makes the people list again, and the abodes' list stays as it was read
	Registry registry;
	const auto town = registry.Create();
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager).town = town;
	const auto abode = registry.Create();
	registry.Assign<Abode>(abode, AbodeNumber {}, 7u);
	ASSERT_EQ(town_census::AbodesOf(registry, 7u).size(), 1u);
	const auto* abodesBefore = town_census::AbodesOf(registry, 7u).data();
	registry.Get<Villager>(villager).town = entt::null;
	registry.MembersChanged(List::TownPeople);
	EXPECT_TRUE(town_census::PeopleOf(registry, town).empty());
	EXPECT_EQ(town_census::AbodesOf(registry, 7u).data(), abodesBefore);
}

} // namespace counts
