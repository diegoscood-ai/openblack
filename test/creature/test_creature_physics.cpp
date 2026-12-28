/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// A creature among the physics objects: the lower speed at which what a creature lets go of is thrown, the heavy body
// it stands as for what is thrown at it, its weight, and what it lets go of going into the physics

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include "Creature/CreatureMorph.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureDrawPose.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/MagicFireBall.h"
#include "ECS/Components/Mobile.h"
#include "ECS/Components/Reward.h"
#include "ECS/Components/ScriptHighlight.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/CreaturePhysics.h"
#include "ECS/CreaturePose.h"
#include "ECS/MapCells.h"
#include "ECS/ObjectPhysics.h"
#include "ECS/Physics/FromHand.h"
#include "ECS/PhysicsEntry.h"
#include "ECS/PhysicsGameHooks.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/Implementations/CreatureObjectActionSystem.h"
#include "ECS/Systems/Implementations/DynamicsSystem.h"
#include "ECS/Systems/Implementations/MapCellsSystem.h"
#include "Hand/HandGrabRules.h"
#include "Locator.h"
#include "Physics/Body.h"
#include "Physics/LivingRules.h"
#include "creature/CreatureSystemWorld.h"
#include "support/DynamicsFakes.h"
#include "support/RestoreService.h"
#include "support/TestServices.h"
#include "support/WorldSystems.h"

using namespace openblack;
using namespace openblack::ecs::components;
using openblack::ecs::creature_physics::Release;
using openblack::ecs::systems::CreatureObjectActionSystem;
using openblack::hand_grab::IsThrow;
using openblack::physics::Body;

namespace
{
TEST(CreaturePhysicsRules, ACreatureThrowsAtALowerSpeedThanTheHand)
{
	// the speed across the ground squared: 1, 2.25 and 4
	EXPECT_FALSE(IsThrow(glm::vec3(1.0f, 0.0f, 0.0f), true));
	EXPECT_FALSE(IsThrow(glm::vec3(1.0f, 0.0f, 0.0f), false));
	EXPECT_TRUE(IsThrow(glm::vec3(1.5f, 0.0f, 0.0f), true));
	EXPECT_FALSE(IsThrow(glm::vec3(1.5f, 0.0f, 0.0f), false));
	EXPECT_TRUE(IsThrow(glm::vec3(0.0f, 0.0f, 2.0f), true));
	EXPECT_FALSE(IsThrow(glm::vec3(0.0f, 0.0f, 2.0f), false));
	EXPECT_TRUE(IsThrow(glm::vec3(2.0f, 0.0f, 0.5f), false));
	// up and down is not across the ground
	EXPECT_FALSE(IsThrow(glm::vec3(0.0f, 9.0f, 0.0f), true));
}

TEST(CreaturePhysicsRules, ACreaturesBodyIsAHeavyBallAsTallAsItThatFacesOut)
{
	const auto shape = ecs::creature_physics::ShapeOf(15.0f);
	EXPECT_FLOAT_EQ(shape.radius, 7.5f);
	EXPECT_EQ(shape.centre, glm::vec3(0.0f, 7.5f, 0.0f));
	EXPECT_FLOAT_EQ(shape.mass, 1000.0f);
	EXPECT_FALSE(shape.dynamic);
	ASSERT_EQ(shape.points.size(), 6u);
	ASSERT_EQ(shape.faces.size(), 8u);
	for (const auto& point : shape.points)
	{
		EXPECT_FLOAT_EQ(glm::length(point), 7.5f);
	}
	for (const auto& face : shape.faces)
	{
		const auto& a = shape.points.at(face[0]);
		const auto& b = shape.points.at(face[1]);
		const auto& c = shape.points.at(face[2]);
		EXPECT_GT(glm::dot(glm::cross(b - a, c - a), a + b + c), 0.0f);
	}
}

TEST(CreaturePhysicsRules, ACreaturesBodySphereIsItsBonesMeanAndItsFarthestBone)
{
	EXPECT_FALSE(ecs::creature_physics::BoundingSphereOf({}).has_value());
	const std::vector<glm::vec3> bones {{0.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}, {0.0f, 6.0f, 0.0f}, {2.0f, 0.0f, 6.0f}};
	const auto sphere = ecs::creature_physics::BoundingSphereOf(bones);
	ASSERT_TRUE(sphere.has_value());
	// the mean, a coordinate at a time times a quarter
	EXPECT_FLOAT_EQ(sphere->centre.x, 1.5f);
	EXPECT_FLOAT_EQ(sphere->centre.y, 1.5f);
	EXPECT_FLOAT_EQ(sphere->centre.z, 1.5f);
	// the farthest bone: (0, 6, 0), sqrt(1.5^2 + 4.5^2 + 1.5^2) away, beyond (2, 0, 6)'s sqrt(0.5^2 + 1.5^2 + 4.5^2)
	EXPECT_FLOAT_EQ(sphere->radius, std::sqrt(1.5f * 1.5f + 4.5f * 4.5f + 1.5f * 1.5f));
	// one bone: its own place, nothing beyond it
	const std::vector<glm::vec3> one {{3.0f, 2.0f, 1.0f}};
	const auto single = ecs::creature_physics::BoundingSphereOf(one);
	ASSERT_TRUE(single.has_value());
	EXPECT_EQ(single->centre, glm::vec3(3.0f, 2.0f, 1.0f));
	EXPECT_FLOAT_EQ(single->radius, 0.0f);
	// the ball of that sphere about its centre
	const auto shape = ecs::creature_physics::ShapeOf(sphere->radius, glm::vec3(0.0f, 1.5f, 0.0f));
	EXPECT_FLOAT_EQ(shape.radius, sphere->radius);
	EXPECT_EQ(shape.centre, glm::vec3(0.0f, 1.5f, 0.0f));
	EXPECT_FLOAT_EQ(shape.mass, 1000.0f);
}

TEST(CreaturePhysicsRules, OnlyACreatureCanThrowAtATarget)
{
	const auto creature = static_cast<entt::entity>(5);
	EXPECT_EQ(ecs::creature_physics::ReleaseOf(true, creature), Release::AtTarget);
	EXPECT_EQ(ecs::creature_physics::ReleaseOf(false, creature), Release::LetGo);
	EXPECT_EQ(ecs::creature_physics::ReleaseOf(true, entt::null), Release::LetGo);
}

TEST(CreaturePhysicsRules, WhatACreatureLetsGoOfLeavesItsHandTurningOnceAboutTheVertical)
{
	// the original's (0, 1, 0), in this port's sign; none with the debug switch off
	EXPECT_EQ(ecs::creature_physics::LetGoSpin(true), std::optional(glm::vec3(0.0f, -1.0f, 0.0f)));
	EXPECT_EQ(ecs::creature_physics::LetGoSpin(false), std::nullopt);
}

class CreaturePhysicsTest: public ::testing::Test
{
protected:
	void SetUp() override { test::EmplaceMapAndVillagerDefaults(); }
	void TearDown() override { test::ResetMapAndVillagerDefaults(); }

	// the world lists a thing put down reaches (the map cells, the fires, the animals' shared state...), reset after
	// the registry as the game's shutdown does
	const test::ScopedWorldSystems _worldSystems;
	test::creature_world::World _world;
};

TEST_F(CreaturePhysicsTest, ACreatureStandsAsItsBodyWhereItIs)
{
	const glm::vec3 at(100.0f, 2.0f, 50.0f);
	const auto creature = test::creature_world::World::MakeCreature(at);
	Body body;
	ASSERT_TRUE(ecs::creature_physics::SetUpBody(creature, body));
	EXPECT_FLOAT_EQ(body.Mass(), 1000.0f);
	EXPECT_FLOAT_EQ(body.Radius(), 7.5f);
	EXPECT_NEAR(glm::distance(body.Centre(), at + glm::vec3(0.0f, 7.5f, 0.0f)), 0.0f, 1e-4f);
	EXPECT_EQ(body.Points().size(), 6u);

	auto& registry = test::creature_world::World::Registry();
	const auto rock = registry.Create();
	registry.Assign<Transform>(rock, at, glm::mat3(1.0f), glm::vec3(1.0f));
	Body none;
	EXPECT_FALSE(ecs::creature_physics::SetUpBody(rock, none));
}

TEST_F(CreaturePhysicsTest, OnceRegisteredThePhysicsBuildsAndWeighsACreatureAsOne)
{
	const auto creature = test::creature_world::World::MakeCreature();
	ecs::systems::DynamicsSystem dynamics(std::make_unique<test::FakeDynamicsWorld>(test::creature_world::World::Registry()));
	dynamics.SetClassHooks(std::make_unique<ecs::PhysicsGameHooks>());
	// the physics weighs it as its body, whatever it weighs as an object
	EXPECT_FLOAT_EQ(dynamics.WeightOf(creature), 1000.0f);
	Body body;
	ASSERT_TRUE(dynamics.SetUpBody(creature, body, false));
	EXPECT_FLOAT_EQ(body.Mass(), 1000.0f);
	// it never flies itself
	EXPECT_FALSE(dynamics.CanBecomeAPhysicsObject(creature));
}

// A script's scroll is nothing to the physics or a creature, as the original's class says: it never flies, stops nothing
// that flies, and a creature never picks it up or stones it
TEST_F(CreaturePhysicsTest, AScriptsHighlightIsNothingToThePhysicsOrACreature)
{
	auto& registry = test::creature_world::World::Registry();
	const auto highlight = registry.Create();
	registry.Assign<ecs::components::Transform>(highlight);
	registry.Assign<ecs::components::ScriptHighlight>(highlight);
	ecs::systems::DynamicsSystem dynamics(std::make_unique<test::FakeDynamicsWorld>(registry));
	dynamics.SetClassHooks(std::make_unique<ecs::PhysicsGameHooks>());
	EXPECT_FALSE(dynamics.CanBecomeAPhysicsObject(highlight));
	EXPECT_FALSE(dynamics.InteractsWithPhysicsObjects(highlight));
	const auto facts = ecs::systems::CreatureObjectActionSystem::KindFactsOf(highlight);
	EXPECT_EQ(facts.thing, creature_object_actions::Thing::Other);
	EXPECT_EQ(facts.rule, creature_object_actions::KindRule::Never);
	EXPECT_FALSE(facts.holdable);
	EXPECT_FALSE(creature_object_actions::CanBeStoned(facts.thing, false));
}

// A piece knocked off a building is a rock to a creature, as the game makes it a rock of its own: a thing it may pick
// up, break, smash and throw as it does a rock (docs/wiki/creature/mind.md, the classes the creature's objects are of)
TEST_F(CreaturePhysicsTest, APieceKnockedOffABuildingIsARockToACreature)
{
	auto& registry = test::creature_world::World::Registry();
	const auto piece = registry.Create();
	registry.Assign<ecs::components::Transform>(piece, glm::vec3(100.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Assign<ecs::components::Fragment>(piece);
	const auto facts = ecs::systems::CreatureObjectActionSystem::KindFactsOf(piece);
	EXPECT_EQ(facts.thing, creature_object_actions::Thing::Rock);
	EXPECT_EQ(facts.rule, creature_object_actions::RuleOf(creature_object_actions::Thing::Rock));
	EXPECT_EQ(facts.holdable, creature_object_actions::Holdable(creature_object_actions::Thing::Rock));
}

// A fireball is no physics object, as the original's class says: it never flies and nothing that flies hits it, so it
// knocks nothing over; it never enters the map; and to a creature it is a thing of no kind of its own, which its hands
// never pick up (and so never throw), its feet never stomp on and its stones never aim at
// (docs/wiki/magic/fireball-and-lightning.md#fireball-magic_type-1-3-seed-2-fire)
TEST_F(CreaturePhysicsTest, AFireballIsNothingToThePhysicsOrACreature)
{
	auto& registry = test::creature_world::World::Registry();
	const auto ball = registry.Create();
	registry.Assign<ecs::components::Transform>(ball, glm::vec3(100.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Assign<ecs::components::MagicFireBall>(ball);
	ecs::systems::DynamicsSystem dynamics(std::make_unique<test::FakeDynamicsWorld>(registry));
	dynamics.SetClassHooks(std::make_unique<ecs::PhysicsGameHooks>());
	EXPECT_FALSE(dynamics.CanBecomeAPhysicsObject(ball));
	EXPECT_FALSE(dynamics.InteractsWithPhysicsObjects(ball));
	EXPECT_FALSE(dynamics.ProxyBodyIsDynamic(ball));
	EXPECT_EQ(ecs::map_cells::KindOf(ball), ecs::map_cells::InsertKind::None);
	const auto facts = ecs::systems::CreatureObjectActionSystem::KindFactsOf(ball);
	EXPECT_EQ(facts.thing, creature_object_actions::Thing::Other);
	EXPECT_EQ(facts.rule, creature_object_actions::KindRule::Never);
	EXPECT_FALSE(facts.holdable);
	EXPECT_EQ(creature_object_actions::DecidedByKind(facts, true), std::optional(false));
	EXPECT_FALSE(creature_object_actions::CanBeStoned(facts.thing, false));
	const auto stomp = creature_object_actions::StompRuleOf(facts.thing, facts.stompGround);
	EXPECT_EQ(stomp, creature_object_actions::StompRule::Never);
	EXPECT_FALSE(creature_object_actions::CanBeStompedOn({.rule = stomp}, 100.0f, 100.0f));
}

// A reward chest becomes a physics object only once it has landed, as the game's chest answers by its state: not while
// it comes down from the sky, nor once it is opened; a thing that is no chest gets no answer from it
// (docs/wiki/physics/physics.md)
TEST_F(CreaturePhysicsTest, ARewardChestCanBecomeAPhysicsObjectOnlyOnceItHasLanded)
{
	using ecs::components::Reward;
	auto& registry = test::creature_world::World::Registry();
	ecs::systems::DynamicsSystem dynamics(std::make_unique<test::FakeDynamicsWorld>(registry));
	dynamics.SetClassHooks(std::make_unique<ecs::PhysicsGameHooks>());
	const auto chest = [&registry](Reward::State state) {
		const auto entity = registry.Create();
		registry.Assign<ecs::components::Transform>(entity, glm::vec3(100.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<Reward>(entity, Reward {.state = state});
		return entity;
	};
	// falling: the game's answer is state == 1 (landed), and falling is 0, so no
	const auto falling = chest(Reward::State::Falling);
	EXPECT_EQ(ecs::object_physics::RewardChestCanBecomeAPhysicsObject(falling), std::optional(false));
	EXPECT_FALSE(dynamics.CanBecomeAPhysicsObject(falling));
	// landed: state 1, so yes
	const auto landed = chest(Reward::State::Landed);
	EXPECT_EQ(ecs::object_physics::RewardChestCanBecomeAPhysicsObject(landed), std::optional(true));
	EXPECT_TRUE(dynamics.CanBecomeAPhysicsObject(landed));
	// opened: state 2, so no
	const auto opened = chest(Reward::State::Opened);
	EXPECT_EQ(ecs::object_physics::RewardChestCanBecomeAPhysicsObject(opened), std::optional(false));
	EXPECT_FALSE(dynamics.CanBecomeAPhysicsObject(opened));
	// no Reward component: no answer, the physics' own tests decide
	const auto other = registry.Create();
	EXPECT_EQ(ecs::object_physics::RewardChestCanBecomeAPhysicsObject(other), std::nullopt);
}

// A landed reward chest is a mobile object to a creature, as the game makes it: held whole, by the test of things in
// general, and weighed by the chest's own weight whatever its size (docs/wiki/creature/hits-and-catch.md#the-catch)
TEST_F(CreaturePhysicsTest, ALandedRewardChestIsAMobileObjectToACreature)
{
	using creature_object_actions::KindRule;
	using creature_object_actions::Thing;
	auto& registry = test::creature_world::World::Registry();
	const auto chest = registry.Create();
	registry.Assign<ecs::components::Transform>(chest, glm::vec3(100.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(2.0f));
	registry.Assign<ecs::components::Reward>(chest, ecs::components::Reward {.state = ecs::components::Reward::State::Landed});
	const auto facts = ecs::systems::CreatureObjectActionSystem::KindFactsOf(chest);
	// no MobileObject component, but the chest's class is the mobile object's: that kind, not Other
	EXPECT_EQ(facts.thing, Thing::MobileObject);
	// the mobile object's rule is Whole: holdable, and left to the test of things in general (nothing decided by kind)
	EXPECT_EQ(facts.rule, KindRule::Whole);
	EXPECT_TRUE(facts.holdable);
	EXPECT_EQ(creature_object_actions::DecidedByKind(facts, true), std::nullopt);
	// the weight that test is given: the chest's own, 789, at a scale of 2 as at 1 (not 2^3 x a row's weight)
	EXPECT_EQ(ecs::reward::k_Weight, 789.0f);
}

TEST_F(CreaturePhysicsTest, ACreatureWeighsItsMassByTheSizeItIsDrawnAtAndTheShapeItIsToBecome)
{
	auto& registry = test::creature_world::World::Registry();
	const auto creature =
	    test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f), PlayerNames::PLAYER_ONE, 0.0f, 1.0f);
	const auto target = ecs::creature_pose::TargetMorph(std::as_const(registry), creature);
	EXPECT_EQ(ecs::creature_physics::Weight(std::as_const(registry), creature),
	          openblack::physics::living::CreatureMass(1.0f, target.thinFat, target.weakStrong));
	// far more than the 1000 its body weighs in the physics
	EXPECT_GT(ecs::creature_physics::Weight(std::as_const(registry), creature), 1000.0f);

	// drawn smaller than its own size, as in its pen, it weighs what it is drawn at
	registry.Get<CreatureDrawPose>(creature).size = 0.5f;
	EXPECT_EQ(ecs::creature_physics::Weight(std::as_const(registry), creature),
	          openblack::physics::living::CreatureMass(0.5f, target.thinFat, target.weakStrong));

	// fatter and stronger than its body shows yet, it weighs what it is to become
	auto& body = registry.Get<Creature>(creature);
	body.fatness = 1.0f;
	body.strength = 1.0f;
	registry.Get<CreatureMorph>(creature).shownFatness = 1.0f;
	const auto heavier = ecs::creature_pose::TargetMorph(std::as_const(registry), creature);
	EXPECT_GT(heavier.thinFat, target.thinFat);
	EXPECT_EQ(ecs::creature_physics::Weight(std::as_const(registry), creature),
	          openblack::physics::living::CreatureMass(0.5f, heavier.thinFat, heavier.weakStrong));
}

TEST_F(CreaturePhysicsTest, WeighingSomethingThatIsNotACreatureFailsClearly)
{
	auto& registry = test::creature_world::World::Registry();
	const auto thing = registry.Create();

	EXPECT_THROW((void)ecs::creature_physics::Weight(std::as_const(registry), thing), std::invalid_argument);
}

/// The class hooks of a thing whose body needs no model: the creature class's own body, an empty one
class EmptyBodyHooks final: public ecs::systems::PhysicsClassHooks
{
public:
	bool SetUpBody([[maybe_unused]] ecs::systems::DynamicsSystemInterface& dynamics, [[maybe_unused]] entt::entity object,
	               [[maybe_unused]] Body& body) override
	{
		return true;
	}
};

TEST_F(CreaturePhysicsTest, WhatACreatureThrowsAtATargetIsItsPlayersThrowWithTheCreatureAsItsThrower)
{
	auto& registry = test::creature_world::World::Registry();
	const test::RestoreService<Locator::dynamicsSystem> restoreDynamics;
	auto& dynamics =
	    Locator::dynamicsSystem::emplace<ecs::systems::DynamicsSystem>(std::make_unique<test::FakeDynamicsWorld>(registry));
	dynamics.SetClassHooks(std::make_unique<EmptyBodyHooks>());
	const auto creature = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f), PlayerNames::PLAYER_TWO);
	// a mobile object of the creature class, so that its body is the hooks' and needs no model; marked for deletion, so
	// that taking it out of the physics puts nothing back in the map's cells
	const auto thing = registry.Create();
	registry.Assign<Transform>(thing, glm::vec3(110.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Assign<MobileObject>(thing);
	registry.Assign<Creature>(thing);
	registry.Assign<Unavailable>(thing);

	CreatureObjectActionSystem::ReleaseHeld(thing, glm::vec3(120.0f, 0.0f, 90.0f), glm::vec3(30.0f, 5.0f, 0.0f), creature,
	                                        true);

	// the game hands the physics the creature as the thrower and its player's interface
	const auto* entry = dynamics.Find(thing);
	ASSERT_NE(entry, nullptr);
	EXPECT_EQ(entry->thrower, creature);
	EXPECT_EQ(entry->throwerPlayer, std::optional(PlayerNames::PLAYER_TWO));
	// not a throw from the hand
	EXPECT_EQ(entry->flags & ecs::PhysicsEntry::k_FromHand, 0u);
	dynamics.RemoveObject(thing);
}

/// A body with wind resistance, as a thrown thing's
class DraggedBodyHooks final: public ecs::systems::PhysicsClassHooks
{
public:
	bool SetUpBody([[maybe_unused]] ecs::systems::DynamicsSystemInterface& dynamics, [[maybe_unused]] entt::entity object,
	               Body& body) override
	{
		body.SetUpConstants(1.0f, {.drag = 0.5f}, true);
		return true;
	}
};

TEST_F(CreaturePhysicsTest, WhatACreatureThrowsAtAPointFliesWithNoWindResistance)
{
	auto& registry = test::creature_world::World::Registry();
	const test::RestoreService<Locator::dynamicsSystem> restoreDynamics;
	auto& dynamics =
	    Locator::dynamicsSystem::emplace<ecs::systems::DynamicsSystem>(std::make_unique<test::FakeDynamicsWorld>(registry));
	dynamics.SetClassHooks(std::make_unique<DraggedBodyHooks>());
	const auto creature = test::creature_world::World::MakeCreature(glm::vec3(100.0f, 0.0f, 100.0f), PlayerNames::PLAYER_TWO);
	const auto makeThing = [&registry]() {
		const auto thing = registry.Create();
		registry.Assign<Transform>(thing, glm::vec3(110.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<MobileObject>(thing);
		registry.Assign<Creature>(thing);
		registry.Assign<Unavailable>(thing);
		return thing;
	};
	// let go of at a target by nothing but the release, it keeps the body's wind resistance
	const auto kept = makeThing();
	CreatureObjectActionSystem::ReleaseHeld(kept, glm::vec3(120.0f, 0.0f, 90.0f), glm::vec3(30.0f, 5.0f, 0.0f), creature, true);
	ASSERT_NE(dynamics.Find(kept), nullptr);
	EXPECT_EQ(dynamics.Find(kept)->body.Drag(), 0.5f);
	dynamics.RemoveObject(kept);
	// thrown at a point from the creature's hand, it has none
	const auto thrown = makeThing();
	registry.Assign<ecs::components::CreatureHeldObject>(creature, ecs::components::CreatureHeldObject {.object = thrown});
	CreatureObjectActionSystem::ThrowHeldAtTarget(creature, glm::vec3(120.0f, 0.0f, 90.0f), glm::vec3(30.0f, 5.0f, 0.0f));
	const auto* entry = dynamics.Find(thrown);
	ASSERT_NE(entry, nullptr);
	EXPECT_EQ(entry->body.Drag(), 0.0f);
	EXPECT_FALSE(registry.AllOf<ecs::components::CreatureHeldObject>(creature));
	dynamics.RemoveObject(thrown);
}

TEST_F(CreaturePhysicsTest, WhatACreatureThrowsAtATargetIsPutDownWhereItIsWhenNoBodyCanBeMadeForIt)
{
	const auto creature = test::creature_world::World::MakeCreature();
	auto& registry = test::creature_world::World::Registry();
	const auto rock = registry.Create();
	registry.Assign<Transform>(rock, glm::vec3(110.0f, 0.0f, 100.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Assign<MobileObject>(rock, MobileObjectInfo::Ball);
	_world.teleported.clear();

	// the rock has no mesh, so the physics can make it no body
	CreatureObjectActionSystem::ReleaseHeld(rock, glm::vec3(120.0f, 0.0f, 90.0f), glm::vec3(30.0f, 5.0f, 0.0f), creature, true);

	ASSERT_EQ(_world.teleported.size(), 1u);
	EXPECT_EQ(_world.teleported.front(), rock);
	EXPECT_EQ(Locator::dynamicsSystem::value().Find(rock), nullptr);
	EXPECT_EQ(registry.Get<Transform>(rock).position, glm::vec3(120.0f, 0.0f, 90.0f));
	EXPECT_TRUE(ecs::map_cells::IsObjectInMap(rock));
}
} // namespace
