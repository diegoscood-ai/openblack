/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The two levels of the draw's dirty flag: which components change the draw layout (ecs::k_ChangesDrawLayout), what
// the Registry tells the rendering system for each operation (a fake one, injected through the Locator), and what a
// PrepareDraw does for each combination of flags (systems::ChooseDrawUpdate), and when a frame prepares the draw at all
// (systems::ShouldPrepareDraw).

#include <array>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "ECS/AnimalAIDetail.h"
#include "ECS/CarriedProps.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBodyMetrics.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/DrawMesh.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/SpecularColour.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/TreeRoots.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Unlit.h"
#include "ECS/DrawLayoutComponents.h"
#include "ECS/PlayerCreature.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DrawUpdate.h"
#include "ECS/Systems/PlacementLogInterface.h"
#include "ECS/Systems/RenderingSystemInterface.h"
#include "Locator.h"
#include "Profiler.h"
#include "support/RestoreService.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::components;
using openblack::ecs::systems::ChooseDrawUpdate;
using openblack::ecs::systems::DrawUpdate;
using openblack::ecs::systems::ShouldPrepareDraw;

namespace
{
/// Counts what the Registry asks of the draw
class FakeRendering final: public systems::RenderingSystemInterface
{
public:
	void SetDirty() override
	{
		++dirty;
		named.push_back(entt::null);
	}
	void SetDirty(entt::entity entity) override
	{
		++dirty;
		named.push_back(entity);
	}
	void SetLayoutDirty() override { ++layout; }
	void PropsChanged() override { ++props; }
	void PropGoneMovedOthers() override { ++propsMovedOthers; }
	void SetRowClassesStale() override { ++rowClasses; }
	void RowClassesChangedFor(entt::entity entity) override
	{
		++marked;
		lastMarked = entity;
	}
	void PrepareDraw(bool /*drawBoundingBox*/, bool /*drawFootpaths*/, bool /*drawStreams*/) override {}
	[[nodiscard]] const systems::RenderContext& GetContext() override { throw std::logic_error("no context"); }
	int dirty {0};
	int layout {0};
	int rowClasses {0};
	int marked {0};
	int props {0};
	int propsMovedOthers {0};
	entt::entity lastMarked {entt::null};
	/// each value change's entity, entt::null for one that named none
	std::vector<entt::entity> named;
};

class DrawLayoutRegistry: public ::testing::Test
{
protected:
	void SetUp() override { Locator::rendereringSystem::emplace<FakeRendering>(); }
	[[nodiscard]] static FakeRendering& Fake() { return static_cast<FakeRendering&>(Locator::rendereringSystem::value()); }
	/// The counts since the last call: {value, layout}
	static std::pair<int, int> Take()
	{
		auto& fake = Fake();
		const std::pair<int, int> counts {fake.dirty, fake.layout};
		fake.dirty = 0;
		fake.layout = 0;
		return counts;
	}

	test::RestoreService<Locator::rendereringSystem> _restore;
	Registry _registry;
};

/// Lists what the registry tells the hand's pick
class FakePlacement final: public systems::PlacementLogInterface
{
public:
	void Moved(entt::entity entity) override { moved.push_back(entity); }
	void Everything() override {}
	Taken Take() override { return {.moved = moved, .everything = false}; }
	[[nodiscard]] std::span<const entt::entity> Pending() const override { return moved; }
	std::vector<entt::entity> moved;
};

constexpr std::pair<int, int> k_Value {1, 0};
constexpr std::pair<int, int> k_Layout {0, 1};
constexpr std::pair<int, int> k_Nothing {0, 0};
} // namespace

TEST(DrawLayout, TheComponentsOfTheLayout)
{
	// the ranges and the drawn mesh
	EXPECT_TRUE(k_ChangesDrawLayout<Mesh>);
	EXPECT_TRUE(k_ChangesDrawLayout<const Transform>);
	EXPECT_TRUE(k_ChangesDrawLayout<DrawMesh>);
	EXPECT_TRUE(k_ChangesDrawLayout<MorphWithTerrain>);
	EXPECT_TRUE(k_ChangesDrawLayout<Alpha>);
	EXPECT_TRUE(k_ChangesDrawLayout<NotDrawn>);
	EXPECT_TRUE(k_ChangesDrawLayout<Unavailable>);
	// the static shadow casters
	EXPECT_TRUE(k_ChangesDrawLayout<Abode>);
	EXPECT_TRUE(k_ChangesDrawLayout<Field>);
	EXPECT_TRUE(k_ChangesDrawLayout<Pot>);
	// the rows the model light leaves alone
	EXPECT_TRUE(k_ChangesDrawLayout<Unlit>);
	// what only changes a row
	EXPECT_FALSE(k_ChangesDrawLayout<UvScroll>);
	EXPECT_FALSE(k_ChangesDrawLayout<SpecularColour>);
	EXPECT_TRUE((k_AnyChangesDrawLayout<UvScroll, Alpha>));
	EXPECT_FALSE((k_AnyChangesDrawLayout<UvScroll, SpecularColour>));
}

TEST_F(DrawLayoutRegistry, AssignAndRemove)
{
	const auto entity = _registry.Create();
	_registry.Assign<Alpha>(entity);
	EXPECT_EQ(Take(), k_Layout);
	_registry.Assign<UvScroll>(entity);
	EXPECT_EQ(Take(), k_Value);
	_registry.AssignOrReplace<UvScroll>(entity);
	EXPECT_EQ(Take(), k_Value);
	// a layout component replaced keeps the entity's ranges
	_registry.AssignOrReplace<Alpha>(entity, 0.5f);
	EXPECT_EQ(Take(), k_Value);
	_registry.Remove<UvScroll>(entity);
	EXPECT_EQ(Take(), k_Value);
	// several at once: any of the layout's that the entity has
	_registry.Assign<UvScroll>(entity);
	Take();
	_registry.Remove<UvScroll, Alpha>(entity);
	EXPECT_EQ(Take(), k_Layout);
	// removing what the entity does not have changes nothing in the draw lists
	_registry.Remove<Alpha, NotDrawn>(entity);
	EXPECT_EQ(Take(), k_Value);
	// a layout component gained through AssignOrReplace
	_registry.AssignOrReplace<NotDrawn>(entity);
	EXPECT_EQ(Take(), k_Layout);
	_registry.Remove<Alpha, NotDrawn>(entity);
	EXPECT_EQ(Take(), k_Layout);
}

TEST_F(DrawLayoutRegistry, SetDirtyDestroyResetAndState)
{
	const auto entity = _registry.Create();
	_registry.SetDirty();
	EXPECT_EQ(Take(), k_Value);
	// the simulation-only operations say nothing to the draw
	_registry.AssignState<SpecularColour>(entity);
	_registry.RemoveState<SpecularColour>(entity);
	EXPECT_EQ(Take(), k_Nothing);
	// an entity gone, or all of them
	_registry.Destroy(entity);
	EXPECT_EQ(Take(), k_Layout);
	_registry.Reset();
	EXPECT_EQ(Take(), k_Layout);
}

// A value change names its entity, so its row alone may be written again: a component's change and SetDirty with an
// entity or a list of them; SetDirty with none names none (every row)
TEST_F(DrawLayoutRegistry, AValueChangeNamesItsEntity)
{
	const auto entity = _registry.Create();
	const auto other = _registry.Create();
	Fake().named.clear();
	_registry.Assign<UvScroll>(entity);
	_registry.AssignOrReplace<UvScroll>(other);
	_registry.SetDirty(entity);
	const std::array both {entity, other};
	_registry.SetDirty(both);
	_registry.SetDirty();
	EXPECT_EQ(Fake().named, (std::vector<entt::entity> {entity, other, entity, entity, other, entt::null}));
	// a layout change names nothing: the draw lists are made again
	Fake().named.clear();
	_registry.Assign<Alpha>(entity);
	EXPECT_TRUE(Fake().named.empty());
}

// While a row's write records, every read through the registry of an entity other than the row's own is an edge from
// the row to it, raw storages' reads too; no read is noted once the recording stops
TEST_F(DrawLayoutRegistry, ARowsWriteRecordsTheOtherEntitiesItReads)
{
	const auto row = _registry.Create();
	const auto source = _registry.Create();
	const auto storageSource = _registry.Create();
	_registry.Assign<UvScroll>(source);
	_registry.Assign<UvScroll>(storageSource);
	RowReads reads {.reader = row};
	{
		const Registry::RecordReadsScope recording(&reads);
		static_cast<void>(_registry.AllOf<UvScroll>(row));
		static_cast<void>(std::as_const(_registry).TryGet<const UvScroll>(source));
		static_cast<void>(_registry.Valid(source));
		static_cast<void>(Registry::TryGetIn<UvScroll>(_registry.StorageIfAny<UvScroll>(), storageSource));
		static_cast<void>(Registry::Contains(_registry.StorageIfAny<UvScroll>(), storageSource));
		// a scope within it restores the outer one as it ends
		RowReads inner {.reader = source};
		{
			const Registry::RecordReadsScope nested(&inner);
			static_cast<void>(_registry.AllOf<UvScroll>(row));
		}
		static_cast<void>(_registry.AllOf<UvScroll>(source));
		EXPECT_EQ(inner.edges, (std::vector<std::pair<entt::entity, entt::entity>> {{source, row}}));
	}
	static_cast<void>(_registry.AllOf<UvScroll>(source));
	EXPECT_EQ(reads.edges, (std::vector<std::pair<entt::entity, entt::entity>> {
	                           {row, source}, {row, source}, {row, storageSource}, {row, storageSource}, {row, source}}));
}

TEST(DrawLayout, TheRowsRarerParts)
{
	EXPECT_TRUE(k_ChangesRowClasses<UvScroll>);
	EXPECT_TRUE(k_ChangesRowClasses<const TreeRoots>);
	EXPECT_TRUE(k_ChangesRowClasses<Animal>);
	EXPECT_TRUE(k_ChangesRowClasses<OneOffSpellSeed>);
	EXPECT_TRUE(k_ChangesRowClasses<MagicShield>);
	EXPECT_TRUE(k_ChangesRowClasses<SpellIcon>);
	EXPECT_TRUE(k_ChangesRowClasses<SpellSeedGraphic>);
	EXPECT_TRUE(k_ChangesRowClasses<Temple>);
	EXPECT_TRUE(k_ChangesRowClasses<Scaffold>);
	EXPECT_TRUE(k_ChangesRowClasses<Graveyard>);
	EXPECT_TRUE(k_ChangesRowClasses<SuperVillager>);
	EXPECT_FALSE(k_ChangesRowClasses<SpecularColour>);
	EXPECT_FALSE(k_ChangesRowClasses<Alpha>);
}

// A part of a row's classes gained or lost marks that entity's row alone, which finds its classes again at the next walk
TEST_F(DrawLayoutRegistry, ARarerPartGainedOrLostHasTheRowsClassesFoundAgain)
{
	const auto entity = _registry.Create();
	const auto stale = [entity]() {
		auto& fake = Fake();
		const int count = fake.marked;
		EXPECT_TRUE(count == 0 || fake.lastMarked == entity);
		fake.marked = 0;
		fake.lastMarked = entt::null;
		return count;
	};
	// gained, through Assign or AssignOrReplace
	_registry.Assign<UvScroll>(entity);
	EXPECT_EQ(stale(), 1);
	_registry.AssignOrReplace<TreeRoots>(entity);
	EXPECT_EQ(stale(), 1);
	// replaced: the entity still has it
	_registry.AssignOrReplace<UvScroll>(entity);
	_registry.AssignOrReplace<TreeRoots>(entity);
	EXPECT_EQ(stale(), 0);
	// lost, alone or with others; one it has not changes nothing
	_registry.Remove<UvScroll>(entity);
	EXPECT_EQ(stale(), 1);
	_registry.Remove<UvScroll>(entity);
	EXPECT_EQ(stale(), 0);
	_registry.Remove<SpecularColour, TreeRoots>(entity);
	EXPECT_EQ(stale(), 1);
	// a component of the layout with one: the entity's row is marked as well as the layout
	_registry.Assign<UvScroll>(entity);
	stale();
	Take();
	_registry.Remove<UvScroll, Alpha>(entity);
	EXPECT_EQ(stale(), 1);
	_registry.Assign<Alpha>(entity);
	_registry.Assign<UvScroll>(entity);
	stale();
	Take();
	_registry.Remove<UvScroll, Alpha>(entity);
	EXPECT_EQ(Take(), k_Layout);
	EXPECT_EQ(stale(), 1);
	// what is not a rarer part says nothing
	_registry.Assign<SpecularColour>(entity);
	EXPECT_EQ(stale(), 0);
	// the pools cleared with the land: a layout mark, which finds every row's classes again
	_registry.Assign<UvScroll>(entity);
	stale();
	Take();
	Fake().rowClasses = 0;
	_registry.Reset();
	EXPECT_EQ(Take(), k_Layout);
	// a new registry: every row's classes are found again
	EXPECT_EQ(Fake().rowClasses, 1);
}

TEST(DrawLayout, WhatAPrepareDrawDoes)
{
	// nothing changed
	EXPECT_EQ(ChooseDrawUpdate(false, false, false, false), DrawUpdate::None);
	EXPECT_EQ(ChooseDrawUpdate(false, false, false, true), DrawUpdate::None);
	// only values: a refill, unless the debug boxes are drawn (only a rebuild writes their rows)
	EXPECT_EQ(ChooseDrawUpdate(true, false, false, false), DrawUpdate::Refill);
	EXPECT_EQ(ChooseDrawUpdate(true, false, false, true), DrawUpdate::Rebuild);
	// the layout, or a debug view turned on or off
	EXPECT_EQ(ChooseDrawUpdate(true, true, false, false), DrawUpdate::Rebuild);
	EXPECT_EQ(ChooseDrawUpdate(false, true, false, false), DrawUpdate::Rebuild);
	EXPECT_EQ(ChooseDrawUpdate(false, false, true, false), DrawUpdate::Rebuild);
	EXPECT_EQ(ChooseDrawUpdate(true, false, true, true), DrawUpdate::Rebuild);
}

TEST(DrawLayout, NoPrepareDrawWhileAFilmHidesTheWorld)
{
	EXPECT_TRUE(ShouldPrepareDraw(true, false));
	// a full screen film, or the falling spell's: the scene is not drawn
	EXPECT_FALSE(ShouldPrepareDraw(true, true));
	// the debug option that turns the entities off
	EXPECT_FALSE(ShouldPrepareDraw(false, false));
	EXPECT_FALSE(ShouldPrepareDraw(false, true));
}

// (frame stats) A draw is counted under the innermost stage open as it is submitted, the last slot holding those with
// none open; the counts move to the last frame's at each frame, and nothing is counted while counting is off
TEST(DrawLayout, TheProfilerCountsEachDrawUnderTheStageOpen)
{
	Profiler profiler;
	profiler.CountDraw();
	profiler.Frame();
	EXPECT_EQ(profiler.DrawsLastFrame().back(), 0u);
	profiler.SetDrawCounting(true);
	profiler.CountDraw();
	profiler.Begin(Profiler::Stage::MainPass);
	profiler.CountDraw();
	profiler.Begin(Profiler::Stage::MainPassDrawModels);
	profiler.CountDraw();
	profiler.CountDraw();
	profiler.End(Profiler::Stage::MainPassDrawModels);
	profiler.CountDraw();
	profiler.End(Profiler::Stage::MainPass);
	profiler.Frame();
	const auto& draws = profiler.DrawsLastFrame();
	EXPECT_EQ(draws.back(), 1u);
	EXPECT_EQ(draws.at(static_cast<size_t>(Profiler::Stage::MainPass)), 2u);
	EXPECT_EQ(draws.at(static_cast<size_t>(Profiler::Stage::MainPassDrawModels)), 2u);
	// a new frame starts from none
	profiler.Frame();
	EXPECT_EQ(profiler.DrawsLastFrame().at(static_cast<size_t>(Profiler::Stage::MainPass)), 0u);
}

// A scale written in place through Registry::Redrawn, as a young animal's growth writes it (animal_ai's Grown): the
// value given back, the thing's row alone written again and the hand's pick told; no layout mark
TEST_F(DrawLayoutRegistry, AScaleWrittenInPlaceAsAnAnimalGrowsMarksItsRowAndTellsThePick)
{
	const test::RestoreService<Locator::placementLog> keepLog;
	auto& log = static_cast<FakePlacement&>(Locator::placementLog::emplace<FakePlacement>());
	const auto animal = _registry.Create();
	auto& transform = _registry.Assign<Transform>(animal, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(0.5f));
	Take();
	Fake().named.clear();
	// (the Assign of its Transform told the log already: cleared, so the log holds only what Redrawn tells)
	log.moved.clear();
	// Redrawn: SetDirty(animal) -> one value mark naming it {1, 0}; TellPlacement -> the log lists it once
	transform.scale = _registry.Redrawn(animal, glm::vec3(0.75f));
	EXPECT_EQ(transform.scale, glm::vec3(0.75f));
	EXPECT_EQ(Take(), k_Value);
	EXPECT_EQ(Fake().named, (std::vector {animal}));
	EXPECT_EQ(log.moved, (std::vector {animal}));
	// the growth's own helper, on the game's registry: the same marks for that registry's animal
	const test::RestoreService<Locator::entitiesRegistry> keepRegistry;
	auto& game = Locator::entitiesRegistry::emplace<Registry>();
	const auto young = game.Create();
	log.moved.clear();
	Fake().named.clear();
	EXPECT_EQ(animal_ai::detail::Grown(young, glm::vec3(0.6f)), glm::vec3(0.6f));
	EXPECT_EQ(Take(), k_Value);
	EXPECT_EQ(Fake().named, (std::vector {young}));
	EXPECT_EQ(log.moved, (std::vector {young}));
}

// A creature's body given its size (player_creature::GiveBodySize, each turn in ProcessCreature): the scale it is
// drawn at goes into its drawn pose, which its row's matrix reads, so its row alone is written again when that scale
// changes, and not when the same size is given again
TEST_F(DrawLayoutRegistry, ACreaturesBodyGivenANewSizeMarksItsRowAndTheSameSizeDoesNot)
{
	const test::RestoreService<Locator::placementLog> keepLog;
	auto& log = static_cast<FakePlacement&>(Locator::placementLog::emplace<FakePlacement>());
	const auto creature = _registry.Create();
	_registry.Assign<Creature>(creature);
	_registry.AssignState<CreatureDrawPose>(creature);
	// measures of a body, so the drawn scale comes from them and no mesh is looked up
	_registry.AssignState<CreatureBodyMetrics>(creature, CreatureBodyMetrics {.restHeight = 48.0f, .reach = 16.0f});
	Take();
	Fake().named.clear();
	log.moved.clear();
	// size 1: scale 1 x 15 (the height at size one) / 48 (the rest height) = 0.3125; the pose had none, a change ->
	// one value mark naming it {1, 0}, and the log lists it once
	player_creature::GiveBodySize(_registry, creature, 1.0f, false);
	EXPECT_EQ(_registry.Get<const CreatureDrawPose>(creature).scale, glm::vec3(0.3125f));
	EXPECT_EQ(Take(), k_Value);
	EXPECT_EQ(Fake().named, (std::vector {creature}));
	EXPECT_EQ(log.moved, (std::vector {creature}));
	// size 1 again: the same 0.3125 -> no mark {0, 0}, nothing told
	log.moved.clear();
	player_creature::GiveBodySize(_registry, creature, 1.0f, false);
	EXPECT_EQ(_registry.Get<const CreatureDrawPose>(creature).scale, glm::vec3(0.3125f));
	EXPECT_EQ(Take(), k_Nothing);
	EXPECT_TRUE(log.moved.empty());
	// size 2: 2 x 15 / 48 = 0.625 -> the row marked again {1, 0}
	player_creature::GiveBodySize(_registry, creature, 2.0f, false);
	EXPECT_EQ(_registry.Get<const CreatureDrawPose>(creature).scale, glm::vec3(0.625f));
	EXPECT_EQ(Take(), k_Value);
	EXPECT_EQ(log.moved, (std::vector {creature}));
}

// A row's plan names its thing the reader before reading the thing's own mesh and transform: those reads are no edge.
// Read before the naming, they are noted as the row before reading this thing (a false edge, which the carried props'
// frame's walk of its kept things made, and a whole walk, given them by its view, never does)
TEST_F(DrawLayoutRegistry, AThingsOwnReadsForItsPlanAreNoEdgeOnceItIsNamedTheReader)
{
	const auto first = _registry.Create();
	const auto second = _registry.Create();
	for (const auto entity : {first, second})
	{
		_registry.Assign<Mesh>(entity, entt::id_type {1}, int8_t {0}, int8_t {0});
		_registry.Assign<Transform>(entity, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	}
	const auto& registry = std::as_const(_registry);
	// named first, as the kept things' walk does now: each thing's two reads are its own (reader == source), no edge
	RowReads named;
	{
		const Registry::RecordReadsScope recording(&named);
		for (const auto entity : {first, second})
		{
			named.reader = entity;
			static_cast<void>(registry.Get<const Mesh>(entity));
			static_cast<void>(registry.Get<const Transform>(entity));
		}
	}
	EXPECT_TRUE(named.edges.empty());
	// read before the naming, as the walk did: the first thing's reads have no reader yet (entt::null, kept as the
	// reader of an edge, as Note only drops a null source), the second's are noted as the first reading it, twice
	RowReads late;
	{
		const Registry::RecordReadsScope recording(&late);
		for (const auto entity : {first, second})
		{
			static_cast<void>(registry.Get<const Mesh>(entity));
			static_cast<void>(registry.Get<const Transform>(entity));
			late.reader = entity;
		}
	}
	EXPECT_EQ(late.edges, (std::vector<std::pair<entt::entity, entt::entity>> {
	                          {entt::null, first}, {entt::null, first}, {first, second}, {first, second}}));
}

// A carried prop's draw component removed while it lives is a layout change, as for any other thing; its destroy
// stays a props' change
TEST_F(DrawLayoutRegistry, ALayoutComponentRemovedFromALiveCarriedPropLaysTheDrawOutAgain)
{
	const auto owner = _registry.Create();
	const auto prop = _registry.Create();
	_registry.Assign<CarriedProp>(prop, owner, 2);
	_registry.Assign<Transform>(prop, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	_registry.Assign<Mesh>(prop, entt::id_type {1}, int8_t {0}, int8_t {0});
	Take();
	Fake().props = 0;
	// Remove<Mesh>: Mesh is a layout component the prop has, so layout = true; the prop branch leaves "Remove" out, so
	// prop = false and layoutMark = true: SetLayoutDirty once, PropsChanged never (before the guard: PropsChanged once,
	// no layout mark)
	_registry.Remove<Mesh>(prop);
	EXPECT_EQ(Take(), k_Layout);
	EXPECT_EQ(Fake().props, 0);
	// its destroy: layout = true, a live CarriedProp, "Destroy": prop = true, PropsChanged once, no layout mark; the
	// mesh storage no longer holds it, and it is the transform storage's only entry (place 0 of 1: 0 + 1 >= 1), so no
	// other thing moves and PropGoneMovedOthers is not called
	_registry.Destroy(prop);
	EXPECT_EQ(Take(), k_Nothing);
	EXPECT_EQ(Fake().props, 1);
	EXPECT_EQ(Fake().propsMovedOthers, 0);
}
