/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The draw layout marks of entities made and gone again since the last write (ECS/LayoutMarks.h), on a real entt
// registry: every layout storage's order and the draw walk's order come back as they were, and the rule says "no
// change" exactly then

#include <algorithm>
#include <array>
#include <random>
#include <vector>

#include <entt/entity/registry.hpp>
#include <gtest/gtest.h>

#include "ECS/LayoutMarks.h"

using namespace openblack::ecs;

namespace
{
// two components standing for the walk's (the mesh and the transform) and a third only some things have
struct Shape
{
	int value {0};
};
struct Place
{
	int value {0};
};
struct Extra
{
	int value {0};
};

template <typename Component>
std::vector<entt::entity> OrderOf(entt::registry& registry)
{
	// (the entities, as a sparse set, not the components)
	const entt::sparse_set& entities = registry.storage<Component>();
	return {entities.begin(), entities.end()};
}

/// The draw walk's order: a view of both, as the walk's registry.Each<Mesh, Transform>
std::vector<entt::entity> WalkOf(entt::registry& registry)
{
	std::vector<entt::entity> walk;
	registry.view<Shape, Place>().each([&walk](entt::entity entity, const Shape&, const Place&) { walk.push_back(entity); });
	return walk;
}

struct Snapshot
{
	std::vector<entt::entity> shape;
	std::vector<entt::entity> place;
	std::vector<entt::entity> extra;
	std::vector<entt::entity> walk;
	bool operator==(const Snapshot&) const = default;
};
Snapshot SnapshotOf(entt::registry& registry)
{
	return {OrderOf<Shape>(registry), OrderOf<Place>(registry), OrderOf<Extra>(registry), WalkOf(registry)};
}

/// Twelve originals, the second third with the extra component too; one entity destroyed before the write, so a
/// newcomer may recycle its id
struct World
{
	entt::registry registry;
	std::vector<entt::entity> originals;
	entt::entity gone {entt::null};
	World()
	{
		for (int i = 0; i < 12; ++i)
		{
			const auto entity = registry.create();
			registry.emplace<Shape>(entity, i);
			registry.emplace<Place>(entity, i);
			if (i % 3 == 1)
			{
				registry.emplace<Extra>(entity, i);
			}
			originals.push_back(entity);
		}
		gone = registry.create();
		registry.emplace<Shape>(gone, 99);
		registry.destroy(gone);
	}
};

/// `count` newcomers: each in the walk's two storages, some also in the extra one, one in the extra one alone
std::vector<entt::entity> MakeNewcomers(entt::registry& registry, int count)
{
	std::vector<entt::entity> made;
	for (int i = 0; i < count; ++i)
	{
		const auto entity = registry.create();
		if (i != 2)
		{
			registry.emplace<Place>(entity, 100 + i);
			registry.emplace<Shape>(entity, 100 + i);
		}
		if (i % 2 == 0)
		{
			registry.emplace<Extra>(entity, 100 + i);
		}
		made.push_back(entity);
	}
	return made;
}

auto ValidIn(const entt::registry& registry)
{
	return [&registry](entt::entity entity) { return registry.valid(entity); };
}
} // namespace

// Newcomers made and destroyed again in a shuffled order, one of them on a recycled id: every storage and the walk as
// at the write, and the rule says no change
TEST(LayoutMarks, NewcomersGoneAgainLeaveEveryStorageAndTheWalkAsTheyWere)
{
	std::mt19937 random(1222);
	for (int round = 0; round < 20; ++round)
	{
		World world;
		const auto before = SnapshotOf(world.registry);
		auto made = MakeNewcomers(world.registry, 6);
		// the first newcomer takes the destroyed entity's id back, with a new version
		EXPECT_EQ(entt::to_entity(made.front()), entt::to_entity(world.gone));
		EXPECT_NE(made.front(), world.gone);
		auto order = made;
		std::ranges::shuffle(order, random);
		for (const auto entity : order)
		{
			world.registry.destroy(entity);
		}
		EXPECT_EQ(SnapshotOf(world.registry), before) << "round " << round;
		// every mark named a newcomer, each gone: no change
		EXPECT_TRUE(layout_marks::OnlyGoneNewcomers(made, made, false, ValidIn(world.registry)));
	}
}

// The cases the rule must leave to a whole rebuild, each because the storages or the walk did change, or could
TEST(LayoutMarks, ASurvivorAnOriginalChangedOrAMarkNamingNoneIsAChange)
{
	// a newcomer that survives: it is in the walk, and the rule says change
	{
		World world;
		const auto before = SnapshotOf(world.registry);
		const auto made = MakeNewcomers(world.registry, 4);
		for (size_t i = 1; i < made.size(); ++i)
		{
			world.registry.destroy(made[i]);
		}
		EXPECT_NE(SnapshotOf(world.registry).walk, before.walk);
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(made, made, false, ValidIn(world.registry)));
	}
	// an original that loses a component of the walk (its mark names it): the walk changed, change
	{
		World world;
		const auto before = SnapshotOf(world.registry);
		auto made = MakeNewcomers(world.registry, 3);
		world.registry.erase<Shape>(world.originals[4]);
		for (const auto entity : made)
		{
			world.registry.destroy(entity);
		}
		EXPECT_NE(SnapshotOf(world.registry).walk, before.walk);
		auto marks = made;
		marks.push_back(world.originals[4]);
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(marks, made, false, ValidIn(world.registry)));
	}
	// an original that gains one after the newcomers joined: a newcomer's removal swaps it in, its storage's order
	// changed, and its own mark names it: change
	{
		World world;
		const auto before = SnapshotOf(world.registry);
		auto made = MakeNewcomers(world.registry, 3);
		world.registry.emplace<Extra>(world.originals[0], 7);
		for (const auto entity : made)
		{
			world.registry.destroy(entity);
		}
		EXPECT_NE(SnapshotOf(world.registry).extra, before.extra);
		auto marks = made;
		marks.push_back(world.originals[0]);
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(marks, made, false, ValidIn(world.registry)));
	}
	// an original destroyed (made before the write): change
	{
		World world;
		auto made = MakeNewcomers(world.registry, 2);
		world.registry.destroy(world.originals[5]);
		for (const auto entity : made)
		{
			world.registry.destroy(entity);
		}
		auto marks = made;
		marks.push_back(world.originals[5]);
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(marks, made, false, ValidIn(world.registry)));
	}
	// the old handle of a recycled id is not its newcomer: a mark naming the destroyed entity is a change
	{
		World world;
		auto made = MakeNewcomers(world.registry, 2);
		for (const auto entity : made)
		{
			world.registry.destroy(entity);
		}
		const std::vector marks {made[1], world.gone};
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(marks, made, false, ValidIn(world.registry)));
	}
	// a mark naming none, or no mark at all
	{
		World world;
		auto made = MakeNewcomers(world.registry, 2);
		for (const auto entity : made)
		{
			world.registry.destroy(entity);
		}
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(made, made, true, ValidIn(world.registry)));
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers({}, made, false, ValidIn(world.registry)));
		const std::vector withNull {made[0], entt::entity {entt::null}};
		EXPECT_FALSE(layout_marks::OnlyGoneNewcomers(withNull, made, false, ValidIn(world.registry)));
	}
}

namespace
{
// a carried prop's own component: the props are walked apart, the other things' walk leaves them out
struct Prop
{
	int value {0};
};

std::vector<entt::entity> OthersWalkOf(entt::registry& registry)
{
	std::vector<entt::entity> walk;
	registry.view<Shape, Place>(entt::exclude<Prop>).each([&walk](entt::entity entity, const Shape&, const Place&) {
		walk.push_back(entity);
	});
	return walk;
}

std::vector<entt::entity> PropsWalkOf(entt::registry& registry)
{
	std::vector<entt::entity> walk;
	registry.view<Prop, Shape, Place>().each(
	    [&walk](entt::entity entity, const Prop&, const Shape&, const Place&) { walk.push_back(entity); });
	return walk;
}

entt::entity MakeProp(entt::registry& registry, int value)
{
	const auto prop = registry.create();
	registry.emplace<Prop>(prop, value);
	registry.emplace<Shape>(prop, value);
	registry.emplace<Place>(prop, value);
	return prop;
}
} // namespace

// A newcomer that carries a prop (its prop a newcomer too, in the props' storage), made and destroyed again in either
// order while the original props stay: the props' walk and the other things' walk keep their order. A prop made in
// between that stays moves only the props' walk (their own path walks them again), never the others'
TEST(LayoutMarks, ANewcomerCarryingAPropGoneAgainKeepsThePropsWalkAndTheOthers)
{
	for (const bool propFirst : {false, true})
	{
		World world;
		const auto kept = std::array {MakeProp(world.registry, 50), MakeProp(world.registry, 51)};
		const auto others = OthersWalkOf(world.registry);
		const auto props = PropsWalkOf(world.registry);
		ASSERT_EQ(props.size(), kept.size());

		const auto newcomer = world.registry.create();
		world.registry.emplace<Place>(newcomer, 200);
		world.registry.emplace<Shape>(newcomer, 200);
		const auto carried = MakeProp(world.registry, 201);
		const std::array made {newcomer, carried};
		if (propFirst)
		{
			world.registry.destroy(carried);
			world.registry.destroy(newcomer);
		}
		else
		{
			world.registry.destroy(newcomer);
			world.registry.destroy(carried);
		}
		EXPECT_EQ(OthersWalkOf(world.registry), others) << propFirst;
		EXPECT_EQ(PropsWalkOf(world.registry), props) << propFirst;
		// the marks naming them (the newcomer's; the prop's go the props' own way): no change of the layout
		EXPECT_TRUE(layout_marks::OnlyGoneNewcomers(std::array {newcomer}, made, false, ValidIn(world.registry)));
	}

	// a newcomer gone while a prop made after it stays: its removal swaps that prop into its place in the walk's
	// storages, which the others' walk leaves out
	World world;
	static_cast<void>(MakeProp(world.registry, 50));
	const auto others = OthersWalkOf(world.registry);
	const auto newcomer = world.registry.create();
	world.registry.emplace<Place>(newcomer, 200);
	world.registry.emplace<Shape>(newcomer, 200);
	const auto staying = MakeProp(world.registry, 202);
	world.registry.destroy(newcomer);
	EXPECT_EQ(OthersWalkOf(world.registry), others);
	EXPECT_EQ(PropsWalkOf(world.registry).size(), 2U);
	EXPECT_TRUE(world.registry.valid(staying));
}

namespace
{
/// The entities made since the last write of the rows, as the draw keeps them (by the full entity)
struct MadeSince
{
	std::vector<entt::entity> made;
	entt::entity Create(entt::registry& registry)
	{
		const auto entity = registry.create();
		made.push_back(entity);
		return entity;
	}
	[[nodiscard]] auto Lookup() const
	{
		return [this](entt::entity entity) { return std::ranges::find(made, entity) != made.end(); };
	}
};
} // namespace

// An id given again within one interval: quiet when its older version was made in that interval too (it has no row),
// stale when it was an entity of the rows written (an original destroyed and its id given again)
TEST(LayoutMarks, AnIdGivenAgainIsStaleOnlyWhenItsOlderVersionMayHaveARow)
{
	entt::registry registry;
	const auto original = registry.create();
	// (the rows are written here: `original` has a row, nothing made since)
	MadeSince since;

	// a newcomer's id given again: v0 made, marked, destroyed, v1 made on its index
	const auto newcomer = since.Create(registry);
	registry.destroy(newcomer);
	const auto again = since.Create(registry);
	ASSERT_EQ(entt::to_entity(again), entt::to_entity(newcomer));
	ASSERT_EQ(entt::to_version(again), entt::to_version(newcomer) + 1);
	EXPECT_FALSE(layout_marks::IndexReuseMakesClassesStale(newcomer, again, since.Lookup()));

	// an original's id given again: stale
	registry.destroy(original);
	const auto inOriginalsPlace = since.Create(registry);
	ASSERT_EQ(entt::to_entity(inOriginalsPlace), entt::to_entity(original));
	EXPECT_TRUE(layout_marks::IndexReuseMakesClassesStale(original, inOriginalsPlace, since.Lookup()));

	// no mark before, or the same entity marked again: nothing to lose
	EXPECT_FALSE(layout_marks::IndexReuseMakesClassesStale(entt::null, again, since.Lookup()));
	EXPECT_FALSE(layout_marks::IndexReuseMakesClassesStale(again, again, since.Lookup()));
}

// A chain of ids given again in one interval, v0 to v3, each marked after the one before: quiet at every step when v0
// was made in the interval; stale at the first step when v0 was an original, then quiet (the marks the stale one left
// are all newcomers')
TEST(LayoutMarks, AChainOfIdsGivenAgainInOneIntervalIsQuietFromANewcomer)
{
	for (const bool fromOriginal : {false, true})
	{
		entt::registry registry;
		MadeSince since;
		auto marked = fromOriginal ? registry.create() : since.Create(registry);
		std::vector<bool> stale;
		for (int step = 1; step <= 3; ++step)
		{
			registry.destroy(marked);
			const auto now = since.Create(registry);
			ASSERT_EQ(entt::to_version(now), static_cast<entt::id_type>(step));
			stale.push_back(layout_marks::IndexReuseMakesClassesStale(marked, now, since.Lookup()));
			marked = now;
		}
		EXPECT_EQ(stale, std::vector<bool>({fromOriginal, false, false})) << fromOriginal;
	}
}

// An id given again across two intervals: v0 made in the first, the rows written (v0 has a row), v1 made in the
// second: stale
TEST(LayoutMarks, AnIdGivenAgainAcrossTwoIntervalsIsStale)
{
	entt::registry registry;
	MadeSince first;
	const auto made = first.Create(registry);
	// (the rows are written: v0 has a row; the entities made since start again)
	MadeSince second;
	registry.destroy(made);
	const auto again = second.Create(registry);
	ASSERT_EQ(entt::to_entity(again), entt::to_entity(made));
	EXPECT_TRUE(layout_marks::IndexReuseMakesClassesStale(made, again, second.Lookup()));
	// (in the first interval, the same pair would have been quiet)
	EXPECT_FALSE(layout_marks::IndexReuseMakesClassesStale(
	    made, again, [&](entt::entity entity) { return first.Lookup()(entity) || entity == again; }));
}
