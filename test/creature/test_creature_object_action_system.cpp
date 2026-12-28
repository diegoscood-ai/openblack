/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The creature object-action system with fake animations and locomotion: what can be eaten, picked up and knocked
// down, the actions playing on by the turn while the frame only draws, a villager eaten going out as any death does,
// the moments things are taken hold of and let go of drawn at once where they are, and what is held drawn in the hand
// where the body is drawn between turns

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>
#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <span>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtx/vec_swizzle.hpp>
#include <glm/vector_relational.hpp>
#include <gtest/gtest.h>

#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Audio/Game/BankTables.h"
#include "Creature/CreatureEating.h"
#include "Creature/CreatureFriendAgendas.h"
#include "Creature/CreatureHold.h"
#include "Creature/CreatureLayers.h"
#include "Creature/CreatureLean.h"
#include "Creature/CreatureMorph.h"
#include "Creature/CreatureObjectActions.h"
#include "Creature/CreatureReach.h"
#include "Creature/CreatureThrow.h"
#include "Creature/CreatureTurnPose.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureBodyMetrics.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/CreatureTurnPose.h"
#include "ECS/Components/Field.h"
#include "ECS/Components/Indestructible.h"
#include "ECS/Components/Life.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/NotDrawn.h"
#include "ECS/Components/Physics.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreaturePose.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectFlags.h"
#include "ECS/ObjectMetrics.h"
#include "ECS/PlacedTurn.h"
#include "ECS/Systems/BuildingDamageSystemInterface.h"
#include "ECS/Systems/Implementations/CreatureObjectActionSystem.h"
#include "ECS/Systems/Implementations/MapCellsSystem.h"
#include "ECS/Systems/Implementations/VillagerPhysics.h"
#include "ECS/Systems/SoundTagSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "creature/CreatureSystemFakes.h"
#include "creature/CreatureSystemWorld.h"
#include "support/GameEndFakes.h"
#include "support/LandFakes.h"
#include "support/RestoreService.h"
#include "support/TestServices.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::ecs::components;
using openblack::ecs::systems::CreatureObjectActionSystem;
namespace fakes = openblack::test::creature_fakes;
using creature_object_actions::Kind;
using creature_object_actions::Status;
using Phase = CreatureObjectAction::Phase;

namespace
{
/// The sound tags: each point's tag made is kept; everything else does nothing
class PointSounds final: public ecs::systems::SoundTagSystemInterface
{
public:
	struct Made
	{
		glm::vec3 point;
		int sample;
		int mode;
		int loops;
		bool extra3DFlag;
		bool is3D;
		audio::SfxBank bank;
		int delay;
	};
	std::vector<Made> made;

	void ProcessTurn() override {}
	void SetActive(TagId, bool) override {}
	TagId CreatePointSound(const glm::vec3& point, int sample, int mode, int loops, bool extra3DFlag, bool is3D,
	                       audio::SfxBank bank, int delay) override
	{
		made.push_back({.point = point,
		                .sample = sample,
		                .mode = mode,
		                .loops = loops,
		                .extra3DFlag = extra3DFlag,
		                .is3D = is3D,
		                .bank = bank,
		                .delay = delay});
		return static_cast<TagId>(made.size());
	}
	TagId CreatePointSound(const glm::vec3&, int, int, int, bool, bool, audio::AtmosType, int) override { return 0; }
	TagId Create(entt::entity, const glm::vec3&, int, bool, int, int, bool, bool, audio::SfxBank, int) override { return 0; }
	TagId CreateAtMarker(const glm::vec3&, int, int, int, bool, audio::SfxBank) override { return 0; }
	void Remove(entt::entity, int, audio::SfxBank, bool) override {}
	void Delete(TagId) override {}
	[[nodiscard]] bool Exists(TagId) const override { return false; }
	void Clear() override {}
	[[nodiscard]] std::optional<glm::vec3> TagSoundPoint(TagId) const override { return std::nullopt; }
	[[nodiscard]] std::optional<glm::vec3> Point(TagId) const override { return std::nullopt; }
};

/// Broken buildings that never break, but keep every strike with no body
class KickedBuildings final: public ecs::systems::BuildingDamageSystemInterface
{
public:
	struct Strike
	{
		entt::entity building;
		entt::entity hitter;
		std::optional<PlayerNames> player;
		float radius;
		std::vector<BodilessBlow> blows;
		bool byCreature {false};
	};
	std::vector<Strike> strikes;

	bool ReactToImpact(entt::entity, ecs::PhysicsEntry&, bool) override { return true; }
	bool StrikeWithoutBody(entt::entity building, entt::entity hitter, std::optional<PlayerNames> player, float radius,
	                       std::span<const BodilessBlow> blows, bool byCreature) override
	{
		strikes.push_back({.building = building,
		                   .hitter = hitter,
		                   .player = player,
		                   .radius = radius,
		                   .blows = std::vector<BodilessBlow>(blows.begin(), blows.end()),
		                   .byCreature = byCreature});
		return true;
	}
	entt::entity PieceAtRest(entt::entity fragment, const glm::mat3&, glm::vec3) override { return fragment; }
	void ProcessTurn() override {}
	void DestroyFragment(entt::entity) override {}
	void ConnectDamageListener() override {}
	void Redraw(entt::entity) override {}
	void RemoveDamage(entt::entity) override {}
	void ForgetHitter(entt::entity, entt::entity) override {}
	void AppendDamageMeshes(graphics::world_triangles::Frame&, const physics::damage::Mesh::FrameLight&, float) override {}
	void SnapshotDamageMeshes(std::vector<ecs::systems::DamageMeshDraw>& out, const physics::damage::Mesh::FrameLight&,
	                          float) override
	{
		out.clear();
	}
	void AppendDamageMeshes(graphics::world_triangles::Frame&, const std::vector<ecs::systems::DamageMeshDraw>&) override {}
};

class CreatureObjectActionSystemTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		test::EmplaceMapAndVillagerDefaults();
		Locator::mapCellsSystem::emplace<ecs::systems::MapCellsSystem>();
		_animation = &static_cast<fakes::FakeAnimation&>(Locator::creatureAnimationSystem::emplace<fakes::FakeAnimation>());
		_animation->bone = glm::vec3(0.0f, 10.0f, 0.0f);
		_locomotion = &static_cast<fakes::FakeLocomotion&>(Locator::creatureLocomotionSystem::emplace<fakes::FakeLocomotion>());
		auto& info = _world.Info();
		info.villager.at(0).foodValue = 5.0f;
		info.villager.at(0).weight = 2.0f;
		info.mobileObject.at(static_cast<size_t>(MobileObjectInfo::LumpOfPoo)).foodValue = 0.0f;
		info.mobileObject.at(static_cast<size_t>(MobileObjectInfo::Ball)).weight = 1.0f;
	}
	void TearDown() override { test::ResetMapAndVillagerDefaults(); }

	static entt::entity Thing(glm::vec3 position)
	{
		auto& registry = test::creature_world::World::Registry();
		const auto entity = registry.Create();
		registry.Assign<Transform>(entity, position, glm::mat3(1.0f), glm::vec3(1.0f));
		return entity;
	}
	static entt::entity Rock(glm::vec3 position)
	{
		const auto entity = Thing(position);
		test::creature_world::World::Registry().Assign<MobileObject>(entity, MobileObjectInfo::Ball);
		return entity;
	}
	/// A Giant Ape with its rig in the cache, so that it has hands to act with
	entt::entity Ape()
	{
		test::creature_block::Block block;
		block.clips = {test::creature_block::Clip {}};
		_world.LoadApeRig(block, {{"move", {"Cstand"}}});
		return test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f));
	}
	/// An action at its moment, playing one animation
	static CreatureObjectAction AtItsMoment(Kind kind, std::optional<entt::entity> target)
	{
		CreatureObjectAction action {.kind = kind, .phase = Phase::Playing, .status = Status::Running, .target = target};
		action.animations.front() = creature_throw::k_Eat;
		action.weights.front() = 1.0f;
		action.animationCount = 1;
		action.durationMs = 1000.0f;
		return action;
	}
	static void Hold(entt::entity creature, entt::entity object)
	{
		auto& registry = test::creature_world::World::Registry();
		registry.AssignState<CreatureHeldObject>(creature, CreatureHeldObject {.object = object});
		registry.AssignState<HeldByCreature>(object, HeldByCreature {.creature = creature});
	}

	const test::ScopedDefaultFileSystem _fileSystem;
	// the world lists a creature eating or knocking a thing down reaches (the dead list, the fires...), reset after the
	// registry as the game's shutdown does
	const test::ScopedWorldSystems _worldSystems;
	test::creature_world::World _world;
	const test::RestoreService<Locator::mapCellsSystem> _restoreCells;
	const test::RestoreService<Locator::creatureAnimationSystem> _restoreAnimation;
	const test::RestoreService<Locator::creatureLocomotionSystem> _restoreLocomotion;
	const test::RestoreService<Locator::handSystem> _restoreHand;
	fakes::FakeAnimation* _animation {nullptr};
	fakes::FakeLocomotion* _locomotion {nullptr};
	CreatureObjectActionSystem _system;
};
} // namespace

TEST_F(CreatureObjectActionSystemTest, WhatCanBeEatenPickedUpAndKnockedDown)
{
	auto& registry = test::creature_world::World::Registry();
	const auto villager = Thing(glm::vec3(0.0f));
	registry.Assign<Villager>(villager);
	const auto rock = Rock(glm::vec3(0.0f));
	const auto tree = Thing(glm::vec3(0.0f));
	registry.Assign<Tree>(tree);
	const auto creature = test::creature_world::World::MakeCreature();

	EXPECT_EQ(_system.FoodValueOf(villager), std::optional(5.0f));
	EXPECT_FALSE(_system.FoodValueOf(rock).has_value());
	EXPECT_FALSE(_system.FoodValueOf(creature).has_value());
	// a villager and a mobile object go by the creature's reach, which a creature without its species' meshes has none of
	EXPECT_FALSE(_system.CanPickUp(creature, villager));
	EXPECT_FALSE(_system.CanPickUp(creature, rock));
	EXPECT_FALSE(_system.CanPickUp(creature, tree));
	EXPECT_FALSE(_system.CanPickUp(creature, creature));
	EXPECT_TRUE(_system.CanDestroy(tree));
	EXPECT_TRUE(_system.CanDestroy(rock));
	EXPECT_FALSE(_system.CanDestroy(villager));
	// something going is none of these
	ecs::ToBeDeleted(rock);
	EXPECT_FALSE(_system.CanPickUp(creature, rock));
	EXPECT_FALSE(_system.CanDestroy(rock));
}

// A pick-up of a thing still there that can't be picked up found no way to it, which the mind keeps in mind; one of a
// thing that is no longer available fails with no more said, and only a pick-up's no way is kept in mind
TEST_F(CreatureObjectActionSystemTest, APickUpOfAThingItCantPickUpFindsNoWayToIt)
{
	using creature_object_actions::Failure;
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto tree = Thing(glm::vec3(110.0f, 0.0f, 100.0f));
	registry.Assign<Tree>(tree);
	EXPECT_FALSE(_system.PickUp(creature, tree));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	EXPECT_EQ(_system.GetFailure(creature), Failure::NoWay);

	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	ecs::ToBeDeleted(rock);
	EXPECT_FALSE(_system.PickUp(creature, rock));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	EXPECT_EQ(_system.GetFailure(creature), Failure::Other);

	using creature_object_actions::Kind;
	EXPECT_TRUE(creature_object_actions::LeavesThingAlone(Kind::PickUp, Failure::NoWay));
	EXPECT_FALSE(creature_object_actions::LeavesThingAlone(Kind::PickUp, Failure::Other));
	EXPECT_FALSE(creature_object_actions::LeavesThingAlone(Kind::Keep, Failure::NoWay));
}

// A stomp of a thing still there that is not in the map found no way to it, which the mind keeps in mind, at its start
// and on every turn of its walk; a kick's failure is not kept in mind
TEST_F(CreatureObjectActionSystemTest, AStompOfAThingOutOfTheMapFindsNoWayToIt)
{
	using creature_object_actions::Failure;
	using creature_object_actions::Kind;
	const auto creature = Ape();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	ASSERT_FALSE(ecs::map_cells::IsObjectInMap(rock));
	EXPECT_FALSE(_system.Destroy(creature, rock));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	EXPECT_EQ(_system.GetFailure(creature), Failure::NoWay);

	// In the map at the start, it walks; taken out of the map on the way, the stomp stops
	ecs::map_cells::InsertMapObject(rock);
	ASSERT_TRUE(ecs::map_cells::IsObjectInMap(rock));
	EXPECT_TRUE(_system.Destroy(creature, rock));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);
	ecs::map_cells::RemoveMapObject(rock);
	_system.ProcessApproach();
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	EXPECT_EQ(_system.GetFailure(creature), Failure::NoWay);

	EXPECT_TRUE(creature_object_actions::LeavesThingAlone(Kind::Destroy, Failure::NoWay));
	EXPECT_FALSE(creature_object_actions::LeavesThingAlone(Kind::Destroy, Failure::Other));
	EXPECT_FALSE(creature_object_actions::LeavesThingAlone(Kind::Kick, Failure::NoWay));
}

TEST_F(CreatureObjectActionSystemTest, APotGoesByTheThingsTestAndAPileByItsOwn)
{
	// A pot by the test of things in general (no reach without the species' meshes: refused); a pile by its flag and
	// its row alone: a food pile and magic food never (their rows may not move), food in the hand's pile when its row
	// may, unless it cannot be picked up; on the map or off it alike
	auto& info = _world.Info();
	const auto row = [&info](PotInfo kind, PotType type, uint32_t physics) {
		auto& r = info.pot.at(static_cast<size_t>(kind));
		r.potType = type;
		r.canBecomeAPhysicsObject = physics;
		r.weight = 20.0f;
	};
	row(PotInfo::FoodPot, PotType::Pot, 1);
	row(PotInfo::FoodPile, PotType::PileFood, 0);
	row(PotInfo::MagicFood, PotType::PileFood, 0);
	row(PotInfo::HandFood, PotType::PileFood, 1);
	auto& registry = test::creature_world::World::Registry();
	const auto pot = [&registry](PotInfo kind, bool onMap) {
		const auto entity = Thing(glm::vec3(10.0f, 0.0f, 10.0f));
		registry.Assign<Pot>(entity, Pot {.amount = 500, .maxAmount = 1000, .type = kind});
		if (onMap)
		{
			ecs::map_cells::InsertMapObject(entity);
		}
		return entity;
	};
	const auto creature = test::creature_world::World::MakeCreature();
	EXPECT_FALSE(_system.CanPickUp(creature, pot(PotInfo::FoodPot, true)));
	EXPECT_FALSE(_system.CanPickUp(creature, pot(PotInfo::FoodPile, true)));
	EXPECT_FALSE(_system.CanPickUp(creature, pot(PotInfo::MagicFood, true)));
	const auto handFood = pot(PotInfo::HandFood, true);
	EXPECT_TRUE(_system.CanPickUp(creature, handFood));
	ecs::object_flags::SetPickupable(handFood, false);
	EXPECT_FALSE(_system.CanPickUp(creature, handFood));
	EXPECT_TRUE(_system.CanPickUp(creature, pot(PotInfo::HandFood, false)));
}

TEST_F(CreatureObjectActionSystemTest, TheTurnPlaysTheActionAndTheFrameOnlyDraws)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto action = AtItsMoment(Kind::Keep, std::nullopt);
	action.eventDone = true;
	action.durationMs = 5000.0f;
	registry.AssignState<CreatureObjectAction>(creature, action);
	_animation->durations[creature_throw::k_Eat] = 5000.0f;
	const auto rate = creature_layers::PlaybackRate(registry.Get<Creature>(creature).size);

	_system.ProcessTurn();
	const auto& played = registry.Get<CreatureObjectAction>(creature);
	// the turn moves it on by the game's whole step for its size: 100 ms at its rate, cut to whole milliseconds
	EXPECT_EQ(played.timeMs,
	          static_cast<float>(creature_turn_pose::Step(100, registry.Get<Creature>(creature).size, false, false)));
	EXPECT_EQ(played.status, Status::Running);

	// a frame half way through the turn draws the animation half a turn on, and moves nothing
	const auto before = played;
	_system.UpdateDraw(0.5f);
	const auto& after = registry.Get<CreatureObjectAction>(creature);
	EXPECT_FLOAT_EQ(after.timeMs, before.timeMs);
	EXPECT_EQ(after.status, before.status);
	EXPECT_EQ(after.eventDone, before.eventDone);
	const auto& slots = registry.Get<CreatureAnimation>(creature).slots;
	ASSERT_EQ(slots.size(), 1u);
	EXPECT_FLOAT_EQ(slots.front().timeMs, before.timeMs + (0.5f * 100.0f * rate));
}

TEST_F(CreatureObjectActionSystemTest, TheAnimationsAtAShareOfTheTurnAreWhatTheFrameDrawsThen)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto action = AtItsMoment(Kind::Keep, std::nullopt);
	action.eventDone = true;
	action.durationMs = 5000.0f;
	action.mirrored = true;
	registry.AssignState<CreatureObjectAction>(creature, action);
	_animation->durations[creature_throw::k_Eat] = 5000.0f;
	_system.ProcessTurn();
	const auto& lookup = std::as_const(registry);
	const auto& animation = lookup.Get<const CreatureAnimation>(creature);
	const auto size = ecs::creature_pose::DrawnSize(lookup, creature);
	const auto rate = creature_layers::PlaybackRate(size);

	for (const auto share : {0.5f, 1.0f})
	{
		_system.UpdateDraw(share);
		// the frame's slots, the query's and the pure part's are one, and the body's own action is left alone
		CreatureAnimationInputs inputs {.body = {.timeMs = 7.0f}, .slots = {}};
		_system.AnimationAt(creature, share, inputs);
		const auto& playing = lookup.Get<const CreatureObjectAction>(creature);
		const auto pure = CreatureObjectActionSystem::SlotsAt(playing, size, {5000.0f, 0.0f, 0.0f, 0.0f}, share);
		ASSERT_EQ(animation.slots.size(), 1u);
		ASSERT_EQ(inputs.slots.size(), 1u);
		ASSERT_EQ(pure.size(), 1u);
		EXPECT_EQ(animation.slots.front().timeMs, playing.timeMs + (share * 100.0f * rate));
		EXPECT_EQ(inputs.slots.front().timeMs, animation.slots.front().timeMs);
		EXPECT_EQ(pure.front().timeMs, animation.slots.front().timeMs);
		EXPECT_EQ(inputs.slots.front().animation, creature_throw::k_Eat);
		EXPECT_EQ(inputs.slots.front().weight, 1.0f);
		EXPECT_TRUE(inputs.slots.front().mirrored);
		EXPECT_EQ(inputs.body.timeMs, 7.0f);
	}
	// past the turn's end it is drawn at the end
	CreatureAnimationInputs past;
	_system.AnimationAt(creature, 1.5f, past);
	ASSERT_EQ(past.slots.size(), 1u);
	EXPECT_EQ(past.slots.front().timeMs, animation.slots.front().timeMs);
	// an action not playing its animations is not drawn, and gets nothing
	auto approaching = lookup.Get<const CreatureObjectAction>(creature);
	approaching.phase = Phase::Approach;
	EXPECT_FALSE(CreatureObjectActionSystem::IsDrawn(approaching));
	registry.Get<CreatureObjectAction>(creature).phase = Phase::Approach;
	CreatureAnimationInputs none;
	_system.AnimationAt(creature, 1.0f, none);
	EXPECT_TRUE(none.slots.empty());
}

TEST_F(CreatureObjectActionSystemTest, InItsPenTheActionPlaysAtThePenSizesRate)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Creature>(creature).size = 2.0f;
	registry.Get<CreatureDrawPose>(creature).size = 0.22f;
	auto action = AtItsMoment(Kind::Keep, std::nullopt);
	action.eventDone = true;
	action.durationMs = 5000.0f;
	registry.AssignState<CreatureObjectAction>(creature, action);
	_animation->durations[creature_throw::k_Eat] = 5000.0f;
	// 1.6 - 0.425 x 0.22, twice its own size's 0.75
	const auto rate = creature_layers::PlaybackRate(0.22f);
	EXPECT_NEAR(rate, 1.5065f, 1e-6f);

	_system.ProcessTurn();
	const auto timeMs = registry.Get<CreatureObjectAction>(creature).timeMs;
	// 100 ms at the pen size's rate, cut to whole milliseconds: 150.65 is 150
	EXPECT_EQ(timeMs, static_cast<float>(creature_turn_pose::Step(100, 0.22f, false, false)));
	EXPECT_EQ(timeMs, 150.0f);

	_system.UpdateDraw(0.5f);
	const auto& slots = registry.Get<CreatureAnimation>(creature).slots;
	ASSERT_EQ(slots.size(), 1u);
	EXPECT_FLOAT_EQ(slots.front().timeMs, timeMs + (0.5f * 100.0f * rate));
}

TEST_F(CreatureObjectActionSystemTest, AVillagerEatenDiesAsAnyDeathGoes)
{
	const test::RestoreService<Locator::gameEndSystem> keepEnd;
	auto& end = static_cast<test::CountingGameEnd&>(Locator::gameEndSystem::emplace<test::CountingGameEnd>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto home = Thing(glm::vec3(0.0f));
	auto& abode = registry.Assign<Abode>(home);
	const auto villager = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	auto& lives = registry.Assign<Villager>(villager);
	lives.abode = home;
	lives.town = entt::null;
	lives.life = 1.0f;
	abode.inhabitants.push_back(villager);
	Hold(creature, villager);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Eat, villager));

	// at the moment it eats, the hand lets go of it: neither held nor drawn, and not used up yet
	_system.ProcessTurn();
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureHeldObject>(creature));
	EXPECT_TRUE(ecs::IsAvailable(villager));
	EXPECT_TRUE(std::as_const(registry).AllOf<NotDrawn>(villager));

	// once the eating is over, it dies as any death goes
	for (int turn = 0; turn < 50 && registry.Get<CreatureObjectAction>(creature).status != Status::Done; ++turn)
	{
		_system.ProcessTurn();
	}
	ASSERT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Done);
	EXPECT_FALSE(ecs::IsAvailable(villager));
	const auto& inhabitants = registry.Get<Abode>(home).inhabitants;
	EXPECT_EQ(std::ranges::find(inhabitants, villager), inhabitants.end());
	// and the creature's player counts one villager killed by its creature, for its winning condition
	using Count = test::CountingGameEnd::Count;
	EXPECT_EQ(end.counts, (std::vector {Count {.player = registry.Get<const Creature>(creature).owner,
	                                           .type = ecs::win_conditions::Type::CreatureKillVillagers,
	                                           .amount = 1}}));
}

TEST_F(CreatureObjectActionSystemTest, AStandingTreeKnockedDownStaysStanding)
{
	// The knock-down strikes homes; a tree is kicked over, never knocked down, and no creature fells one as a forester
	// does
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto tree = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Tree>(tree);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Destroy, tree));

	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
	const auto& lookup = std::as_const(registry);
	EXPECT_TRUE(ecs::IsAvailable(tree));
	EXPECT_TRUE(lookup.AllOf<Tree>(tree));
	EXPECT_FALSE((lookup.AnyOf<DeadTree, FelledTree>(tree)));
}

TEST_F(CreatureObjectActionSystemTest, AMobileObjectKnockedDownIsLeftAsItIs)
{
	// The knock-down's blow does nothing to a mobile object, and its end does something only to a living thing
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto ball = Rock(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Destroy, ball));

	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
	EXPECT_TRUE(ecs::IsAvailable(ball));
	for (int turn = 0; turn < 50 && registry.Get<CreatureObjectAction>(creature).status != Status::Done; ++turn)
	{
		_system.ProcessTurn();
	}
	EXPECT_TRUE(ecs::IsAvailable(ball));
	EXPECT_EQ(registry.Get<Transform>(ball).position, glm::vec3(100.0f, 0.0f, 110.0f));
}

TEST_F(CreatureObjectActionSystemTest, AStaticThatIsNotARockKnockedDownIsLeftAsItIs)
{
	// The knock-down's blow breaks only what answers it is a rock; a fence takes nothing
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto fence = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<MobileStatic>(fence, MobileStaticInfo::CeltFenceShort);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Destroy, fence));

	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
	EXPECT_TRUE(ecs::IsAvailable(fence));
	EXPECT_EQ(registry.Get<Transform>(fence).position, glm::vec3(100.0f, 0.0f, 110.0f));
}

TEST_F(CreatureObjectActionSystemTest, AStompThatLeavesAThingWithNoLifeAsTheLastStepAchievesThePlansAim)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& mind = registry.Get<CreatureMindState>(creature);
	mind.desires = creature_desires::Desires {};
	mind.idle.agenda.resize(2);
	const auto stomped = [&](size_t step, float life) {
		mind.desires->achieved = false;
		mind.idle.step = step;
		// a mobile object, so that it is filed in the map as the kill needs: a bare thing never is
		const auto thing = Rock(glm::vec3(100.0f, 0.0f, 110.0f));
		registry.Assign<Life>(thing, Life {.value = life});
		ecs::map_cells::InsertMapObject(thing);
		EXPECT_TRUE(ecs::map_cells::IsObjectInMap(thing));
		auto action = AtItsMoment(Kind::Destroy, thing);
		action.status = Status::Contact;
		registry.AssignOrReplaceState<CreatureObjectAction>(creature, action);
		_system.ProcessTurn();
		return mind.desires->achieved;
	};
	// The agenda's last step, the thing left with no life
	EXPECT_TRUE(stomped(1, 0.0f));
	// Not the last step, or the thing still living, it has not
	EXPECT_FALSE(stomped(0, 0.0f));
	EXPECT_FALSE(stomped(1, 0.5f));
}

TEST_F(CreatureObjectActionSystemTest, TheKnockDownsBlowOnAVillagerOrAnAnimalTakesNothingFromIt)
{
	// The blow breaks only rocks and strikes only homes: a villager or an animal it lands on keeps its life and its place
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const glm::vec3 villagerAt(100.0f, 0.0f, 110.0f);
	const glm::vec3 animalAt(110.0f, 0.0f, 100.0f);
	const auto villager = Thing(villagerAt);
	auto& lives = registry.Assign<Villager>(villager);
	lives.town = entt::null;
	lives.life = 1.0f;
	const auto animal = Thing(animalAt);
	registry.Assign<Animal>(animal);
	for (const auto target : {villager, animal})
	{
		registry.AssignOrReplaceState<CreatureObjectAction>(creature, AtItsMoment(Kind::Destroy, target));
		_system.ProcessTurn();
		EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
		EXPECT_TRUE(ecs::IsAvailable(target));
		EXPECT_EQ(registry.Get<Transform>(target).position, target == villager ? villagerAt : animalAt);
	}
	EXPECT_EQ(registry.Get<Villager>(villager).life, 1.0f);
}

TEST_F(CreatureObjectActionSystemTest, AKickedHomeTakesTwoBlowsOfTheFootWhenItIsBuiltAndNotBurning)
{
	const test::RestoreService<Locator::buildingDamageSystem> restoreDamage;
	auto& buildings = static_cast<KickedBuildings&>(Locator::buildingDamageSystem::emplace<KickedBuildings>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto home = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Abode>(home);
	// the right foot grasps where the creature stands: the blows strike there, on the flat land
	_animation->grasp = glm::vec3(0.0f);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, home));
	_system.ProcessTurn();
	ASSERT_EQ(buildings.strikes.size(), 1u);
	const auto& strike = buildings.strikes.front();
	EXPECT_EQ(strike.building, home);
	EXPECT_EQ(strike.hitter, creature);
	const auto owner = registry.Get<Creature>(creature).owner;
	EXPECT_EQ(strike.player, owner != PlayerNames::NEUTRAL ? std::optional(owner) : std::nullopt);
	ASSERT_EQ(strike.blows.size(), 2u);
	// a kick marks the home smashed by the creature
	EXPECT_TRUE(strike.byCreature);
	const auto& at = registry.Get<Transform>(creature).position;
	for (const auto& blow : strike.blows)
	{
		EXPECT_LT(glm::distance(glm::vec2(blow.point.x, blow.point.z), glm::vec2(at.x, at.z)), 1e-3f);
		EXPECT_NEAR(glm::length(blow.velocity), creature_object_actions::k_HomeKickBlowSpeed, 1e-4f);
	}
	// the second blow along the land
	EXPECT_EQ(strike.blows.back().velocity.y, 0.0f);
	// the home still stands
	EXPECT_TRUE(ecs::IsAvailable(home));

	// a home not built yet takes no kick
	registry.Get<Abode>(home).percentBuilt = 0.5f;
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, home));
	_system.ProcessTurn();
	EXPECT_EQ(buildings.strikes.size(), 1u);
}

// A field is one of its town's buildings: the kick asks it the test of a home, built and not on fire, and breaks pieces
// off it with the two blows of the foot, as the original's
TEST_F(CreatureObjectActionSystemTest, AFieldIsKickedAsAHome)
{
	const test::RestoreService<Locator::buildingDamageSystem> restoreDamage;
	auto& buildings = static_cast<KickedBuildings&>(Locator::buildingDamageSystem::emplace<KickedBuildings>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto field = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Abode>(field);
	registry.Assign<Field>(field, -1);
	EXPECT_TRUE(_system.CanKick(creature, field));
	_animation->grasp = glm::vec3(0.0f);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, field));
	_system.ProcessTurn();
	ASSERT_EQ(buildings.strikes.size(), 1u);
	EXPECT_EQ(buildings.strikes.front().building, field);
	EXPECT_EQ(buildings.strikes.front().blows.size(), 2u);
	// a field being built is not kicked
	registry.Get<Abode>(field).buildFlags |= Abode::k_UnderConstruction;
	EXPECT_FALSE(_system.CanKick(creature, field));
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, field));
	_system.ProcessTurn();
	EXPECT_EQ(buildings.strikes.size(), 1u);
}

// The knock-down strikes a home with one blow straight down where it stands, as wide as the kick's reach for the
// creature's size; unlike the kick, a home not yet built is struck too
TEST_F(CreatureObjectActionSystemTest, AKnockedDownHomeTakesOneBlowStraightDownWhereItStands)
{
	const test::RestoreService<Locator::buildingDamageSystem> restoreDamage;
	auto& buildings = static_cast<KickedBuildings&>(Locator::buildingDamageSystem::emplace<KickedBuildings>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto home = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Abode>(home);
	registry.Get<Abode>(home).percentBuilt = 0.5f;
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Destroy, home));
	_system.ProcessTurn();
	ASSERT_EQ(buildings.strikes.size(), 1u);
	const auto& strike = buildings.strikes.front();
	EXPECT_EQ(strike.building, home);
	EXPECT_EQ(strike.hitter, creature);
	const auto owner = registry.Get<Creature>(creature).owner;
	EXPECT_EQ(strike.player, owner != PlayerNames::NEUTRAL ? std::optional(owner) : std::nullopt);
	const float size = creature_morph::ClampScale(ecs::creature_pose::DrawnSize(registry, creature));
	EXPECT_FLOAT_EQ(strike.radius, size * creature_object_actions::k_HomeKickReachPerSize);
	ASSERT_EQ(strike.blows.size(), 1u);
	EXPECT_EQ(strike.blows.front().point, glm::vec3(100.0f, 0.0f, 110.0f));
	EXPECT_EQ(strike.blows.front().velocity, glm::vec3(0.0f, -1.0f, 0.0f));
	// the knock-down does not mark it smashed by the creature, as the original's sets the mark only for a kick
	EXPECT_FALSE(strike.byCreature);
	EXPECT_TRUE(ecs::IsAvailable(home));
}

TEST_F(CreatureObjectActionSystemTest, WhatACreatureMayKick)
{
	auto& registry = test::creature_world::World::Registry();
	const auto creature = test::creature_world::World::MakeCreature();
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(10.0f, 0.0f, 10.0f));
	// a light thing that can fly is kicked; one grown a hundred times as big weighs more than twice the creature
	const auto rock = Rock(glm::vec3(0.0f));
	EXPECT_TRUE(_system.CanKick(creature, rock));
	const auto boulder = Rock(glm::vec3(0.0f));
	registry.Get<Transform>(boulder).scale = glm::vec3(100.0f);
	EXPECT_FALSE(_system.CanKick(creature, boulder));
	// another creature always is
	EXPECT_TRUE(_system.CanKick(creature, other));
	// a built home is, one not yet built is not
	const auto home = Thing(glm::vec3(0.0f));
	registry.Assign<Abode>(home);
	EXPECT_TRUE(_system.CanKick(creature, home));
	registry.Get<Abode>(home).percentBuilt = 0.5f;
	EXPECT_FALSE(_system.CanKick(creature, home));
	// a thing marked immovable or indestructible, or held by the creature, is not
	const auto immovable = Rock(glm::vec3(0.0f));
	ecs::object_flags::SetMoveable(immovable, false);
	EXPECT_FALSE(_system.CanKick(creature, immovable));
	const auto indestructible = Rock(glm::vec3(0.0f));
	registry.Assign<Indestructible>(indestructible);
	EXPECT_FALSE(_system.CanKick(creature, indestructible));
	const auto held = Rock(glm::vec3(0.0f));
	Hold(creature, held);
	EXPECT_FALSE(_system.CanKick(creature, held));
	// only a creature kicks
	EXPECT_FALSE(_system.CanKick(rock, other));
}

TEST_F(CreatureObjectActionSystemTest, AKickedStandingTreeCreaksWhereTheFootMeetsIt)
{
	const test::RestoreService<Locator::soundTagSystem> restoreTags;
	auto& tags = static_cast<PointSounds&>(Locator::soundTagSystem::emplace<PointSounds>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto tree = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Tree>(tree);
	// the right foot grasps where the creature stands in the kicking animation
	_animation->grasp = glm::vec3(0.0f);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, tree));
	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
	ASSERT_EQ(tags.made.size(), 1u);
	const auto& creak = tags.made.front();
	EXPECT_LT(glm::distance(creak.point, registry.Get<Transform>(creature).position), 1e-3f);
	// one of the three creaks of the second set, played once, in 3D, at once
	EXPECT_GE(creak.sample, 136);
	EXPECT_LT(creak.sample, 139);
	EXPECT_EQ(creak.mode, 3);
	EXPECT_EQ(creak.loops, 0);
	EXPECT_FALSE(creak.extra3DFlag);
	EXPECT_TRUE(creak.is3D);
	EXPECT_EQ(creak.bank, audio::SfxBank::InGame);
	EXPECT_EQ(creak.delay, 0);
	// the point is the right foot's in the kicking animation at the moment the hand takes from the player's hand
	ASSERT_EQ(_animation->graspsAsked.size(), 1u);
	EXPECT_EQ(_animation->graspsAsked.front().animation, creature_object_actions::k_KickAnimation);
	EXPECT_EQ(_animation->graspsAsked.front().timeMs, 310.0f);
	EXPECT_EQ(_animation->graspsAsked.front().bone, 5u);

	// a tree already flying makes no creak
	const auto flying = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Tree>(flying);
	registry.AssignState<InPhysics>(flying);
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, flying));
	_system.ProcessTurn();
	EXPECT_EQ(tags.made.size(), 1u);
}

TEST_F(CreatureObjectActionSystemTest, TheFootMeetsWhatItKicksWithTheBodyLeanedOntoTheSlope)
{
	const test::RestoreService<Locator::soundTagSystem> restoreTags;
	const test::RestoreService<Locator::terrainSystem> restoreTerrain;
	auto& tags = static_cast<PointSounds&>(Locator::soundTagSystem::emplace<PointSounds>());
	// land rising along x and falling along z, a body of some radius on it
	const auto ground = [](glm::vec2 xz) { return (0.1f * xz.x) - (0.05f * xz.y); };
	Locator::terrainSystem::emplace<test::HeightFieldIsland>(ground);
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.AssignOrReplaceState<CreatureBodyMetrics>(creature, CreatureBodyMetrics {.restHeight = 60.0f, .reach = 8.0f});
	const auto tree = Thing(glm::vec3(100.0f, 0.0f, 110.0f));
	registry.Assign<Tree>(tree);
	// the right foot grasps out to the side and ahead of the body in the kicking animation
	const glm::vec3 grasp {4.0f, 1.0f, -3.0f};
	_animation->grasp = grasp;
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Kick, tree));
	_system.ProcessTurn();
	ASSERT_EQ(tags.made.size(), 1u);

	// where the turn's pose places the body: sheared onto the land by the rise across its radius on the ground
	const auto& lookup = std::as_const(registry);
	const auto& transform = lookup.Get<Transform>(creature);
	const auto radius = creature_morph::Radius(ecs::creature_pose::DrawnSize(lookup, creature), 60.0f, 8.0f);
	const auto lean = creature_lean::FromHeights(creature_lean::Sample(transform.position, radius, false, ground), radius);
	EXPECT_NE(lean.x, 0.0f);
	EXPECT_NE(lean.z, 0.0f);
	const auto leaned =
	    glm::vec3(creature_lean::Model(transform.position, transform.rotation, transform.scale, lean) * glm::vec4(grasp, 1.0f));
	EXPECT_EQ(tags.made.front().point, leaned);
	// not where an upright body would put it
	const auto upright =
	    glm::vec3(affine::Model(transform.position, transform.rotation, transform.scale) * glm::vec4(grasp, 1.0f));
	EXPECT_GT(std::abs(leaned.y - upright.y), 0.1f);
}

TEST_F(CreatureObjectActionSystemTest, AStandingTreePulledUpCreaksAtTheCreature)
{
	const test::RestoreService<Locator::soundTagSystem> restoreTags;
	auto& tags = static_cast<PointSounds&>(Locator::soundTagSystem::emplace<PointSounds>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto tree = Thing(glm::vec3(110.0f, 0.0f, 100.0f));
	registry.Assign<Tree>(tree);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::PickUp, tree));
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(tree));
	ASSERT_EQ(tags.made.size(), 1u);
	const auto& creak = tags.made.front();
	// at the creature, one of the three tree-break sounds of the second set, played once, in 3D, at once
	EXPECT_LT(glm::distance(creak.point, registry.Get<Transform>(creature).position), 1e-3f);
	EXPECT_GE(creak.sample, 136);
	EXPECT_LT(creak.sample, 139);
	EXPECT_EQ(creak.mode, 3);
	EXPECT_EQ(creak.loops, 0);
	EXPECT_FALSE(creak.extra3DFlag);
	EXPECT_TRUE(creak.is3D);
	EXPECT_EQ(creak.bank, audio::SfxBank::InGame);
	EXPECT_EQ(creak.delay, 0);
}

TEST_F(CreatureObjectActionSystemTest, WhatIsEatenIsJudgedOnceTheEatingIsOver)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	auto& minds = static_cast<fakes::FakeMind&>(Locator::creatureMindSystem::emplace<fakes::FakeMind>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	// a lump of poo, worth no food: it is eaten all the same, and found not to be food
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	// its row of the tables says what type of object it is, as the game's data does
	_world.Info().mobileObject.at(static_cast<size_t>(MobileObjectInfo::LumpOfPoo)).type = ObjectType::MobileObject;
	Hold(creature, poo);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Eat, poo));
	_system.ProcessTurn();
	EXPECT_TRUE(minds.meals.empty());
	for (int turn = 0; turn < 50 && registry.Get<CreatureObjectAction>(creature).status != Status::Done; ++turn)
	{
		_system.ProcessTurn();
	}
	ASSERT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Done);
	EXPECT_FALSE(ecs::IsAvailable(poo));
	ASSERT_EQ(minds.meals.size(), 1u);
	const auto& [who, type, value, end] = minds.meals.front();
	EXPECT_EQ(who, creature);
	EXPECT_EQ(type, static_cast<uint32_t>(ObjectType::MobileObject));
	EXPECT_EQ(value, 0.0f);
	EXPECT_EQ(end, creature_eating::MealEnd::NotFood);
	// told once only
	_system.ProcessTurn();
	EXPECT_EQ(minds.meals.size(), 1u);
}

TEST_F(CreatureObjectActionSystemTest, AMealMarkedIndestructibleIsSpatOutWholeAndLetGoOf)
{
	// A thing marked indestructible is not eaten: the mind hears it was refused, and the thing is let go of where it
	// is, drawn again and on the land (docs/wiki/creature/plans-and-needs.md)
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	auto& minds = static_cast<fakes::FakeMind&>(Locator::creatureMindSystem::emplace<fakes::FakeMind>());
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	registry.Assign<Indestructible>(poo);
	_world.Info().mobileObject.at(static_cast<size_t>(MobileObjectInfo::LumpOfPoo)).type = ObjectType::MobileObject;
	Hold(creature, poo);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::Eat, poo));
	_world.teleported.clear();
	for (int turn = 0; turn < 50 && registry.Get<CreatureObjectAction>(creature).status != Status::Done; ++turn)
	{
		_system.ProcessTurn();
	}
	ASSERT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Done);
	_system.ProcessTurn();
	EXPECT_TRUE(ecs::IsAvailable(poo));
	EXPECT_FALSE(std::as_const(registry).AllOf<NotDrawn>(poo));
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	ASSERT_EQ(minds.meals.size(), 1u);
	EXPECT_EQ(std::get<3>(minds.meals.front()), creature_eating::MealEnd::Refused);
	ASSERT_FALSE(_world.teleported.empty());
	EXPECT_EQ(_world.teleported.back(), poo);
}

TEST_F(CreatureObjectActionSystemTest, WhatHasNoFoodValueIsEatenAllTheSame)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	Hold(creature, poo);
	EXPECT_TRUE(_system.EatHeld(creature));
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Running);
}

// Food out of the sea: a handful of wheat made where the creature stands, a thousand for each unit of its drawn size,
// half as big again as that size, kept as what it made last; its pick-up is asked for on its own, as the game's next
// step; nothing else loses anything (docs/wiki/creature/plans-and-needs.md)
TEST_F(CreatureObjectActionSystemTest, FoodBroughtOutOfTheSeaIsAHandfulOfWheatAtItsFeet)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	ASSERT_TRUE(_system.MakeFishFromSea(creature));
	const auto& lookup = std::as_const(registry);
	const float drawnSize = creature_morph::ClampScale(ecs::creature_pose::DrawnSize(lookup, creature));
	EXPECT_EQ(registry.TryGet<CreatureObjectAction>(creature), nullptr);
	const auto* made = registry.TryGet<CreatureMadeObject>(creature);
	ASSERT_NE(made, nullptr);
	const auto food = made->made;
	const auto* pot = registry.TryGet<Pot>(food);
	ASSERT_NE(pot, nullptr);
	EXPECT_EQ(pot->type, PotInfo::WheatInHand);
	EXPECT_EQ(static_cast<uint32_t>(pot->amount), static_cast<uint32_t>(map_coords::FtoL(1000.0f * drawnSize)));
	EXPECT_EQ(registry.Get<Transform>(food).scale, glm::vec3(drawnSize * 1.5f));
	EXPECT_EQ(glm::xz(registry.Get<Transform>(food).position), glm::xz(registry.Get<Transform>(creature).position));
	// the pick-up asked for next takes the food it made, and it is no longer kept
	static_cast<void>(_system.PickUpMade(creature));
	const auto* picking = registry.TryGet<CreatureObjectAction>(creature);
	ASSERT_NE(picking, nullptr);
	EXPECT_EQ(picking->target, std::optional(food));
	EXPECT_EQ(registry.TryGet<CreatureMadeObject>(creature), nullptr);
}

// As the original's handful out of the sea (made at the creature's own place and height): wading in a sea whose bed is far
// below, the handful is at its feet, not on the sea bed, so the pick-up sees it and does not walk after it for good
TEST_F(CreatureObjectActionSystemTest, FoodBroughtOutOfADeepSeaIsAtItsFeetNotOnTheSeaBed)
{
	const test::RestoreService<Locator::terrainSystem> restoreTerrain;
	Locator::terrainSystem::emplace<test::HeightFieldIsland>([](glm::vec2 /*xz*/) { return -40.0f; });
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	ASSERT_TRUE(_system.MakeFishFromSea(creature));
	const auto* made = registry.TryGet<CreatureMadeObject>(creature);
	ASSERT_NE(made, nullptr);
	const auto& foodAt = registry.Get<Transform>(made->made).position;
	const auto& creatureAt = registry.Get<Transform>(creature).position;
	EXPECT_EQ(foodAt, creatureAt);
	// within the distance it sees a thing at
	EXPECT_TRUE(creature_mind::CanSee(glm::distance(foodAt, creatureAt), 0.0f));
}

TEST_F(CreatureObjectActionSystemTest, APortionIsMadeFromAPileAndThePileLosesItAsTheHandTakesHold)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto pile = Thing(glm::vec3(130.0f, 0.0f, 100.0f));
	registry.Assign<Pot>(pile, Pot {.amount = 2500, .maxAmount = 10000, .type = PotInfo::MagicFood});
	static_cast<void>(_system.PickUpPortion(creature, pile, PotInfo::WheatInHand));

	// a pot of wheat as big as the creature's drawn size eats, made towards the pile at its reach, drawn 3.75 times its
	// size; the pile keeps all it has until the hand takes hold
	const auto& lookup = std::as_const(registry);
	const float drawnSize = creature_morph::ClampScale(ecs::creature_pose::DrawnSize(lookup, creature));
	const auto* making = registry.TryGet<CreatureObjectAction>(creature);
	ASSERT_NE(making, nullptr);
	ASSERT_TRUE(making->target.has_value());
	const auto portion = *making->target;
	ASSERT_NE(portion, pile);
	const auto* pot = registry.TryGet<Pot>(portion);
	ASSERT_NE(pot, nullptr);
	EXPECT_EQ(pot->type, PotInfo::WheatInHand);
	const auto amount = creature_eating::PortionAmount(drawnSize, 2500);
	EXPECT_EQ(static_cast<uint32_t>(pot->amount), amount);
	EXPECT_EQ(registry.Get<Transform>(portion).scale, glm::vec3(creature_eating::PortionScale(drawnSize)));
	const auto at = creature_eating::PortionPoint({100.0f, 100.0f}, {130.0f, 100.0f},
	                                              CreatureObjectActionSystem::PickUpReach(creature).value_or(0.0f));
	EXPECT_EQ(glm::xz(registry.Get<Transform>(portion).position), at);
	EXPECT_EQ(registry.Get<Pot>(pile).amount, 2500u);

	// at the moment the hand takes hold of the portion, the pile loses what the portion holds
	auto moment = AtItsMoment(Kind::PickUp, portion);
	moment.source = pile;
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, moment);
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(portion));
	EXPECT_EQ(static_cast<uint32_t>(registry.Get<Pot>(pile).amount), 2500u - amount);
}

// Taking hold of an animal turns its blob shadow off; put down it is on again, as the original
TEST_F(CreatureObjectActionSystemTest, AnAnimalItHoldsHasNoBlobShadowUntilLetGo)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto sheep = Thing(glm::vec3(110.0f, 0.0f, 100.0f));
	registry.Assign<Animal>(sheep);
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, AtItsMoment(Kind::PickUp, sheep));
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(sheep));
	EXPECT_FALSE(registry.Get<Animal>(sheep).humanShadowed);
	_animation->durations[creature_throw::k_PutDown] = 2000.0f;
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PutDown(creature));
	for (int turn = 0; turn < 100 && _system.GetHeld(creature).has_value(); ++turn)
	{
		_system.ProcessTurn();
	}
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	EXPECT_TRUE(registry.Get<Animal>(sheep).humanShadowed);
}

// A portion is the town's nearest to where it is made, however far, whoever owns it; with no town it has none
TEST_F(CreatureObjectActionSystemTest, APortionIsTheTownsNearestToIt)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto pile = Thing(glm::vec3(130.0f, 0.0f, 100.0f));
	registry.Assign<Pot>(pile, Pot {.amount = 2500, .maxAmount = 10000, .type = PotInfo::MagicFood});
	const auto portionOf = [&] {
		static_cast<void>(_system.PickUpPortion(creature, pile, PotInfo::WheatInHand));
		const auto* making = registry.TryGet<CreatureObjectAction>(creature);
		return making != nullptr && making->target.has_value() ? registry.Get<const Pot>(*making->target).town
		                                                       : entt::entity {entt::null};
	};
	EXPECT_EQ(portionOf(), entt::entity {entt::null});

	const auto town = [&registry](glm::vec3 position, PlayerNames owner) {
		const auto entity = registry.Create();
		registry.Assign<Transform>(entity, position, glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<ecs::components::Town>(entity, ecs::components::Town {.owner = owner});
		return entity;
	};
	static_cast<void>(town(glm::vec3(3000.0f, 0.0f, 3000.0f), PlayerNames::PLAYER_ONE));
	const auto nearest = town(glm::vec3(200.0f, 0.0f, 150.0f), PlayerNames::NEUTRAL);
	EXPECT_EQ(portionOf(), nearest);
}

TEST_F(CreatureObjectActionSystemTest, APortionOfFruitFromATreeHoldsNoFoodAndTheTreeLosesNothing)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto tree = Thing(glm::vec3(130.0f, 0.0f, 100.0f));
	registry.Assign<Tree>(tree);
	static_cast<void>(_system.PickUpPortion(creature, tree, PotInfo::TreeFruitInHand));

	// a tree holds no food, so the portion of its kind holds none
	const auto* making = registry.TryGet<CreatureObjectAction>(creature);
	ASSERT_NE(making, nullptr);
	ASSERT_TRUE(making->target.has_value());
	const auto portion = *making->target;
	ASSERT_NE(portion, tree);
	const auto* pot = registry.TryGet<Pot>(portion);
	ASSERT_NE(pot, nullptr);
	EXPECT_EQ(pot->type, PotInfo::TreeFruitInHand);
	EXPECT_EQ(pot->amount, 0u);

	// as the hand takes hold the tree, not a pot, is left as it was
	auto moment = AtItsMoment(Kind::PickUp, portion);
	moment.source = tree;
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, moment);
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(portion));
	EXPECT_TRUE(registry.Valid(tree));
	EXPECT_FALSE(registry.AllOf<Pot>(tree));
}

// A creature it takes hold of is left where it stands, with its own heading, until its turn's pose places it; the
// object actions neither move nor turn it, and it gets no drawing pose of the holder's
TEST_F(CreatureObjectActionSystemTest, ACreatureTakenIsLeftWhereItStandsWithItsOwnHeading)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto other =
	    test::creature_world::World::MakeCreature(glm::vec3(108.0f, 0.0f, 100.0f), PlayerNames::PLAYER_ONE, 1.0f);
	const auto before = registry.Get<Transform>(other);
	Hold(creature, other);
	auto& animation = registry.Get<CreatureAnimation>(creature);
	if (animation.boneMatrices.empty())
	{
		animation.boneMatrices.assign(1, glm::mat4(1.0f));
	}
	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<Transform>(other).position, before.position);
	EXPECT_EQ(registry.Get<Transform>(other).rotation, before.rotation);
	_system.UpdateHeldDraw();
	EXPECT_FALSE(std::as_const(registry).AllOf<PhysicsDrawPose>(other));
}

TEST_F(CreatureObjectActionSystemTest, TakenHoldOfAndLetGoOfThingsAreDrawnAtOnceWhereTheyAre)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::PickUp, rock));
	_world.teleported.clear();

	// at the moment the hand takes hold, the rock is drawn in the palm at once, in the animation as it plays; the rock
	// itself stays where it was taken until the creature's next turn
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(rock));
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).status, Status::Contact);
	ASSERT_EQ(_world.teleported.size(), 1u);
	EXPECT_EQ(_world.teleported.front(), rock);
	EXPECT_EQ(registry.Get<PhysicsDrawPose>(rock).position, glm::vec3(100.0f, 10.0f, 100.0f));
	EXPECT_EQ(registry.Get<Transform>(rock).position, glm::vec3(110.0f, 0.0f, 100.0f));
	EXPECT_FALSE(ecs::map_cells::IsObjectInMap(rock));

	// every frame it is drawn in the hand where the body is drawn: standing, where the turn put the body
	auto& animation = registry.Get<CreatureAnimation>(creature);
	if (animation.boneMatrices.empty())
	{
		animation.boneMatrices.assign(1, glm::mat4(1.0f));
	}
	const auto body = registry.Get<Transform>(creature);
	auto& locomotion = registry.Get<CreatureLocomotion>(creature);
	locomotion.started = true;
	locomotion.toPosition = body.position;
	auto& pose = registry.Get<CreatureDrawPose>(creature);
	pose = {.position = body.position, .rotation = body.rotation};
	const auto held = registry.Get<Transform>(rock);
	_system.UpdateHeldDraw();
	const auto standing = registry.Get<PhysicsDrawPose>(rock);
	// between turns, moved on with the body by as much as the body is; the rock's Transform stays where the turn put it
	const glm::vec3 step {-4.0f, 0.0f, 2.0f};
	pose.position = body.position + step;
	_system.UpdateHeldDraw();
	const auto& between = registry.Get<PhysicsDrawPose>(rock);
	for (glm::length_t axis = 0; axis < 3; ++axis)
	{
		EXPECT_NEAR(between.position[axis], standing.position[axis] + step[axis], 1e-4f);
	}
	EXPECT_EQ(between.rotation, standing.rotation);
	EXPECT_EQ(registry.Get<Transform>(rock).position, held.position);
	EXPECT_EQ(registry.Get<Transform>(rock).rotation, held.rotation);
	EXPECT_EQ(registry.Get<Transform>(creature).position, body.position);

	// let go of where it is
	_world.teleported.clear();
	CreatureObjectActionSystem::ReleaseHeld(rock, glm::vec3(120.0f, 0.0f, 90.0f), glm::vec3(0.0f), creature);
	ASSERT_EQ(_world.teleported.size(), 1u);
	EXPECT_EQ(_world.teleported.front(), rock);
	EXPECT_EQ(registry.Get<Transform>(rock).position, glm::vec3(120.0f, 0.0f, 90.0f));
	EXPECT_FALSE(std::as_const(registry).AllOf<HeldByCreature>(rock));
	// the creature that held it no longer does, so the next turn finds its hands empty of it
	registry.RemoveState<CreatureHeldObject>(creature);
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
}

TEST_F(CreatureObjectActionSystemTest, AVillagerTakenHoldOfIsHeldWithoutThePlayersHandsMarkAndKeepsItsYAngle)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto villager = Thing(glm::vec3(110.0f, 0.0f, 100.0f));
	auto& lives = registry.Assign<Villager>(villager);
	lives.town = entt::null;
	lives.life = 1.0f;
	// turned about the upright, so that the angle it keeps is not the one the hand gives it
	registry.Get<Transform>(villager).rotation =
	    glm::mat3(glm::vec3(0.6f, 0.0f, -0.8f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.8f, 0.0f, 0.6f));
	const auto before = ecs::villager_physics::ObjectYAngle(villager);
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::PickUp, villager));

	// at the moment the hand takes hold, the villager is held, with the y angle it had before; nothing of the player's
	// hand's take is done: not marked as picked up by it (so its landing makes no disciple), no partner let go, no call
	// to a mate
	_system.ProcessTurn();
	ASSERT_EQ(_system.GetHeld(creature), std::optional(villager));
	EXPECT_EQ(registry.Get<Villager>(villager).flags & Villager::k_FlagInHand, 0);
	const auto* kept = std::as_const(registry).TryGet<const ecs::villager_physics::HeldYAngle>(villager);
	ASSERT_NE(kept, nullptr);
	EXPECT_EQ(kept->value, before);
}

// A gentle lob plays its own animation and lets go as far through it as tossing away does through its own: the toss's
// 500 ms of 2000 is a quarter, so a quarter of the lob's 1000 ms; what it lobbed is let go of then
TEST_F(CreatureObjectActionSystemTest, AGentleLobLetsGoAsFarThroughAsATossDoes)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	Hold(creature, poo);
	_animation->durations[creature_throw::k_Discard] = 2000.0f;
	_animation->durations[creature_throw::k_GentleLob] = 1000.0f;
	ASSERT_TRUE(_system.Lob(creature));
	const auto& action = registry.Get<const CreatureObjectAction>(creature);
	EXPECT_EQ(action.animations.front(), creature_throw::k_GentleLob);
	EXPECT_FLOAT_EQ(action.eventMs, 250.0f);
	bool reached = false;
	for (int turn = 0; turn < 20 && !reached; ++turn)
	{
		_system.ProcessTurn();
		reached = registry.Get<const CreatureObjectAction>(creature).timeMs >= 250.0f;
	}
	EXPECT_TRUE(reached);
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
}

TEST_F(CreatureObjectActionSystemTest, ATossIsAsFastAsWhereTheRightHandGraspsInTheTossingAnimation)
{
	// The hand's speed is that of its grasp point (the middle of the ends of the bones under the right hand) in the
	// tossing animation, at the moment it lets go and a tenth of a second before
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	Hold(creature, poo);
	_animation->durations[creature_throw::k_Discard] = 2000.0f;
	ASSERT_TRUE(_system.Discard(creature));
	const float letGoMs = registry.Get<const CreatureObjectAction>(creature).eventMs;
	for (int turn = 0; turn < 40 && _system.GetHeld(creature).has_value(); ++turn)
	{
		_system.ProcessTurn();
	}
	ASSERT_FALSE(_system.GetHeld(creature).has_value());
	const auto asked = std::ranges::count_if(_animation->graspsAsked, [letGoMs](const fakes::FakeAnimation::GraspAsked& a) {
		return a.animation == creature_throw::k_Discard &&
		       (a.timeMs == letGoMs || a.timeMs == letGoMs - creature_throw::k_HandSpeedSpanMs);
	});
	EXPECT_EQ(asked, 2);
}

TEST_F(CreatureObjectActionSystemTest, WhatIsHeldIsLetGoOfOnlyOnceTheAnimationReachesTheSpeciesMoment)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	Hold(creature, poo);
	// the animations last longer than the species' moments (the rig's put-down at 800 ms, toss at 500, eating at 600)
	for (const auto animation : {creature_throw::k_Eat, creature_throw::k_PutDown, creature_throw::k_Discard})
	{
		_animation->durations[animation] = 2000.0f;
	}
	const auto& action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};

	// each action on what it holds takes its moment from the species' rig
	ASSERT_TRUE(_system.PutDown(creature));
	EXPECT_EQ(action().eventMs, 800.0f);
	// an animation shorter than its moment lets go by its end at the latest
	_system.Cancel(creature);
	_animation->durations[creature_throw::k_PutDown] = 700.0f;
	ASSERT_TRUE(_system.PutDown(creature));
	EXPECT_EQ(action().eventMs, 699.0f);
	_system.Cancel(creature);
	ASSERT_TRUE(_system.Discard(creature));
	EXPECT_EQ(action().eventMs, 500.0f);
	_system.Cancel(creature);
	ASSERT_TRUE(_system.EatHeld(creature));
	ASSERT_EQ(action().phase, Phase::Playing);
	EXPECT_EQ(action().eventMs, 600.0f);

	// the hand keeps hold every turn the animation is short of the moment, and lets go in the turn it reaches it
	bool reached = false;
	for (int turn = 0; turn < 20 && !reached; ++turn)
	{
		_system.ProcessTurn();
		reached = action().timeMs >= 600.0f;
		EXPECT_EQ(action().eventDone, reached) << "at " << action().timeMs << " ms";
		EXPECT_EQ(_system.GetHeld(creature).has_value(), !reached) << "at " << action().timeMs << " ms";
	}
	EXPECT_TRUE(reached);
}

// As the original's meal: told to eat a thing it does not hold, the creature takes in the held thing's food as the
// eating starts, then swallows the named thing where it is as it ends, and the held thing never comes back
TEST_F(CreatureObjectActionSystemTest, EatingANamedThingItDoesNotHoldSwallowsThatThingAndLosesTheHeldOne)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto held = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(held, MobileObjectInfo::LumpOfPoo);
	const auto named = Thing(glm::vec3(110.0f, 0.0f, 100.0f));
	registry.Assign<MobileObject>(named, MobileObjectInfo::LumpOfPoo);
	Hold(creature, held);
	_animation->durations[creature_throw::k_Eat] = 2000.0f;

	ASSERT_TRUE(_system.EatHeldAndSwallow(creature, named));
	const auto& action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};
	EXPECT_EQ(action().target, std::optional(held));
	EXPECT_EQ(action().swallowed, std::optional(named));
	for (int turn = 0; turn < 20 && !action().eventDone; ++turn)
	{
		_system.ProcessTurn();
	}
	ASSERT_TRUE(action().eventDone);
	// the held thing is out of the hand and out of sight, and the meal the end uses up is the named thing
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	EXPECT_TRUE(std::as_const(registry).AllOf<NotDrawn>(held));
	EXPECT_FALSE(std::as_const(registry).AllOf<HeldByCreature>(held));
	EXPECT_EQ(action().meal, std::optional(named));

	// Holding the named thing itself, it is the usual eat
	const auto other = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(other, MobileObjectInfo::LumpOfPoo);
	_system.Cancel(creature);
	Hold(creature, other);
	ASSERT_TRUE(_system.EatHeldAndSwallow(creature, other));
	EXPECT_FALSE(action().swallowed.has_value());
}

TEST(CreatureObjectActions, ANamedThingIsSwallowedOnlyWhenTheHandHoldsAnotherAndTheNamedOneIsThere)
{
	using creature_object_actions::SwallowsNamedThing;
	EXPECT_TRUE(SwallowsNamedThing(true, false, true));
	EXPECT_FALSE(SwallowsNamedThing(false, false, true));
	EXPECT_FALSE(SwallowsNamedThing(true, true, true));
	EXPECT_FALSE(SwallowsNamedThing(true, false, false));
}

TEST_F(CreatureObjectActionSystemTest, AThrowIsTimedAsItStartsByTheDistanceAlongTheGround)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);

	// 30 along the ground and 40 up: the time is the one for the 30, not for the 50 between them
	const glm::vec3 target {130.0f, 40.0f, 100.0f};
	ASSERT_TRUE(_system.Throw(creature, target));
	const auto& action = registry.Get<CreatureObjectAction>(creature);
	EXPECT_EQ(action.phase, Phase::Approach);
	EXPECT_EQ(action.point, target);
	EXPECT_EQ(action.flightSeconds, creature_throw::ThrowFlightTime(30.0f));
	EXPECT_FALSE(action.givenFlightSeconds.has_value());

	// Given a time, it takes that one
	ASSERT_TRUE(_system.ThrowTaking(creature, target, 2.5f));
	EXPECT_EQ(registry.Get<CreatureObjectAction>(creature).flightSeconds, 2.5f);
}

// In its temple's pen a creature is drawn small, and how near it may throw goes by the height of that size: a target 5
// along the ground is too near for its own size, at 15 high, but not for the pen's
TEST_F(CreatureObjectActionSystemTest, InItsPenItMayThrowAsNearAsThePenSizesHeightAllows)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Creature>(creature).size = 1.0f;
	auto& pose = registry.Get<CreatureDrawPose>(creature);
	pose.size = 0.22f;
	pose.given = 0.22f;
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	ASSERT_TRUE(_system.Throw(creature, glm::vec3(105.0f, 0.0f, 100.0f)));
	EXPECT_NE(registry.Get<CreatureObjectAction>(creature).status, Status::Failed);
}

TEST_F(CreatureObjectActionSystemTest, WhatIsHeldTakesTheCreaturesPlaceAsEachOfItsTurnsStartsAndKeepsItsOwnTurn)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	const auto turn = registry.Get<Transform>(rock).rotation;
	Hold(creature, rock);

	// as the creature's turn starts, the rock is at the creature's own place, its height too, turned as it was
	const glm::vec3 at {30.0f, 5.0f, 40.0f};
	registry.Get<Transform>(creature).position = at;
	_system.ProcessTurn();
	EXPECT_EQ(registry.Get<Transform>(rock).position, at);
	EXPECT_EQ(registry.Get<Transform>(rock).rotation, turn);
	EXPECT_FALSE(ecs::map_cells::IsObjectInMap(rock));

	// and so in the creature's own turn
	const glm::vec3 later {31.0f, 6.0f, 40.0f};
	registry.Get<Transform>(creature).position = later;
	_system.StartCreatureTurn(creature);
	EXPECT_EQ(registry.Get<Transform>(rock).position, later);
	EXPECT_EQ(registry.Get<Transform>(rock).rotation, turn);
}

TEST_F(CreatureObjectActionSystemTest, WhatItPutsDownTakesTheAnglesOfItsHandsBoneAsTheBodyWasPosedForTheLastTurn)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	auto& animation = registry.Get<CreatureAnimation>(creature);
	animation.boneMatrices.assign(2, glm::mat4(1.0f));
	// the hand's bone as the body was posed for the last turn, turned a quarter round its side row (a bone whose up row
	// stays upright gives the thing an upright forward row, whose angles come out not a number)
	const glm::mat3 quarter {glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(0.0f, -1.0f, 0.0f)};
	auto& pose = registry.AssignState<CreatureTurnPose>(creature);
	pose.current.assign(2, glm::mat4(quarter));
	pose.previous = pose.current;
	registry.AssignState<CreatureObjectAction>(creature, AtItsMoment(Kind::PutDown, std::nullopt));

	_system.ProcessTurn();
	ASSERT_FALSE(_system.GetHeld(creature).has_value());
	const bool canLean = ecs::placed_turn::CanLean(registry, rock);
	const auto kept = ecs::placed_turn::KeptAngles(creature_hold::AnglesAtRelease(quarter, false, 1.0f), canLean);
	ASSERT_FALSE(glm::any(glm::isnan(kept)));
	EXPECT_EQ(registry.Get<Transform>(rock).rotation, ecs::placed_turn::TurnOf(kept, canLean));
}

TEST_F(CreatureObjectActionSystemTest, AfterAWalkTheHandsActFromTheNextTurnAndStraightAfterTheirOwnTurn)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& transform = registry.Get<Transform>(creature);
	transform.rotation = glm::mat3(1.0f);
	const auto phase = [&registry, creature]() { return registry.Get<const CreatureObjectAction>(creature).phase; };

	// Asked while it walks, it points only from the turn after the walk ends. The hands set about it before the bodies
	// move (ProcessApproach), and the walk ends as they move
	_locomotion->moving = true;
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	_system.ProcessApproach();
	_system.ProcessTurn();
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	_locomotion->moving = false;
	_system.ProcessTurn();
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Playing);
	_system.ProcessTurn();

	// Standing, it points in the turn it is asked, before the bodies move
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Playing);
	_system.ProcessTurn();

	// Behind it, it turns to face the point first, and points in the turn that turn ends
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 150.0f)));
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Approach);
	_locomotion->moving = true;
	_system.ProcessTurn();
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	transform.rotation = glm::mat3(glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f));
	_locomotion->moving = false;
	_system.ProcessTurn();
	EXPECT_EQ(phase(), Phase::Playing);
}

// Standing nearer a thing than it can reach at most, it sets about the blow at once: it turns on the spot so that the
// middle of its reach faces the thing and the blow goes straight on from the turn, with no walk however far off the
// middle of its reach the thing is; the blow fails if the thing is out of reach once it has turned. Further off, it walks
// A pick-up reaches from where the right hand grasps, the mean of the ends under the hand bone, as the game's pick-up
// places are measured; a blow reaches from the foot itself (docs/wiki/creature/pose-and-animation.md)
TEST_F(CreatureObjectActionSystemTest, APickUpReachesFromWhereTheHandGraspsNotFromTheHandBone)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	// the hand bone 2 ahead in each reaching animation, its grasp 6 ahead
	for (const auto animation : creature_reach::k_PickUpAnimations)
	{
		_animation->bones[animation] = glm::vec3(0.0f, 0.0f, -2.0f);
		_animation->durations[animation] = 1000.0f;
	}
	_animation->grasp = glm::vec3(0.0f, 0.0f, -6.0f);
	_animation->posed = true;
	const float scale = ecs::creature_pose::DrawnScale(std::as_const(registry), creature).x;
	const creature_reach::Points grasped {glm::vec3(0.0f, 0.0f, -6.0f), glm::vec3(0.0f, 0.0f, -6.0f),
	                                      glm::vec3(0.0f, 0.0f, -6.0f), glm::vec3(0.0f, 0.0f, -6.0f)};
	const creature_reach::Points boned {glm::vec3(0.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, -2.0f),
	                                    glm::vec3(0.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, -2.0f)};
	ASSERT_NE(creature_reach::MaxReach3D(grasped, scale), creature_reach::MaxReach3D(boned, scale));
	EXPECT_EQ(CreatureObjectActionSystem::PickUpReach(creature), creature_reach::MaxReach3D(grasped, scale));
	// each of the four reaching animations is asked where the hand grasps
	ASSERT_EQ(_animation->graspsAsked.size(), creature_reach::k_PickUpAnimations.size());
	for (size_t i = 0; i < creature_reach::k_PickUpAnimations.size(); ++i)
	{
		EXPECT_EQ(_animation->graspsAsked.at(i).animation, creature_reach::k_PickUpAnimations.at(i));
	}
}

TEST_F(CreatureObjectActionSystemTest, NearerThanItReachesItTurnsAsItSetsAboutTheBlowAndWalksNowhere)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& transform = registry.Get<Transform>(creature);
	transform.rotation = glm::mat3(1.0f);
	transform.scale = glm::vec3(1.0f);
	// The foot's four corners, ahead along -z: the middle of the reach 3 ahead, and stretched it reaches 5.6 ahead
	_animation->bones = {
	    {creature_reach::k_DestroyAnimations.at(0), glm::vec3(-1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(1), glm::vec3(1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(2), glm::vec3(-1.0f, 0.0f, -4.0f)},
	    {creature_reach::k_DestroyAnimations.at(3), glm::vec3(1.0f, 0.0f, -4.0f)},
	};
	for (const auto animation : creature_reach::k_DestroyAnimations)
	{
		_animation->durations[animation] = 1000.0f;
	}
	const auto action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};
	const glm::mat3 facingBack {glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f)};

	// 5 behind it, out of the blend's reach but nearer than its furthest reach: it turns, and strikes once turned
	// the rocks are in the map, as a stomp needs
	const auto rockAt = [](glm::vec3 position) {
		const auto rock = Rock(position);
		ecs::map_cells::InsertMapObject(rock);
		return rock;
	};
	const auto behind = rockAt(glm::vec3(100.0f, 0.0f, 105.0f));
	ASSERT_TRUE(_system.Destroy(creature, behind));
	_system.ProcessApproach();
	EXPECT_EQ(action().phase, Phase::Approach);
	EXPECT_TRUE(action().turningToIt);
	EXPECT_FLOAT_EQ(action().maxReach, 5.6f);
	EXPECT_TRUE(_locomotion->moves.empty());
	_locomotion->moving = true;
	_system.ProcessTurn();
	_system.ProcessApproach();
	transform.rotation = facingBack;
	_locomotion->moving = false;
	_system.ProcessTurn();
	EXPECT_EQ(action().phase, Phase::Playing);
	EXPECT_NE(action().status, Status::Failed);
	EXPECT_TRUE(_locomotion->moves.empty());

	// Still out of the blend's reach once turned, the blow fails rather than walking
	_system.Cancel(creature);
	transform.rotation = glm::mat3(1.0f);
	ASSERT_TRUE(_system.Destroy(creature, rockAt(glm::vec3(100.0f, 0.0f, 105.0f))));
	_system.ProcessApproach();
	EXPECT_TRUE(action().turningToIt);
	_system.ProcessTurn();
	EXPECT_EQ(action().status, Status::Failed);
	EXPECT_TRUE(_locomotion->moves.empty());

	// Further off than it reaches, it walks to it
	_system.Cancel(creature);
	ASSERT_TRUE(_system.Destroy(creature, rockAt(glm::vec3(100.0f, 0.0f, 106.0f))));
	_system.ProcessApproach();
	EXPECT_FALSE(action().turningToIt);
	ASSERT_EQ(_locomotion->moves.size(), 1U);
	// to within its furthest reach, with no nearest distance
	EXPECT_FLOAT_EQ(_locomotion->moves.front().value, action().maxReach);
	EXPECT_EQ(_locomotion->moves.front().minimum, 0.0f);
}

// In reach, the blow plays the four striking animations together, in corner order, each weighted by where the thing lies
// between the corners
TEST_F(CreatureObjectActionSystemTest, InReachTheBlowPlaysTheFourStrikingAnimationsBlendedByWhereTheThingLies)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& transform = registry.Get<Transform>(creature);
	transform.rotation = glm::mat3(1.0f);
	transform.scale = glm::vec3(1.0f);
	// The foot's four corners, ahead along -z: the back ones 2 ahead, the front ones 4 ahead
	_animation->bones = {
	    {creature_reach::k_DestroyAnimations.at(0), glm::vec3(-1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(1), glm::vec3(1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(2), glm::vec3(-1.0f, 0.0f, -4.0f)},
	    {creature_reach::k_DestroyAnimations.at(3), glm::vec3(1.0f, 0.0f, -4.0f)},
	};
	for (const auto animation : creature_reach::k_DestroyAnimations)
	{
		_animation->durations[animation] = 1000.0f;
	}
	// A rock straight ahead, a quarter of the way from the back corners to the front ones
	const auto rock = Rock(glm::vec3(100.0f, 0.0f, 97.5f));
	ecs::map_cells::InsertMapObject(rock);
	ASSERT_TRUE(_system.Destroy(creature, rock));
	_system.ProcessApproach();
	const auto& action = registry.Get<const CreatureObjectAction>(creature);
	ASSERT_EQ(action.phase, Phase::Playing);
	EXPECT_FALSE(action.mirrored);
	ASSERT_EQ(action.animationCount, 4U);
	// The original's striking animations 116, 115, 114 and 113, in corner order
	EXPECT_EQ(action.animations, (std::array<size_t, 4> {116, 115, 114, 113}));
	// Halfway across, a quarter of the way to the front: each back animation 0.375, each front one 0.125
	EXPECT_FLOAT_EQ(action.weights.at(0), 0.375f);
	EXPECT_FLOAT_EQ(action.weights.at(1), 0.375f);
	EXPECT_FLOAT_EQ(action.weights.at(2), 0.125f);
	EXPECT_FLOAT_EQ(action.weights.at(3), 0.125f);
}

// Walking up to a thing to knock it down, each turn it aims its walk afresh at where the thing is, to within its furthest
// reach, until the thing is nearer than its average reach; it starts nothing while it walks
TEST_F(CreatureObjectActionSystemTest, WalkingUpToAThingItAimsItsWalkAtWhereTheThingIsUntilItIsNearerThanItsAverageReach)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& transform = registry.Get<Transform>(creature);
	transform.rotation = glm::mat3(1.0f);
	transform.scale = glm::vec3(1.0f);
	// The foot's corners 2 and 4 ahead: 3 ahead on average, and stretched it reaches 5.6 ahead
	_animation->bones = {
	    {creature_reach::k_DestroyAnimations.at(0), glm::vec3(-1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(1), glm::vec3(1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(2), glm::vec3(-1.0f, 0.0f, -4.0f)},
	    {creature_reach::k_DestroyAnimations.at(3), glm::vec3(1.0f, 0.0f, -4.0f)},
	};
	// 8 m ahead, within its sight
	const auto rock = Rock(glm::vec3(100.0f, 0.0f, 92.0f));
	// in the map, as a stomp needs
	ecs::map_cells::InsertMapObject(rock);
	_locomotion->moving = true;
	ASSERT_TRUE(_system.Destroy(creature, rock));
	_system.ProcessApproach();
	ASSERT_EQ(_locomotion->moves.size(), 1U);
	EXPECT_EQ(_locomotion->moves.back().point, glm::vec2(100.0f, 92.0f));
	EXPECT_EQ(_locomotion->moves.back().minimum, 0.0f);
	EXPECT_FLOAT_EQ(_locomotion->moves.back().value, 5.6f);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Approach);

	// Where it was aimed, or less than a tenth from it, the walk goes on as it was
	_system.ProcessApproach();
	registry.Get<Transform>(rock).position = glm::vec3(100.05f, 0.0f, 92.05f);
	_system.ProcessApproach();
	EXPECT_EQ(_locomotion->moves.size(), 1U);
	// The thing moved: the walk goes where it is now
	registry.Get<Transform>(rock).position = glm::vec3(102.0f, 0.0f, 93.0f);
	_system.ProcessApproach();
	ASSERT_EQ(_locomotion->moves.size(), 2U);
	EXPECT_EQ(_locomotion->moves.back().point, glm::vec2(102.0f, 93.0f));

	// Nearer than its average reach, the walk goes on as it was
	registry.Get<Transform>(rock).position = glm::vec3(100.0f, 0.0f, 97.5f);
	_system.ProcessApproach();
	EXPECT_EQ(_locomotion->moves.size(), 2U);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Approach);
}

// Out of its sight (further than ten metres, and than fifty times the thing's height), it walks to where it saw the
// thing to within twice the two of them's radii, not up to its reach; in sight again, it walks up to its reach
TEST_F(CreatureObjectActionSystemTest, OutOfItsSightItWalksToWhereItSawTheThingNotUpToItsReach)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	auto& transform = registry.Get<Transform>(creature);
	transform.rotation = glm::mat3(1.0f);
	transform.scale = glm::vec3(1.0f);
	_animation->bones = {
	    {creature_reach::k_DestroyAnimations.at(0), glm::vec3(-1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(1), glm::vec3(1.0f, 0.0f, -2.0f)},
	    {creature_reach::k_DestroyAnimations.at(2), glm::vec3(-1.0f, 0.0f, -4.0f)},
	    {creature_reach::k_DestroyAnimations.at(3), glm::vec3(1.0f, 0.0f, -4.0f)},
	};
	// 20 m ahead, a thing with no height
	const auto rock = Rock(glm::vec3(100.0f, 0.0f, 80.0f));
	ecs::map_cells::InsertMapObject(rock);
	_locomotion->moving = true;
	ASSERT_TRUE(_system.Destroy(creature, rock));
	_system.ProcessApproach();
	ASSERT_EQ(_locomotion->moves.size(), 1U);
	EXPECT_EQ(_locomotion->moves.back().point, glm::vec2(100.0f, 80.0f));
	const float within = (ecs::object::Get2DRadius(rock) + ecs::object::Get2DRadius(creature)) * 2.0f;
	EXPECT_FLOAT_EQ(_locomotion->moves.back().value, creature_object_actions::WalkUpToWithin(within));
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Approach);

	// In its sight, the walk goes up to its furthest reach of the thing
	registry.Get<Transform>(rock).position = glm::vec3(100.0f, 0.0f, 94.0f);
	_system.ProcessApproach();
	ASSERT_EQ(_locomotion->moves.size(), 2U);
	EXPECT_EQ(_locomotion->moves.back().point, glm::vec2(100.0f, 94.0f));
	EXPECT_FLOAT_EQ(_locomotion->moves.back().value, 5.6f);
}

TEST_F(CreatureObjectActionSystemTest, StopPointingEndsAPointingThatPlaysAndLeavesOneUnderWay)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	const auto& action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	_system.ProcessApproach();
	ASSERT_EQ(action().phase, Phase::Playing);
	ASSERT_GT(action().holdMs, 0.0f);
	_system.StopPointing(creature);
	EXPECT_EQ(action().status, Status::Done);
	EXPECT_EQ(action().holdMs, 0.0f);

	// Behind it, it is still turning to face the point: that goes on
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 150.0f)));
	_system.ProcessApproach();
	ASSERT_EQ(action().phase, Phase::Approach);
	_system.StopPointing(creature);
	EXPECT_EQ(action().status, Status::Running);
}

// A kiss plays the high and the low kiss together, the high one by how far up its kiss its lips meet the other's and
// the low one by the rest, at the species' kissing moment and for as long as the high kiss lasts; a species with no
// kisses, or two that can't kiss, fail it
TEST_F(CreatureObjectActionSystemTest, AKissBlendsTheHighAndLowKissesByWhereTheLipsMeet)
{
	const auto kisser = Ape();
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 96.0f));
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(kisser).rotation = glm::mat3(1.0f);
	const auto sizeOf = [&registry](entt::entity creature, float size) {
		registry.Get<Creature>(creature).size = size;
		if (auto* pose = registry.TryGet<CreatureDrawPose>(creature))
		{
			pose->size = size;
		}
	};
	sizeOf(kisser, 1.0f);
	sizeOf(other, 0.8f);
	const auto& action = [&registry, kisser]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(kisser);
	};
	// no kisses in its species: it can't kiss
	EXPECT_FALSE(_system.Kiss(kisser, other));
	EXPECT_EQ(action().status, Status::Failed);
	_system.Cancel(kisser);

	_animation->durations[creature_kiss::k_KissHigh] = 2000.0f;
	_animation->durations[creature_kiss::k_KissLow] = 1500.0f;
	// no kissing points: the two can't kiss
	EXPECT_FALSE(_system.Kiss(kisser, other));
	EXPECT_EQ(action().status, Status::Failed);
	_system.Cancel(kisser);

	// the taller at size 1 kisses the other's high point at 8, two thirds of the way from its low point at 4 to its high
	// point at 10
	_animation->kissPoints = creature_kiss::KissPoints {.high = {0.0f, 10.0f, -1.0f}, .low = {0.0f, 4.0f, -1.0f}};
	ASSERT_TRUE(_system.Kiss(kisser, other));
	ASSERT_EQ(action().status, Status::Running);
	ASSERT_EQ(action().animationCount, 2u);
	EXPECT_EQ(action().animations.at(0), creature_kiss::k_KissHigh);
	EXPECT_EQ(action().animations.at(1), creature_kiss::k_KissLow);
	const float share = (8.0f - 4.0f) / (10.0f - 4.0f);
	EXPECT_FLOAT_EQ(action().weights.at(0), share);
	EXPECT_FLOAT_EQ(action().weights.at(1), 1.0f - share);
	EXPECT_FALSE(action().mirrored);
	EXPECT_EQ(action().eventMs, static_cast<float>(test::creature_block::Block {}.points.kissTime));
	_system.ProcessApproach();
	ASSERT_EQ(action().phase, Phase::Playing);
	EXPECT_EQ(action().durationMs, 2000.0f);
	_system.Cancel(kisser);

	// the shorter kisses all the way up its own kiss
	sizeOf(kisser, 0.5f);
	ASSERT_TRUE(_system.Kiss(kisser, other));
	EXPECT_EQ(action().weights.at(0), 1.0f);
	EXPECT_EQ(action().weights.at(1), 0.0f);
}

TEST_F(CreatureObjectActionSystemTest, WhatItDoesWithWhatItHoldsWaitsWhileItsBodyIsBusy)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	auto& animation = registry.Get<CreatureAnimation>(creature);
	const auto phase = [&registry, creature]() { return registry.Get<const CreatureObjectAction>(creature).phase; };

	// Standing, it tosses it away at once
	ASSERT_TRUE(_system.Discard(creature));
	EXPECT_EQ(phase(), Phase::Playing);

	// Walking, it waits for the walk to end, which it does not stop, and tosses it away the turn after
	_locomotion->stopped.clear();
	_locomotion->moving = true;
	_system.Cancel(creature);
	ASSERT_TRUE(_system.Discard(creature));
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Approach);
	EXPECT_TRUE(_locomotion->stopped.empty());
	_locomotion->moving = false;
	_system.ProcessTurn();
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Playing);

	// Playing an action of its own, it waits for that to end too
	animation.body.kind = creature_layers::BodyAction::Kind::Once;
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PutDown(creature));
	EXPECT_EQ(phase(), Phase::Approach);
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Approach);
	EXPECT_EQ(animation.body.kind, creature_layers::BodyAction::Kind::Once);
	animation.body = {};
	_system.ProcessApproach();
	EXPECT_EQ(phase(), Phase::Playing);
}

TEST_F(CreatureObjectActionSystemTest, WhatItLetsGoOfCountsAsDroppedFromWhenItSetsAboutIt)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	// The animations outlast the species' moments, so each lets go part of the way through
	for (const auto animation : {creature_throw::k_Eat, creature_throw::k_PutDown, creature_throw::k_Discard})
	{
		_animation->durations[animation] = 2000.0f;
	}
	const auto dropped = [&registry, creature]() {
		const auto* last = std::as_const(registry).TryGet<const CreatureDroppedObject>(creature);
		return last != nullptr ? last->object : entt::null;
	};
	const auto phase = [&registry, creature]() { return registry.Get<const CreatureObjectAction>(creature).phase; };

	// While it walks a toss waits, and nothing counts as dropped yet
	_locomotion->moving = true;
	ASSERT_TRUE(_system.Discard(creature));
	EXPECT_EQ(phase(), Phase::Approach);
	EXPECT_TRUE(dropped() == entt::null);
	// It counts from the turn it sets about it, still holding it
	_locomotion->moving = false;
	_system.ProcessTurn();
	_system.ProcessApproach();
	ASSERT_EQ(phase(), Phase::Playing);
	EXPECT_EQ(dropped(), rock);
	EXPECT_EQ(_system.GetHeld(creature), rock);

	// Eating what it holds is no letting go of it
	registry.RemoveState<CreatureDroppedObject>(creature);
	_system.Cancel(creature);
	ASSERT_TRUE(_system.EatHeld(creature));
	EXPECT_TRUE(dropped() == entt::null);

	// Put down, it counts again as it lets go
	_system.Cancel(creature);
	ASSERT_TRUE(_system.PutDown(creature));
	EXPECT_EQ(dropped(), rock);
	registry.RemoveState<CreatureDroppedObject>(creature);
	for (int turn = 0; turn < 100 && _system.GetHeld(creature).has_value(); ++turn)
	{
		_system.ProcessTurn();
	}
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	EXPECT_EQ(dropped(), rock);
}

TEST_F(CreatureObjectActionSystemTest, WhatIsAskedWhileTheHandsStillPlayWaitsForThemToEnd)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	auto keep = AtItsMoment(Kind::Keep, std::nullopt);
	keep.eventDone = true;
	keep.durationMs = 1.0f;
	registry.AssignState<CreatureObjectAction>(creature, keep);
	const auto kind = [&registry, creature]() { return registry.Get<const CreatureObjectAction>(creature).kind; };

	// The keep plays on; the point waits, under way
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	EXPECT_EQ(kind(), Kind::Keep);
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);
	_system.ProcessApproach();
	EXPECT_EQ(kind(), Kind::Keep);
	// The keep ends this turn, and the point is set about the next
	_system.ProcessTurn();
	EXPECT_EQ(kind(), Kind::Keep);
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);
	_system.ProcessApproach();
	EXPECT_EQ(kind(), Kind::Point);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Playing);
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureObjectActionWaiting>(creature));

	// Called off, what waits goes with what plays
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	EXPECT_TRUE(std::as_const(registry).AllOf<CreatureObjectActionWaiting>(creature));
	_system.Cancel(creature);
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureObjectActionWaiting>(creature));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Idle);
}

// One creature at a time: a creature's hands play on by the turn, and its moment comes, before the next creature's
// approach, which leaves the first's as it was; the next creature's hands then play on in its own part
TEST_F(CreatureObjectActionSystemTest, OneCreaturesHandsTakeTheirTurnBeforeTheNextCreaturesApproach)
{
	const auto first = Ape();
	const auto second = test::creature_world::World::MakeCreature(glm::vec3(140.0f, 0.0f, 100.0f));
	auto& registry = test::creature_world::World::Registry();
	auto playing = AtItsMoment(Kind::Keep, std::nullopt);
	playing.eventDone = true;
	playing.durationMs = 5000.0f;
	registry.AssignState<CreatureObjectAction>(first, playing);
	registry.AssignState<CreatureObjectAction>(second, playing);
	_animation->durations[creature_throw::k_Eat] = 5000.0f;
	const auto timeOf = [&registry](entt::entity creature) {
		return registry.Get<const CreatureObjectAction>(creature).timeMs;
	};

	_system.ProcessCreatureApproach(first);
	EXPECT_EQ(timeOf(first), 0.0f);
	_system.ProcessCreatureTurn(first);
	const auto firstPlayed = timeOf(first);
	EXPECT_GT(firstPlayed, 0.0f);
	// the next creature has not played on yet, and its approach leaves the first's as it was
	EXPECT_EQ(timeOf(second), 0.0f);
	_system.ProcessCreatureApproach(second);
	EXPECT_EQ(timeOf(second), 0.0f);
	EXPECT_EQ(timeOf(first), firstPlayed);
	_system.ProcessCreatureTurn(second);
	EXPECT_EQ(timeOf(second), firstPlayed);
	_system.EndCreatureTurns();
	EXPECT_EQ(timeOf(first), firstPlayed);
}

TEST_F(CreatureObjectActionSystemTest, ACatchsOrderIsDoneAsSoonAsTheCatchStarts)
{
	// The hands' part of a catch is over once it starts: the body carries the catch on by itself, and the plan is done
	// (docs/wiki/creature/hits-and-catch.md#the-plan)
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Idle);
	registry.AssignState<CreatureCatching>(creature, CreatureCatching {.stage = CreatureCatching::Stage::Reaching});
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Done);
	EXPECT_TRUE(_system.IsCatching(creature));
}

TEST_F(CreatureObjectActionSystemTest, WhatIsAskedWhileItCatchesWaitsForTheCatchToEnd)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	registry.AssignState<CreatureCatching>(creature, CreatureCatching {.stage = CreatureCatching::Stage::Reaching});

	// Asked while it catches, the point waits, under way, and the catch goes on
	ASSERT_TRUE(_system.PointAt(creature, glm::vec3(100.0f, 0.0f, 50.0f)));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);
	EXPECT_TRUE(_system.IsCatching(creature));
	_system.ProcessApproach();
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureObjectAction>(creature));
	EXPECT_TRUE(std::as_const(registry).AllOf<CreatureObjectActionWaiting>(creature));

	// Once the catch is over, it points
	registry.Get<CreatureCatching>(creature).stage = CreatureCatching::Stage::Over;
	_system.ProcessApproach();
	ASSERT_TRUE(std::as_const(registry).AllOf<CreatureObjectAction>(creature));
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).kind, Kind::Point);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Playing);
	EXPECT_FALSE(std::as_const(registry).AllOf<CreatureObjectActionWaiting>(creature));
}

TEST_F(CreatureObjectActionSystemTest, HoldingSomethingItTakesNothingFromTheHandAndTheTakeIsDone)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	const auto gift = Rock(glm::vec3(120.0f, 0.0f, 100.0f));
	auto& hand = static_cast<fakes::FakeHand&>(Locator::handSystem::emplace<fakes::FakeHand>());
	hand.held = gift;

	ASSERT_TRUE(_system.TakeFromHand(creature, gift, false));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Done);
	EXPECT_FALSE(_system.GetTakingFromHand(creature).has_value());
	EXPECT_EQ(_system.GetHeld(creature), std::optional(rock));

	// With its hand empty it reaches for it
	registry.RemoveState<CreatureHeldObject>(creature);
	registry.RemoveState<HeldByCreature>(rock);
	ASSERT_TRUE(_system.TakeFromHand(creature, gift, false));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Playing);
}

TEST_F(CreatureObjectActionSystemTest, TheTakeFailsWithNothingInThePlayersHandAndReachesForWhatItHolds)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto gift = Rock(glm::vec3(120.0f, 0.0f, 100.0f));

	// No hand, or a hand that holds nothing: the take fails, whether the creature holds something or not
	Locator::handSystem::reset();
	EXPECT_FALSE(_system.TakeFromHand(creature, gift, false));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	auto& hand = static_cast<fakes::FakeHand&>(Locator::handSystem::emplace<fakes::FakeHand>());
	EXPECT_FALSE(_system.TakeFromHand(creature, gift, false));
	const auto rock = Rock(glm::vec3(110.0f, 0.0f, 100.0f));
	Hold(creature, rock);
	EXPECT_FALSE(_system.TakeFromHand(creature, gift, false));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);

	// The hand holding another thing by then, it reaches for that one
	registry.RemoveState<CreatureHeldObject>(creature);
	registry.RemoveState<HeldByCreature>(rock);
	const auto other = Rock(glm::vec3(130.0f, 0.0f, 100.0f));
	hand.held = other;
	ASSERT_TRUE(_system.TakeFromHand(creature, gift, false));
	const auto taking = _system.GetTakingFromHand(creature);
	ASSERT_TRUE(taking.has_value());
	EXPECT_EQ(taking->object, other);
}

TEST_F(CreatureObjectActionSystemTest, ACalledOffTakePlaysOnToItsMomentAndClosesOnNothing)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto gift = Rock(glm::vec3(120.0f, 0.0f, 100.0f));
	auto& hand = static_cast<fakes::FakeHand&>(Locator::handSystem::emplace<fakes::FakeHand>());
	hand.held = gift;
	ASSERT_TRUE(_system.TakeFromHand(creature, gift, false));
	ASSERT_TRUE(_system.GetTakingFromHand(creature).has_value());
	EXPECT_TRUE(_system.IsSetOnTakingFromHand(creature));

	// Called off, it reaches for nothing now, and its mind giving up does not stop its hand
	_system.CallOffTake(creature);
	EXPECT_FALSE(_system.GetTakingFromHand(creature).has_value());
	EXPECT_TRUE(CreatureObjectActionSystem::IsCalledOffTake(registry.Get<const CreatureObjectAction>(creature)));
	_system.Cancel(creature);
	ASSERT_TRUE(std::as_const(registry).AllOf<CreatureObjectAction>(creature));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Busy);

	// At its moment its hand closes on nothing, and it stands there with its hands free
	registry.Get<CreatureObjectAction>(creature).timeMs = registry.Get<const CreatureObjectAction>(creature).eventMs;
	_system.ProcessTurn();
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Failed);
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	EXPECT_FALSE(_system.GetProgress(creature).has_value());
	EXPECT_FALSE(_system.IsSetOnTakingFromHand(creature));

	// Once it has taken the thing, a call-off changes nothing
	auto taken = AtItsMoment(Kind::TakeFromHand, gift);
	taken.status = Status::Contact;
	registry.AssignOrReplaceState<CreatureObjectAction>(creature, taken);
	_system.CallOffTake(creature);
	EXPECT_EQ(registry.Get<const CreatureObjectAction>(creature).target, std::optional(gift));
	EXPECT_FALSE(CreatureObjectActionSystem::IsCalledOffTake(registry.Get<const CreatureObjectAction>(creature)));
}

TEST_F(CreatureObjectActionSystemTest, OnlyAnActionUnderWayKeepsACatchFromStarting)
{
	EXPECT_FALSE(CreatureObjectActionSystem::KeepsFromCatching(nullptr));
	CreatureObjectAction action;
	for (const auto status : {Status::Running, Status::Contact})
	{
		action.status = status;
		action.phase = Phase::Approach;
		EXPECT_TRUE(CreatureObjectActionSystem::KeepsFromCatching(&action));
		action.phase = Phase::Playing;
		EXPECT_TRUE(CreatureObjectActionSystem::KeepsFromCatching(&action));
	}
	for (const auto status : {Status::Done, Status::Failed})
	{
		action.status = status;
		EXPECT_FALSE(CreatureObjectActionSystem::KeepsFromCatching(&action));
	}
}

TEST_F(CreatureObjectActionSystemTest, StoppedWhileItPutsDownWhatItHoldsTheAnimationPlaysOnAndLetsGo)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMinds;
	Locator::creatureMindSystem::emplace<fakes::FakeMind>();
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	const auto poo = Thing(glm::vec3(100.0f, 10.0f, 100.0f));
	registry.Assign<MobileObject>(poo, MobileObjectInfo::LumpOfPoo);
	Hold(creature, poo);
	_animation->durations[creature_throw::k_PutDown] = 2000.0f;
	ASSERT_TRUE(_system.PutDown(creature));
	ASSERT_EQ(registry.Get<const CreatureObjectAction>(creature).phase, Phase::Playing);
	// what it was for stops: the put-down plays on with no step waiting, lets go at its moment and then goes
	_system.StopForNewAction(creature);
	ASSERT_TRUE(registry.AllOf<CreatureObjectAction>(creature));
	EXPECT_TRUE(registry.Get<const CreatureObjectAction>(creature).playsOn);
	int turns = 0;
	while (registry.AllOf<CreatureObjectAction>(creature) && turns < 400)
	{
		_system.ProcessTurn();
		++turns;
	}
	EXPECT_FALSE(registry.AllOf<CreatureObjectAction>(creature));
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
	// hurried, as a script's forced finish asks, the same put-down ends in about half the turns
	Hold(creature, poo);
	ASSERT_TRUE(_system.PutDown(creature));
	_system.Hurry(creature);
	EXPECT_TRUE(registry.Get<const CreatureObjectAction>(creature).hurried);
	_system.StopForNewAction(creature);
	int hurriedTurns = 0;
	while (registry.AllOf<CreatureObjectAction>(creature) && hurriedTurns < 400)
	{
		_system.ProcessTurn();
		++hurriedTurns;
	}
	EXPECT_LT(hurriedTurns, turns);
	EXPECT_FALSE(_system.GetHeld(creature).has_value());
}

// Pointing, the arm follows the point across and up: the four pointing animations are blended by where the point is
// from the eye, the side it points with chosen as it starts and kept while the point moves, so a point drawing a shape
// in the air moves the hand along it (docs/wiki/creature/casting.md#the-gesture-88)
TEST_F(CreatureObjectActionSystemTest, PointingSweepsTheArmAcrossAndUpAsThePointMoves)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	const auto& action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};
	const auto across = [&action]() { return action().weights.at(0) + action().weights.at(2); };
	const auto high = [&action]() { return action().weights.at(2) + action().weights.at(3); };

	ASSERT_TRUE(_system.PointUntilStopped(creature, glm::vec3(105.0f, 20.0f, 50.0f)));
	_system.ProcessApproach();
	ASSERT_EQ(action().phase, Phase::Playing);
	ASSERT_EQ(action().animationCount, 4);
	for (size_t i = 0; i < 4; ++i)
	{
		EXPECT_EQ(action().animations.at(i), creature_object_actions::k_PointAnimations.at(i));
	}
	const bool side = action().mirrored;
	const float firstAcross = across();
	const float firstHigh = high();

	// Across to its other side, the same arm sweeps over
	_system.UpdatePointPoint(creature, glm::vec3(95.0f, 20.0f, 50.0f));
	EXPECT_EQ(action().mirrored, side);
	EXPECT_NE(across(), firstAcross);
	EXPECT_FLOAT_EQ(high(), firstHigh);
	// Higher up, it points higher
	_system.UpdatePointPoint(creature, glm::vec3(95.0f, 40.0f, 50.0f));
	EXPECT_EQ(action().mirrored, side);
	EXPECT_GT(high(), firstHigh);
}

// Pointing, the arm rises to the species' point moment (its file's, 330 ms in the sample) and its animations' time stays
// there, between turns too, rather than going round them
TEST_F(CreatureObjectActionSystemTest, PointingRisesToTheSpeciesPointMomentAndHoldsThere)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	for (const auto animation : creature_object_actions::k_PointAnimations)
	{
		_animation->durations[animation] = 2000.0f;
	}
	const auto& action = [&registry, creature]() -> const CreatureObjectAction& {
		return registry.Get<const CreatureObjectAction>(creature);
	};

	ASSERT_TRUE(_system.PointUntilStopped(creature, glm::vec3(105.0f, 20.0f, 50.0f)));
	_system.ProcessApproach();
	ASSERT_EQ(action().phase, Phase::Playing);
	EXPECT_FLOAT_EQ(action().pointMs, 330.0f);
	float expected = 0.0f;
	for (int turn = 0; turn < 20; ++turn)
	{
		_system.ProcessTurn();
		// on by the game's whole step for its size each turn until the point moment
		expected = expected < 330.0f ? expected + static_cast<float>(creature_turn_pose::Step(
		                                              100, registry.Get<Creature>(creature).size, false, false))
		                             : expected;
		EXPECT_FLOAT_EQ(action().timeMs, expected) << "turn " << turn;
	}
	EXPECT_GE(action().timeMs, 330.0f);
	EXPECT_LT(action().timeMs, 2000.0f);
	// a frame between turns draws it where it is held
	_system.UpdateDraw(0.5f);
	const auto& slots = registry.Get<CreatureAnimation>(creature).slots;
	ASSERT_EQ(slots.size(), 4u);
	for (const auto& slot : slots)
	{
		EXPECT_FLOAT_EQ(slot.timeMs, action().timeMs);
	}
}

// A point stopped is done for its step, and its arm comes down: its time goes on round the low left animation, the body
// busy, until a step takes it to the high left animation's end, and the body stands; a new plan forced on it does the
// same, where it was cut short
TEST_F(CreatureObjectActionSystemTest, AStoppedPointBringsItsArmDownBeforeTheBodyStands)
{
	const auto creature = Ape();
	auto& registry = test::creature_world::World::Registry();
	registry.Get<Transform>(creature).rotation = glm::mat3(1.0f);
	for (const auto animation : creature_object_actions::k_PointAnimations)
	{
		_animation->durations[animation] = 2000.0f;
	}
	const auto rate = creature_layers::PlaybackRate(registry.Get<Creature>(creature).size);
	ASSERT_TRUE(_system.PointUntilStopped(creature, glm::vec3(105.0f, 20.0f, 50.0f)));
	_system.ProcessApproach();
	for (int turn = 0; turn < 5; ++turn)
	{
		_system.ProcessTurn();
	}
	const float held = registry.Get<const CreatureObjectAction>(creature).timeMs;
	_system.StopForNewAction(creature);
	ASSERT_TRUE(registry.AllOf<CreatureObjectAction>(creature));
	EXPECT_EQ(_system.GetState(creature), CreatureObjectActionSystem::State::Done);
	EXPECT_TRUE(_system.GetProgress(creature).has_value());
	int turns = 0;
	while (registry.AllOf<CreatureObjectAction>(creature) && turns < 100)
	{
		_system.ProcessTurn();
		++turns;
	}
	EXPECT_FALSE(registry.AllOf<CreatureObjectAction>(creature));
	// it took the turns from where it held to the high left animation's end
	const auto step = 100.0f * rate;
	EXPECT_EQ(turns, static_cast<int>(std::ceil((2000.0f - held) / step)));
	EXPECT_FALSE(_system.GetProgress(creature).has_value());
}

TEST(CreatureObjectActions, APointEndsOnTheTurnItsStepReachesTheHighLeftEnd)
{
	using creature_object_actions::PointEnds;
	EXPECT_FALSE(PointEnds(1800.0f, 100.0f, 2000.0f));
	EXPECT_TRUE(PointEnds(1900.0f, 100.0f, 2000.0f));
	EXPECT_TRUE(PointEnds(1950.0f, 100.0f, 2000.0f));
}

TEST(CreatureObjectActions, ThePointingTimeGoesOnOnlyBeforeThePointMomentAndRoundTheLowLeftAnimation)
{
	using creature_object_actions::PointClipTime;
	EXPECT_FLOAT_EQ(PointClipTime(100.0f, 50.0f, 330.0f, 1000.0f), 150.0f);
	// past the moment by less than a step, it stays where the step took it
	EXPECT_FLOAT_EQ(PointClipTime(300.0f, 50.0f, 330.0f, 1000.0f), 350.0f);
	EXPECT_FLOAT_EQ(PointClipTime(350.0f, 50.0f, 330.0f, 1000.0f), 350.0f);
	EXPECT_FLOAT_EQ(PointClipTime(330.0f, 50.0f, 330.0f, 1000.0f), 330.0f);
	// a moment at the start holds it there
	EXPECT_FLOAT_EQ(PointClipTime(0.0f, 50.0f, 0.0f, 1000.0f), 0.0f);
	// a moment past the end: round once, never at or past the end
	EXPECT_FLOAT_EQ(PointClipTime(980.0f, 50.0f, 5000.0f, 1000.0f), 30.0f);
	EXPECT_FLOAT_EQ(PointClipTime(100.0f, 2500.0f, 5000.0f, 1000.0f), 999.0f);
	EXPECT_FLOAT_EQ(PointClipTime(100.0f, 0.0f, 330.0f, 1000.0f), 100.0f);
}

TEST(CreatureObjectActions, ItTurnsToPointUnlessThePointIsNearlyAheadOfItsHead)
{
	using creature_object_actions::PointTurnAngle;
	using creature_object_actions::TurnsToPoint;
	// facing along -z (a heading of 0): straight ahead, a little off to either side, and behind
	EXPECT_NEAR(PointTurnAngle(glm::vec3(0.0f, 5.0f, -10.0f), 0.0f), 0.0f, 1e-6f);
	EXPECT_FALSE(TurnsToPoint(PointTurnAngle(glm::vec3(0.0f, 5.0f, -10.0f), 0.0f)));
	EXPECT_FALSE(TurnsToPoint(PointTurnAngle(glm::vec3(4.0f, 0.0f, -10.0f), 0.0f)));
	EXPECT_FALSE(TurnsToPoint(PointTurnAngle(glm::vec3(-4.0f, 0.0f, -10.0f), 0.0f)));
	EXPECT_TRUE(TurnsToPoint(PointTurnAngle(glm::vec3(0.0f, 0.0f, 10.0f), 0.0f)));
	// the limit is the game's float, and at it the creature turns
	EXPECT_FLOAT_EQ(creature_object_actions::k_PointTurnRadians, 0.471238941f);
	EXPECT_TRUE(TurnsToPoint(creature_object_actions::k_PointTurnRadians));
	EXPECT_TRUE(TurnsToPoint(-creature_object_actions::k_PointTurnRadians));
	EXPECT_FALSE(TurnsToPoint(std::nextafter(creature_object_actions::k_PointTurnRadians, 0.0f)));
	// the old limit, 0.4712, no longer turns it
	EXPECT_FALSE(TurnsToPoint(0.4712f));
}

// The pointing animations' weights, each bit as the game's own pointing gives them for the same creature and point
// (its position, the way it faces, its size and the point; the side it was given, or chosen as it has just turned)
TEST(CreatureObjectActions, ThePointingBlendIsTheOriginalsToTheBit)
{
	struct Case
	{
		glm::vec3 position;
		float heading;
		float size;
		glm::vec3 point;
		std::optional<bool> mirrored; ///< none: chosen as it has just turned
		bool chosenMirrored;
		std::array<uint32_t, 4> weights;
	};
	const std::array<Case, 9> cases {{
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {100.0f, 20.0f, 20.0f},
	     false,
	     false,
	     {0x3E2BD3E6, 0x3E2BD3E6, 0x3EAA160D, 0x3EAA160D}},
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {110.0f, 20.0f, 20.0f},
	     false,
	     false,
	     {0x3E8E1B7C, 0x3D87BA09, 0x3F079A23, 0x3E018377}},
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {90.0f, 10.0f, 20.0f},
	     false,
	     false,
	     {0x3E018377, 0x3F079A23, 0x3D87BA09, 0x3E8E1B7C}},
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {90.0f, 10.0f, 20.0f},
	     true,
	     true,
	     {0x3F079A23, 0x3E018377, 0x3E8E1B7C, 0x3D87BA09}},
	    {{100.0f, 3.0f, 50.0f},
	     1.2f,
	     0.75f,
	     {130.0f, -5.0f, 60.0f},
	     true,
	     true,
	     {0x00000000, 0x3F800000, 0x00000000, 0x00000000}},
	    {{100.0f, 0.0f, 50.0f},
	     -2.5f,
	     2.0f,
	     {80.0f, 60.0f, 70.0f},
	     false,
	     false,
	     {0x00000000, 0x00000000, 0x3F2327AC, 0x3EB9B0A7}},
	    // Nearer than a tenth to the eye: straight ahead and level
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {100.0f, 15.0f, 50.05f},
	     false,
	     false,
	     {0x3E800000, 0x3E800000, 0x3E800000, 0x3E800000}},
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {95.0f, 18.0f, 30.0f},
	     std::nullopt,
	     true,
	     {0x3E85C646, 0x3DC1FB06, 0x3EF2005E, 0x3E2F7535}},
	    {{100.0f, 0.0f, 50.0f},
	     0.0f,
	     1.0f,
	     {105.0f, 18.0f, 30.0f},
	     std::nullopt,
	     false,
	     {0x3E85C646, 0x3DC1FB06, 0x3EF2005E, 0x3E2F7535}},
	}};
	for (const auto& c : cases)
	{
		const glm::vec3 eye {c.position.x, c.position.y + (creature_object_actions::k_PointEyeHeightOfSizeOne * c.size),
		                     c.position.z};
		const auto aim = creature_object_actions::AimOfPoint(c.point - eye, c.heading);
		const bool mirrored = c.mirrored.value_or(aim.across > 0.0f);
		EXPECT_EQ(mirrored, c.chosenMirrored);
		const auto weights = creature_object_actions::PointWeights(aim, mirrored);
		for (size_t i = 0; i < 4; ++i)
		{
			EXPECT_EQ(std::bit_cast<uint32_t>(weights.at(i)), c.weights.at(i)) << c.point.x << " " << c.point.y << " " << i;
		}
	}
}

// Pointing without a turn first, it points mirrored when the point is round from the way it faces towards the way the
// heading grows, from its head
TEST(CreatureObjectActions, PointingWithoutATurnPointsMirroredTowardsTheWayTheHeadingGrows)
{
	EXPECT_TRUE(creature_object_actions::PointsMirroredFacing(glm::vec3(5.0f, 0.0f, -50.0f), 0.0f));
	EXPECT_FALSE(creature_object_actions::PointsMirroredFacing(glm::vec3(-5.0f, 0.0f, -50.0f), 0.0f));
	EXPECT_FALSE(creature_object_actions::PointsMirroredFacing(glm::vec3(0.0f, 0.0f, -50.0f), 0.0f));
}

TEST(CreatureObjectActions, AWalkUpToAThingGoesOnUntilTheThingIsInReach)
{
	using creature_object_actions::ApproachStep;
	using creature_object_actions::NextApproachStep;
	EXPECT_EQ(NextApproachStep(true, false), ApproachStep::Begin);
	EXPECT_EQ(NextApproachStep(true, true), ApproachStep::Begin);
	// Nearer than it reaches at most, out of the blend, it sets about the action at once, turning first
	EXPECT_EQ(NextApproachStep(false, true), ApproachStep::TurnThenBegin);
	// Further off, it walks again, however many times it walked before: no step gives up
	EXPECT_EQ(NextApproachStep(false, false), ApproachStep::Walk);
	// It walks to within its furthest reach, and to within a hundredth when it has no reach
	EXPECT_EQ(creature_object_actions::WalkUpToWithin(5.6f), 5.6f);
	EXPECT_EQ(creature_object_actions::WalkUpToWithin(0.0f), 0.01f);
}

// A thing in reach more than 5 above or below the creature, and further above or below it than away from it, is too
// high to pick up
TEST(CreatureObjectActions, AThingInReachHighAboveItAndNearerThanItIsHighIsTooHighToPickUp)
{
	using creature_object_actions::TooHighToPickUp;
	EXPECT_TRUE(TooHighToPickUp(6.0f, 2.0f));
	EXPECT_FALSE(TooHighToPickUp(6.0f, 7.0f));
	EXPECT_FALSE(TooHighToPickUp(6.0f, 6.0f));
	EXPECT_FALSE(TooHighToPickUp(5.0f, 2.0f));
	EXPECT_FALSE(TooHighToPickUp(4.0f, 1.0f));
}

TEST(CreatureObjectActions, AForcedFinishHurriesHoldingLettingGoPickingUpAndKnockingDownButNotThrowingOrKicking)
{
	using creature_object_actions::HurriedByForcedFinish;
	using creature_object_actions::Kind;
	for (const auto kind : {Kind::Keep, Kind::PutDown, Kind::Discard, Kind::Lob, Kind::Eat, Kind::PickUp, Kind::Destroy})
	{
		EXPECT_TRUE(HurriedByForcedFinish(kind)) << creature_object_actions::Name(kind);
	}
	for (const auto kind : {Kind::Throw, Kind::TakeFromHand, Kind::Kick})
	{
		EXPECT_FALSE(HurriedByForcedFinish(kind)) << creature_object_actions::Name(kind);
	}
}
