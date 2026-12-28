/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Animals as the creatures' food and targets: their worth to eat, what a creature knows of one, whether it may be picked
// up, and the mind's scans finding them. Also what frightens a creature (what it runs away from), and what it knows of a
// villager's or an abode's fire

#define LOCATOR_IMPLEMENTATIONS

#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <PackFile.h>
#include <gtest/gtest.h>

#include "Creature/CreatureDecisionTree.h"
#include "Creature/CreatureDesires.h"
#include "Creature/CreatureMindModel.h"
#include "Creature/CreatureMindTables.h"
#include "Creature/CreaturePlanActions.h"
#include "ECS/AnimalAI.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/Animal.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureObjectAction.h"
#include "ECS/Components/Life.h"
#include "ECS/Components/LivingAction.h"
#include "ECS/Components/Pot.h"
#include "ECS/Components/Spell.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/Systems/AnimalSystemInterface.h"
#include "ECS/Systems/Implementations/CreatureMindSystemDetail.h"
#include "ECS/Systems/Implementations/CreatureObjectActionSystem.h"
#include "InfoConstants.h"
#include "creature/CreatureSystemWorld.h"
#include "support/FireFakes.h"
#include "support/RestoreService.h"

using namespace openblack;
using namespace openblack::ecs::components;
using openblack::ecs::systems::CreatureObjectActionSystem;
namespace mind_detail = openblack::ecs::systems::mind_detail;
using creature_plan_actions::Target;

namespace
{
/// The animals' service as far as the mind asks it: whether an animal frightens a creature, as the test says
class FakeAnimals final: public ecs::systems::AnimalSystemInterface
{
public:
	std::function<bool(entt::entity)> frightening = [](entt::entity) { return false; };
	std::function<bool(entt::entity)> creatureCanPickUp = [](entt::entity) { return false; };
	std::function<bool(entt::entity)> creatureCanStompOn = [](entt::entity) { return false; };

	[[nodiscard]] float VisualTime() const override { return 0.0f; }
	void SetVisualTime(float /*hours*/) override {}
	void SetSpeciesDying(std::size_t /*species*/, DeathCallback /*dying*/) override {}
	[[nodiscard]] const DeathCallback* SpeciesDying(std::size_t /*species*/) const override { return nullptr; }
	void SetScale(entt::entity /*animal*/, float /*scale*/) override {}
	[[nodiscard]] float RadiusOf(entt::entity /*animal*/) const override { return 0.0f; }
	[[nodiscard]] entt::entity LeaderOf(entt::entity /*flock*/) const override { return entt::null; }
	[[nodiscard]] std::vector<entt::entity> MembersOf(entt::entity /*flock*/) const override { return {}; }
	[[nodiscard]] glm::vec2 GoalOf(entt::entity /*animal*/) const override { return glm::vec2(0.0f); }
	[[nodiscard]] float GoalHeightOf(entt::entity /*animal*/) const override { return 0.0f; }
	[[nodiscard]] bool IsFrighteningToCreature(entt::entity animal) const override { return frightening(animal); }
	[[nodiscard]] bool CanPlayerPickUp(entt::entity /*animal*/) const override { return false; }
	[[nodiscard]] bool CanBePickedUpByCreature(entt::entity animal) const override { return creatureCanPickUp(animal); }
	[[nodiscard]] bool CanBeStompedOnByCreature(entt::entity animal, float /*creatureHeight*/) const override
	{
		return creatureCanStompOn(animal);
	}
	entt::entity CreateScriptFlock(int32_t /*id*/, glm::vec2 /*position*/, glm::vec2 /*home*/, float /*reach*/,
	                               float /*flockDistance*/) override
	{
		return entt::null;
	}
	[[nodiscard]] entt::entity FindScriptFlock(int32_t /*id*/) const override { return entt::null; }
	entt::entity CreateBird(AnimalInfo /*type*/, glm::vec2 /*position*/, uint32_t /*age*/, entt::entity /*flock*/) override
	{
		return entt::null;
	}

private:
};

class CreatureAnimalFoodTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		_fires = &static_cast<test::FakeFires&>(Locator::fireSystem::emplace<test::FakeFires>());
		_animals = &static_cast<FakeAnimals&>(Locator::animalSystem::emplace<FakeAnimals>());
		auto& cow = _world.Info().animal.at(static_cast<size_t>(AnimalInfo::Cow));
		cow.foodValue = 30.0f;
		cow.playerCanPickUp = 1;
		_world.Info().animal.at(static_cast<size_t>(AnimalInfo::Lion)).playerCanPickUp = 0;
		// the mind finds food through the creatures' hands
		_hands = &static_cast<CreatureObjectActionSystem&>(
		    Locator::creatureObjectActionSystem::emplace<CreatureObjectActionSystem>());
	}

	static entt::entity MakeAnimal(AnimalInfo type, glm::vec3 position, int32_t player = -1)
	{
		auto& registry = test::creature_world::World::Registry();
		const auto entity = registry.Create();
		registry.Assign<ecs::components::Animal>(entity, ecs::components::Animal {.type = type, .age = 0, .player = player});
		registry.Assign<Transform>(entity, position, glm::mat3(1.0f), glm::vec3(1.0f));
		return entity;
	}

	static entt::entity MakeSpell(glm::vec3 position)
	{
		auto& registry = test::creature_world::World::Registry();
		const auto entity = registry.Create();
		registry.Assign<Spell>(entity).position = position;
		return entity;
	}

	// put back after the registry, which the entities may reach as they go
	const test::RestoreService<Locator::fireSystem> _restoreFires;
	const test::RestoreService<Locator::animalSystem> _restoreAnimals;
	test::creature_world::World _world;
	const test::RestoreService<Locator::creatureObjectActionSystem> _restoreHands;
	CreatureObjectActionSystem* _hands {nullptr};
	test::FakeFires* _fires {nullptr};
	FakeAnimals* _animals {nullptr};
};
} // namespace

TEST_F(CreatureAnimalFoodTest, AnAnimalIsWorthItsFoodValue)
{
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(0.0f));
	EXPECT_EQ(_hands->FoodValueOf(cow), std::optional(30.0f));
	// a kind worth nothing to eat is no food
	EXPECT_FALSE(_hands->FoodValueOf(MakeAnimal(AnimalInfo::Wolf, glm::vec3(0.0f))).has_value());
}

TEST_F(CreatureAnimalFoodTest, AnAnimalIsNotPickedUpByWhetherAHandMayHoldIt)
{
	// The creature's own test decides, against its reach and weight (creature_pick_up, test_creature_pick_up_rules),
	// not the hand's: without its species' meshes a creature has no reach, so neither a cow a hand may hold nor a lion
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	EXPECT_FALSE(_hands->CanPickUp(self, MakeAnimal(AnimalInfo::Cow, glm::vec3(0.0f))));
	EXPECT_FALSE(_hands->CanPickUp(self, MakeAnimal(AnimalInfo::Lion, glm::vec3(0.0f))));
	EXPECT_FALSE(CreatureObjectActionSystem::PickUpReach(self).has_value());
}

TEST_F(CreatureAnimalFoodTest, ABirdIsPickedUpByItsOwnTest)
{
	// whether a hand may hold doves does not count: the animal system's test of a bird does
	_world.Info().animal.at(static_cast<size_t>(AnimalInfo::Dove)).playerCanPickUp = 1;
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	const auto dove = MakeAnimal(AnimalInfo::Dove, glm::vec3(0.0f));
	EXPECT_FALSE(_hands->CanPickUp(self, dove));
	_animals->creatureCanPickUp = [dove](entt::entity animal) { return animal == dove; };
	EXPECT_TRUE(_hands->CanPickUp(self, dove));
}

TEST_F(CreatureAnimalFoodTest, WhatACreatureKnowsOfAnAnimal)
{
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	const auto wild = MakeAnimal(AnimalInfo::Cow, glm::vec3(0.0f));
	const auto mine = MakeAnimal(AnimalInfo::SpellWolf, glm::vec3(0.0f), 0);
	const auto theirs = MakeAnimal(AnimalInfo::SpellWolf, glm::vec3(0.0f), 2);
	const auto lostWolf = MakeAnimal(AnimalInfo::SpellWolf, glm::vec3(0.0f));
	// only the wolf miracle's wolves have a player: any other animal is the neutral player's, whatever it keeps
	const auto keptCow = MakeAnimal(AnimalInfo::Cow, glm::vec3(0.0f), 0);
	const auto& registry = std::as_const(test::creature_world::World::Registry());
	using creature_tree::Attribute;
	const auto belief = mind_detail::BeliefOf(registry, wild, self);
	ASSERT_TRUE(belief.has_value());
	EXPECT_EQ(belief->type, creature_tree::belief_types::k_Animal);
	EXPECT_EQ(belief->Value(Attribute::Animate), 1u);
	EXPECT_EQ(belief->Value(Attribute::HarderThanMe), 0u);
	EXPECT_EQ(belief->Value(Attribute::CreatureType), 0u);
	// nobody's, the creature's own player's, another's: another's is the same value as nobody's
	EXPECT_EQ(belief->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, mine, self)->Value(Attribute::Allegiance), 0u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, theirs, self)->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, theirs, self)->Value(Attribute::PlayerNumber), 2u);
	EXPECT_EQ(belief->Value(Attribute::PlayerNumber), 7u);
	EXPECT_EQ(belief->Value(Attribute::Origin), 0u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, keptCow, self)->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, keptCow, self)->Value(Attribute::PlayerNumber), 7u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, lostWolf, self)->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(registry, lostWolf, self)->Value(Attribute::PlayerNumber), 7u);
	// only the attributes every thing has: unlike a villager or a building, nothing of how much of its life is left
	auto& world = test::creature_world::World::Registry();
	world.Assign<Life>(wild, Life {.value = 0.1f});
	EXPECT_FALSE(mind_detail::BeliefOf(registry, wild, self)->Value(Attribute::Life).has_value());
	world.Get<Life>(wild).value = 1.0f;
	EXPECT_FALSE(mind_detail::BeliefOf(registry, wild, self)->Value(Attribute::Life).has_value());
	EXPECT_EQ(creature_tree::ToSlots(*mind_detail::BeliefOf(registry, wild, self)).size(), 7u);
}

TEST_F(CreatureAnimalFoodTest, AStompTakesALivingAnimalAndALowBird)
{
	// A stomp is done to an animal while it lives, which nothing knocks down, and to a bird by the animal system's test
	// of its height; never to another creature
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(4.0f, 0.0f, 0.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(5.0f, 0.0f, 0.0f));
	const auto dove = MakeAnimal(AnimalInfo::Dove, glm::vec3(10.0f, 0.0f, 0.0f));
	const auto crow = MakeAnimal(AnimalInfo::Crow, glm::vec3(8.0f, 0.0f, 0.0f));
	_animals->creatureCanStompOn = [dove](entt::entity animal) { return animal == dove; };
	auto& registry = test::creature_world::World::Registry();
	// alive: the fixture's species info gives a new animal no life, which is dead
	registry.Assign<Life>(cow, Life {.value = 1.0f});
	const auto& lookup = std::as_const(registry);
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::Stompable, cow, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::Destroyable, cow, self));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::Stompable, dove, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::Stompable, crow, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::Stompable, other, self));
	// among its beliefs: the other creature, the cow, the dove and the crow -> the cow and the dove, in that order
	const std::vector believed {other, cow, dove, crow};
	const auto found = mind_detail::AmongBeliefs(lookup, Target::Stompable, self, glm::vec2(0.0f), believed);
	ASSERT_EQ(found.size(), 2u);
	EXPECT_EQ(found.at(0).entity, cow);
	EXPECT_EQ(found.at(1).entity, dove);
	// a dead one is not stomped on
	registry.Get<Life>(cow).value = 0.0f;
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::Stompable, cow, self));
}

TEST_F(CreatureAnimalFoodTest, LiveFoodIsWhatTheCreatureCanEat)
{
	// The game's eating plans eat an animal they can pick up: here only a dove and a crow can be picked up (the animal
	// system's test of a bird), a cow can't (no reach without its species' meshes), whatever its food value. A crow is
	// worth no food, and is food all the same
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto dove = MakeAnimal(AnimalInfo::Dove, glm::vec3(10.0f, 0.0f, 0.0f));
	const auto crow = MakeAnimal(AnimalInfo::Crow, glm::vec3(8.0f, 0.0f, 0.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(5.0f, 0.0f, 0.0f));
	_animals->creatureCanPickUp = [dove, crow](entt::entity animal) { return animal == dove || animal == crow; };
	auto& registry = test::creature_world::World::Registry();
	const auto& lookup = std::as_const(registry);
	EXPECT_FALSE(_hands->FoodValueOf(crow).has_value());
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, dove, self));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, crow, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::LiveFood, cow, self));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::Living, cow, self));
	// the plans to eat a thing alive or after looking it over ask the thing too: one it can pick up, as the others
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::EatableToActOn, dove, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::EatableToActOn, cow, self));
	// what it has found not to be food bars those two plans from every thing of the type, and no other test (the made-up
	// dove row is of the game's type Animal, as the game's own rows are)
	_world.Info().animal.at(static_cast<size_t>(AnimalInfo::Dove)).type = ObjectType::Animal;
	auto& mind = registry.Get<CreatureMindState>(self);
	mind.learnt = creature_mind_model::Learnt {};
	mind.learnt->objectTypes.at(static_cast<size_t>(ObjectType::Animal)).notFood = 1;
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::EatableToActOn, dove, self));
	EXPECT_FALSE(mind_detail::CreatureMayEat(lookup, self, dove));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, dove, self));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::Food, dove, self));
	EXPECT_TRUE(mind_detail::CanBeEaten(lookup, self, dove));
	// a creature is never eaten
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(3.0f, 0.0f, 0.0f));
	EXPECT_FALSE(mind_detail::CanBeEaten(lookup, self, other));
}

TEST_F(CreatureAnimalFoodTest, ADeadAnimalIsFoodAsALivingOneIs)
{
	// The game's eating plans ask an animal only whether the creature can pick it up, never whether it lives: a body
	// lying dead is eaten as the living animal was
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto crow = MakeAnimal(AnimalInfo::Crow, glm::vec3(8.0f, 0.0f, 0.0f));
	_animals->creatureCanPickUp = [crow](entt::entity animal) { return animal == crow; };
	auto& registry = test::creature_world::World::Registry();
	const auto& lookup = std::as_const(registry);
	registry.Assign<Life>(crow, Life {.value = 1.0f});
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, crow, self));
	// dead: no life left, and lying in the dead state
	registry.Get<Life>(crow).value = 0.0f;
	auto& brain = registry.Assign<AnimalBrain>(crow);
	brain.status = 1;
	brain.topState = static_cast<uint8_t>(ecs::animal_ai::AnimalState::Dead);
	brain.finalState = brain.topState;
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, crow, self));
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::Food, crow, self));
	EXPECT_TRUE(mind_detail::CanBeEaten(lookup, self, crow));
	// among its beliefs, the dead crow is found (at 8 m)
	const std::vector believed {crow};
	const auto found = mind_detail::AmongBeliefs(lookup, Target::LiveFood, self, glm::vec2(0.0f), believed);
	ASSERT_EQ(found.size(), 1u);
	EXPECT_EQ(found.front().entity, crow);
}

TEST_F(CreatureAnimalFoodTest, WhatItPlansOnIsAmongItsBeliefsInTheirOrderHoweverFar)
{
	// A plan's thing is one the creature holds a belief about: in the order the beliefs are walked, at any distance,
	// never the creature itself nor a thing the action does not take
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto nearCrow = MakeAnimal(AnimalInfo::Crow, glm::vec3(8.0f, 0.0f, 0.0f));
	const auto farCrow = MakeAnimal(AnimalInfo::Crow, glm::vec3(500.0f, 0.0f, 0.0f));
	const auto unseenCrow = MakeAnimal(AnimalInfo::Crow, glm::vec3(4.0f, 0.0f, 0.0f));
	const auto refused = MakeAnimal(AnimalInfo::Crow, glm::vec3(6.0f, 0.0f, 0.0f));
	_animals->creatureCanPickUp = [refused](entt::entity animal) { return animal != refused; };
	const auto& lookup = std::as_const(test::creature_world::World::Registry());
	ASSERT_TRUE(mind_detail::Accepts(lookup, Target::LiveFood, unseenCrow, self));
	ASSERT_FALSE(mind_detail::Accepts(lookup, Target::LiveFood, refused, self));
	const std::vector believed {farCrow, self, refused, nearCrow};
	const auto found = mind_detail::AmongBeliefs(lookup, Target::LiveFood, self, glm::vec2(0.0f), believed);
	ASSERT_EQ(found.size(), 2u);
	EXPECT_EQ(found.at(0).entity, farCrow);
	EXPECT_FLOAT_EQ(found.at(0).distance, 500.0f);
	EXPECT_EQ(found.at(1).entity, nearCrow);
	EXPECT_TRUE(mind_detail::AmongBeliefs(lookup, Target::None, self, glm::vec2(0.0f), believed).empty());
}

TEST_F(CreatureAnimalFoodTest, ADeadTreeIsFoodAsTheOtherStaticsAre)
{
	// A dead tree is one of the game's mobile statics, food unless it is a toy, whatever the pick-up test says: here no
	// thing of weight can be picked up (no reach without the species' meshes), and the dead tree is food all the same
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	auto& registry = test::creature_world::World::Registry();
	const auto dead = registry.Create();
	registry.Assign<Transform>(dead, glm::vec3(6.0f, 0.0f, 0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	registry.Assign<DeadTree>(dead, DeadTree {TreeInfo::Beech});
	const auto& lookup = std::as_const(registry);
	EXPECT_FALSE(_hands->CanPickUp(self, dead));
	EXPECT_TRUE(mind_detail::CanBeEaten(lookup, self, dead));
}

TEST_F(CreatureAnimalFoodTest, OnlyMagicFoodAwayFromAStoragePitIsAPileToEatFrom)
{
	// The game's plan of eating from a pile takes a pile of magic food, here with no town near to have a pit; neither
	// another pot of food nor a pile another creature holds
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	auto& registry = test::creature_world::World::Registry();
	const auto pot = [&registry](PotInfo type, glm::vec3 at) {
		const auto entity = registry.Create();
		registry.Assign<Transform>(entity, at, glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<Pot>(entity, Pot {.amount = 2500, .maxAmount = 10000, .type = type});
		return entity;
	};
	const auto magic = pot(PotInfo::MagicFood, glm::vec3(20.0f, 0.0f, 0.0f));
	const auto plain = pot(PotInfo::FoodPile, glm::vec3(10.0f, 0.0f, 0.0f));
	const auto held = pot(PotInfo::MagicFood, glm::vec3(5.0f, 0.0f, 0.0f));
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(3.0f, 0.0f, 0.0f));
	registry.Assign<HeldByCreature>(held, HeldByCreature {.creature = other});
	const auto& lookup = std::as_const(registry);
	EXPECT_TRUE(mind_detail::Accepts(lookup, Target::FoodPile, magic, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::FoodPile, plain, self));
	EXPECT_FALSE(mind_detail::Accepts(lookup, Target::FoodPile, held, self));
	// among its beliefs: the magic pile, the plain one, the held one and the other creature -> the magic pile alone
	const std::vector believed {plain, held, other, magic};
	const auto found = mind_detail::AmongBeliefs(lookup, Target::FoodPile, self, {0.0f, 0.0f}, believed);
	ASSERT_EQ(found.size(), 1u);
	EXPECT_EQ(found.front().entity, magic);
}

TEST_F(CreatureAnimalFoodTest, TheScansFindWhatTheCreatureCanEat)
{
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto dove = MakeAnimal(AnimalInfo::Dove, glm::vec3(10.0f, 0.0f, 0.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(5.0f, 0.0f, 0.0f));
	_animals->creatureCanPickUp = [dove](entt::entity animal) { return animal == dove; };
	const auto& registry = std::as_const(test::creature_world::World::Registry());
	// the nearer cow can't be picked up here, so among its beliefs (the cow, the dove) the dove is the food found
	const std::vector believed {cow, dove};
	const auto found = mind_detail::AmongBeliefs(registry, Target::Food, self, glm::vec2(0.0f), believed);
	ASSERT_EQ(found.size(), 1u);
	EXPECT_EQ(found.front().entity, dove);
	const auto nearest = mind_detail::NearestFood(registry, self, glm::vec2(0.0f), {});
	ASSERT_TRUE(nearest.has_value());
	EXPECT_EQ(nearest->first, dove);
	EXPECT_EQ(nearest->second, glm::vec2(10.0f, 0.0f));
}

TEST_F(CreatureAnimalFoodTest, HowGoodAFoodIsToEatIsWhatItLearntOfActingOnSuchThings)
{
	// The food is what eating is done to: its hunger's act-on tree says how good it is, not the goal tree
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(5.0f, 0.0f, 0.0f));
	auto& registry = test::creature_world::World::Registry();
	auto& mind = registry.Get<CreatureMindState>(self);
	mind.desires.emplace();
	mind.learnt = creature_mind_model::Fresh(*mind.desires, 0, {});
	const auto& lookup = std::as_const(registry);
	const auto belief = mind_detail::BeliefOf(lookup, cow, self);
	ASSERT_TRUE(belief.has_value());
	creature_mind_model::Learn(*mind.learnt, creature_mind_model::TreeKind::Goal, creature_desires::Desire::Hunger,
	                           {.belief = *belief, .feedback = -1.0f}, {});
	creature_mind_model::Learn(*mind.learnt, creature_mind_model::TreeKind::ActOn, creature_desires::Desire::Hunger,
	                           {.belief = *belief, .feedback = 1.0f}, {});
	const auto hunger = static_cast<size_t>(creature_desires::Desire::Hunger);
	const auto& actOn = mind.learnt->trees.at(static_cast<size_t>(creature_mind_model::TreeKind::ActOn)).at(hunger);
	const auto& goal = mind.learnt->trees.at(static_cast<size_t>(creature_mind_model::TreeKind::Goal)).at(hunger);
	const auto usefulness = mind_detail::FoodUsefulness(lookup, mind, self, cow);
	EXPECT_EQ(usefulness, creature_tree::Usefulness(creature_tree::Evaluate(actOn, *belief)));
	EXPECT_GT(usefulness, creature_tree::Usefulness(creature_tree::Evaluate(goal, *belief)));
}

TEST_F(CreatureAnimalFoodTest, ACreatureIsFrightenedOfCreaturesSpellsAndFrighteningAnimals)
{
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(20.0f, 0.0f, 0.0f));
	const auto bat = MakeAnimal(AnimalInfo::Bat, glm::vec3(5.0f, 0.0f, 0.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(6.0f, 0.0f, 0.0f));
	const auto spell = MakeSpell(glm::vec3(7.0f, 0.0f, 0.0f));
	const auto going = MakeSpell(glm::vec3(8.0f, 0.0f, 0.0f));
	auto& registry = test::creature_world::World::Registry();
	registry.Assign<Unavailable>(going);
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager);
	registry.Assign<Transform>(villager, glm::vec3(9.0f, 0.0f, 0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
	_animals->frightening = [bat](entt::entity animal) { return animal == bat; };

	const auto& view = std::as_const(registry);
	EXPECT_TRUE(mind_detail::Accepts(view, Target::Frightening, other, self));
	EXPECT_TRUE(mind_detail::Accepts(view, Target::Frightening, spell, self));
	EXPECT_TRUE(mind_detail::Accepts(view, Target::Frightening, bat, self));
	EXPECT_FALSE(mind_detail::Accepts(view, Target::Frightening, cow, self));
	EXPECT_FALSE(mind_detail::Accepts(view, Target::Frightening, villager, self));
	EXPECT_FALSE(mind_detail::Accepts(view, Target::Frightening, self, self));
	EXPECT_FALSE(mind_detail::Accepts(view, Target::Frightening, going, self));
	// without the animals' service no animal frightens it
	Locator::animalSystem::reset();
	EXPECT_FALSE(mind_detail::Accepts(view, Target::Frightening, bat, self));
}

TEST_F(CreatureAnimalFoodTest, TheFrighteningScanOffersNoSpell)
{
	// a spell passes the test, but how one is offered to it is not known, so no scan offers one
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	const auto bat = MakeAnimal(AnimalInfo::Bat, glm::vec3(10.0f, 0.0f, 0.0f));
	const auto spell = MakeSpell(glm::vec3(0.0f, 3.0f, 4.0f));
	const auto cow = MakeAnimal(AnimalInfo::Cow, glm::vec3(1.0f, 0.0f, 0.0f));
	_animals->frightening = [bat](entt::entity animal) { return animal == bat; };
	const auto& registry = std::as_const(test::creature_world::World::Registry());

	// among its beliefs (the spell, the bat, the cow): the spell has no place in the land (no Transform, its position is
	// its own), so it is passed over; the cow does not frighten it -> the bat alone
	const std::vector believed {spell, bat, cow};
	const auto found = mind_detail::AmongBeliefs(registry, Target::Frightening, self, glm::vec2(0.0f), believed);
	ASSERT_EQ(found.size(), 1u);
	EXPECT_EQ(found.at(0).entity, bat);
	const auto anything = mind_detail::AmongBeliefs(registry, Target::Anything, self, glm::vec2(0.0f), believed);
	EXPECT_TRUE(std::ranges::none_of(anything, [spell](const mind_detail::Found& f) { return f.entity == spell; }));
}

TEST(CreatureFrightening, ACreatureRunsAwayFromWhatFrightensIt)
{
	const auto* executor = creature_plan_actions::For("RunAwayFromObject");
	ASSERT_NE(executor, nullptr);
	EXPECT_EQ(executor->target, Target::Frightening);
}

TEST(CreatureFrightening, OnFireIsZeroAndNotOnFireOne)
{
	static_assert(mind_detail::OnFireValue(true) == 0);
	static_assert(mind_detail::OnFireValue(false) == 1);
}

// A villager is its town's player's: friendly when that is the creature's own player, an enemy's otherwise, and
// nobody's without a town
TEST_F(CreatureAnimalFoodTest, ACreatureKnowsAVillagerAsItsTownsPlayers)
{
	using creature_tree::Attribute;
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	auto& registry = test::creature_world::World::Registry();
	const auto ours = registry.Create();
	registry.Assign<Town>(ours).owner = PlayerNames::PLAYER_ONE;
	const auto theirs = registry.Create();
	registry.Assign<Town>(theirs).owner = PlayerNames::PLAYER_THREE;
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager).town = ours;
	const auto& view = std::as_const(registry);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::Allegiance), 0u);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::PlayerNumber), 0u);
	registry.Get<Villager>(villager).town = theirs;
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::PlayerNumber), 2u);
	registry.Get<Villager>(villager).town = entt::null;
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::PlayerNumber), 7u);
	// a villager of no town is of no player, which is not the neutral player: another's to a creature of the neutral one
	const auto stray = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::NEUTRAL);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, stray)->Value(Attribute::Allegiance), 1u);
}

// A villager's job is the town desire that the state it is in now serves, the last value for a state that serves none;
// natural and alive, and its belief has no tribe (docs/wiki/creature/mind.md#the-attributes-a-belief-reads)
TEST_F(CreatureAnimalFoodTest, AVillagersJobIsTheTownDesireItsStateServes)
{
	using creature_tree::Attribute;
	auto& table = _world.Info().villagerStateTable;
	table.at(static_cast<size_t>(VillagerStates::Building)).field0x4 = 5;
	table.at(static_cast<size_t>(VillagerStates::MoveToPos)).field0x4 = -1;
	table.at(static_cast<size_t>(VillagerStates::DecideWhatToDo)).field0x4 = 20;
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	auto& registry = test::creature_world::World::Registry();
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager).number = VillagerNumber::Farmer;
	auto& action = registry.Assign<LivingAction>(villager, VillagerStates::Building, uint16_t {0});
	const auto& view = std::as_const(registry);
	const auto job = [&]() { return mind_detail::BeliefOf(view, villager, self)->Value(Attribute::VillagerJob); };
	EXPECT_EQ(job(), 5u);
	// the state it is in now, not the one it is on its way to
	action.states[static_cast<size_t>(LivingAction::Index::Top)] = static_cast<uint8_t>(VillagerStates::MoveToPos);
	action.states[static_cast<size_t>(LivingAction::Index::Final)] = static_cast<uint8_t>(VillagerStates::Building);
	EXPECT_EQ(job(), 16u);
	action.states[static_cast<size_t>(LivingAction::Index::Top)] = static_cast<uint8_t>(VillagerStates::DecideWhatToDo);
	EXPECT_EQ(job(), 16u);
	const auto belief = mind_detail::BeliefOf(view, villager, self);
	EXPECT_EQ(belief->Value(Attribute::Origin), 0u);
	EXPECT_EQ(belief->Value(Attribute::Animate), 1u);
	EXPECT_EQ(belief->Value(Attribute::HarderThanMe), 0u);
	EXPECT_EQ(belief->Value(Attribute::CreatureType), 0u);
	EXPECT_FALSE(belief->Value(Attribute::Tribe).has_value());
}

// What another creature carries is the object type of the thing in its hand, not the kind of belief that thing gives
// (docs/wiki/creature/mind.md#the-attributes-a-belief-reads)
TEST_F(CreatureAnimalFoodTest, AnotherCreatureCarriesTheObjectTypeOfItsThing)
{
	using creature_tree::Attribute;
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f), PlayerNames::PLAYER_ONE);
	const auto other = test::creature_world::World::MakeCreature(glm::vec3(5.0f, 0.0f, 0.0f), PlayerNames::PLAYER_TWO);
	const auto carried = test::creature_world::World::MakeCreature(glm::vec3(5.0f, 0.0f, 0.0f), PlayerNames::PLAYER_THREE);
	auto& registry = test::creature_world::World::Registry();
	const auto& view = std::as_const(registry);
	EXPECT_EQ(mind_detail::BeliefOf(view, other, self)->Value(Attribute::Carrying), creature_tree::k_CarriesNothing);
	registry.Assign<CreatureHeldObject>(other).object = carried;
	// a creature's object type, 1, where its belief is of the creature kind, 8
	EXPECT_EQ(mind_detail::BeliefOf(view, other, self)->Value(Attribute::Carrying),
	          static_cast<uint32_t>(ObjectType::Creature));
}

TEST_F(CreatureAnimalFoodTest, ACreatureKnowsWhetherAVillagerOrAnAbodeBurns)
{
	using creature_tree::Attribute;
	const auto self = test::creature_world::World::MakeCreature(glm::vec3(0.0f));
	auto& registry = test::creature_world::World::Registry();
	const auto villager = registry.Create();
	registry.Assign<Villager>(villager);
	const auto abode = registry.Create();
	registry.Assign<Abode>(abode);
	const auto& view = std::as_const(registry);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::OnFire), 1u);
	EXPECT_EQ(mind_detail::BeliefOf(view, abode, self)->Value(Attribute::OnFire), 1u);
	// a fire below the lowest combustion temperature (40) does not burn yet
	_fires->Burn(villager, 39.0f);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::OnFire), 1u);
	_fires->Burn(villager, 1000.0f);
	_fires->Burn(abode, 1000.0f);
	EXPECT_EQ(mind_detail::BeliefOf(view, villager, self)->Value(Attribute::OnFire), 0u);
	EXPECT_EQ(mind_detail::BeliefOf(view, abode, self)->Value(Attribute::OnFire), 0u);
}

// Integration test: needs the original game data (OPENBLACK_GAME_PATH); skipped without it
TEST(CreatureFrightening, OnlyFearListsRunningAwayFromAnObject)
{
	const char* game = std::getenv("OPENBLACK_GAME_PATH");
	if (game == nullptr)
	{
		GTEST_SKIP() << "OPENBLACK_GAME_PATH not set";
	}
	// Scripts/info.dat's "Info" block, either version, as InfoFile reads it (without the Locator)
	pack::PackFile pack;
	if (pack.Open(std::filesystem::path(game) / "Scripts" / "info.dat") != pack::PackResult::Success || !pack.HasBlock("Info"))
	{
		GTEST_SKIP() << "no Info block in Scripts/info.dat";
	}
	const auto& data = pack.GetBlock("Info");
	auto info = std::make_unique<InfoConstants>();
	if (data.size() == sizeof(v100::InfoConstants))
	{
		auto old = std::make_unique<v100::InfoConstants>();
		std::memcpy(old.get(), data.data(), sizeof(v100::InfoConstants));
		UpdateInfo(*info, *old);
	}
	else if (data.size() == sizeof(v120::InfoConstants))
	{
		std::memcpy(info.get(), data.data(), sizeof(v120::InfoConstants));
	}
	else
	{
		GTEST_SKIP() << "the Info block is neither version 1.0 nor 1.2: " << data.size() << " bytes";
	}
	const auto tables = creature_mind_tables::Build(*info);

	const auto names = [&tables](size_t desire) {
		std::vector<std::string> listed;
		for (const auto action : tables.desireActions.at(desire))
		{
			listed.push_back(tables.actions.at(action).name);
		}
		return listed;
	};
	const auto fear = static_cast<size_t>(creature_desires::Desire::Fear);
	EXPECT_EQ(names(fear), (std::vector<std::string> {"RunAwayFromObject", "BeFrightenedOnTheSpot", "RunHome"}));
	for (size_t d = 0; d < creature_desires::k_DesireCount; ++d)
	{
		if (d != fear)
		{
			EXPECT_EQ(std::ranges::count(names(d), std::string("RunAwayFromObject")), 0) << d;
		}
	}
	// Compassion's row of the game's table (the heal, putting out a fire with water and others) is never planned
	EXPECT_TRUE(names(static_cast<size_t>(creature_desires::Desire::Compassion)).empty());
	EXPECT_FALSE(names(static_cast<size_t>(creature_desires::Desire::Anger)).empty());
	// anger lists the fight, and the planner can choose it: the fight is among the chosen actions, not only the forced
	// ones (its life test is the planner's, CreaturePlanActions.FightingIsChosenOnlyWithLifeEnoughToFight...)
	EXPECT_EQ(std::ranges::count(names(static_cast<size_t>(creature_desires::Desire::Anger)), std::string("Fight")), 1);
	EXPECT_NE(creature_plan_actions::For("Fight"), nullptr);
}

TEST(CreaturePlanActions, ACreatureCopyingAFootballerThrowsTheBallAtTheGoalAsTheGoalieDoes)
{
	// the original's goalie's catch calls the attacker's throw-at-goal builder: both act on a footballer
	const auto* attacker = creature_plan_actions::For("AttackerThrowBallAtGoal");
	const auto* goalie = creature_plan_actions::For("GoalieCatchBall");
	ASSERT_NE(attacker, nullptr);
	ASSERT_NE(goalie, nullptr);
	EXPECT_EQ(attacker->build, goalie->build);
	EXPECT_EQ(attacker->target, creature_plan_actions::Target::Footballer);
	// the kick at the goal, which nothing in the original reaches, stays without one
	EXPECT_EQ(creature_plan_actions::For("AttackerKickBallAtGoal"), nullptr);
}

TEST(CreatureMindTables, CompassionsOwnRowIsNeverPlanned)
{
	auto info = std::make_unique<InfoConstants>();
	// the same action in the rows of compassion and of anger
	constexpr uint32_t k_Action = 5;
	const auto compassion = static_cast<size_t>(creature_desires::Desire::Compassion);
	const auto anger = static_cast<size_t>(creature_desires::Desire::Anger);
	std::memcpy(&info->creatureDesireAction1.at(compassion), &k_Action, sizeof(k_Action));
	std::memcpy(&info->creatureDesireAction1.at(anger), &k_Action, sizeof(k_Action));
	const auto tables = creature_mind_tables::Build(*info);
	EXPECT_TRUE(tables.desireActions.at(compassion).empty());
	EXPECT_EQ(tables.desireActions.at(anger), (std::vector<uint32_t> {k_Action}));
}

TEST(CreatureMindTables, EachOfATownsDesiresListsItsActionsToTheFirstEmptySlot)
{
	auto info = std::make_unique<InfoConstants>();
	// the town's desire 4: two actions, an empty slot, then one more that is never read
	const std::array<uint32_t, 4> row {7, 3, 0, 9};
	std::memcpy(&info->creatureDesireAction2.at(4), row.data(), sizeof(row));
	// the town's desire 6: an action past the table's last ends the list too
	const std::array<uint32_t, 2> past {5, 100000};
	std::memcpy(&info->creatureDesireAction2.at(6), past.data(), sizeof(past));
	const auto tables = creature_mind_tables::Build(*info);
	EXPECT_EQ(tables.townActions.at(4), (std::vector<uint32_t> {7, 3}));
	EXPECT_EQ(tables.townActions.at(6), (std::vector<uint32_t> {5}));
	EXPECT_TRUE(tables.townActions.at(0).empty());
}
