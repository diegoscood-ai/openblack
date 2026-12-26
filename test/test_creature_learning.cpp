/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <algorithm>
#include <array>
#include <bit>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include "3D/MapCoords.h"
#include "Common/GameDistance.h"
#include "Creature/CreatureDecisionTree.h"
#include "Creature/CreatureDesires.h"
#include "Creature/CreatureEating.h"
#include "Creature/CreatureGiving.h"
#include "Creature/CreatureLearning.h"
#include "Creature/CreatureMindModel.h"
#include "Creature/CreatureMindTables.h"
#include "Creature/CreaturePlanActions.h"
#include "Creature/CreaturePlanner.h"
#include "Creature/CreatureTownCompassion.h"
#include "Creature/CreatureWatching.h"
#include "Creature/PerceivedDesires.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/CreatureLocomotion.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Unavailable.h"
#include "ECS/Components/Villager.h"
#include "ECS/CreatureMimic.h"
#include "ECS/Systems/Implementations/CreatureMindSystem.h"
#include "ECS/Systems/Implementations/CreatureMindSystemDetail.h"
#include "Enums.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "creature/CreatureSystemWorld.h"
#include "support/CreatureFakes.h"
#include "support/RestoreService.h"

using namespace openblack;
using creature_desires::Desire;
using creature_tree::Attribute;
using namespace openblack::creature_perceived_desires;
using openblack::ecs::components::CreatureLearningOff;
using openblack::ecs::components::CreatureLocomotion;
using openblack::ecs::components::CreatureMindState;
using openblack::ecs::components::Transform;
using openblack::test::creature_loop_fakes::CallLog;
using openblack::test::creature_loop_fakes::FakeLeash;
using openblack::test::creature_loop_fakes::FakeMind;

namespace
{
creature_tree::Belief Thing(uint32_t type, uint32_t animate)
{
	creature_tree::Belief belief {.type = type};
	belief.Set(Attribute::Type, type);
	belief.Set(Attribute::Animate, animate);
	belief.Set(Attribute::Allegiance, 1);
	return belief;
}

constexpr uint32_t k_Villager = creature_tree::belief_types::k_Villager;
constexpr uint32_t k_Food = creature_tree::belief_types::k_Other;
const std::array k_HungerAttributes {Attribute::Allegiance, Attribute::Animate, Attribute::Type};

creature_desires::Desires TwoDesires()
{
	creature_desires::Desires desires;
	for (auto& desire : desires.desires)
	{
		desire.activated = false;
	}
	auto& hunger = desires[Desire::Hunger];
	hunger.activated = true;
	hunger.value = 0.5f;
	hunger.max = 2.0f;
	hunger.decay = 0.9f;
	hunger.increaseSeconds = 20.0f;
	hunger.sources = {{.type = 14, .value = 0.8f, .threshold = 0.5f}, {.type = 15, .value = 0.1f, .threshold = 0.5f}};
	auto& anger = desires[Desire::Anger];
	anger.activated = true;
	anger.value = 0.2f;
	anger.max = 0.8f;
	anger.increaseSeconds = 5.0f;
	return desires;
}
} // namespace

// Decision trees

TEST(CreatureDecisionTree, BucketsFeedbackByTheFirstStepWithinAQuarter)
{
	EXPECT_EQ(creature_tree::BucketOf(-1.0f), 0u);
	EXPECT_EQ(creature_tree::BucketOf(1.0f), 9u);
	EXPECT_EQ(creature_tree::BucketOf(0.0f), 4u);
	EXPECT_EQ(creature_tree::BucketOf(0.5f), 7u);
}

TEST(CreatureDecisionTree, TheLeafAThingReachesIsBelowTheRootOnceTheTreeSplits)
{
	std::vector<creature_tree::Episode> agreeing {{.belief = Thing(k_Food, 0), .feedback = 1.0f},
	                                              {.belief = Thing(k_Villager, 1), .feedback = 1.0f}};
	// Examples that agree leave the tree a single leaf: the root
	EXPECT_EQ(creature_tree::LeafOf(creature_tree::Build(agreeing, k_HungerAttributes), Thing(k_Food, 0)),
	          std::optional(creature_tree::Leaf {.node = 0}));
	std::vector<creature_tree::Episode> split {{.belief = Thing(k_Food, 0), .feedback = -1.0f},
	                                           {.belief = Thing(k_Villager, 1), .feedback = 1.0f}};
	const auto tree = creature_tree::Build(split, k_HungerAttributes);
	const auto leaf = creature_tree::LeafOf(tree, Thing(k_Villager, 1));
	ASSERT_TRUE(leaf.has_value());
	EXPECT_TRUE(leaf->BelowRoot());
	// A value out of the tested attribute's range, or no tree at all: no leaf
	EXPECT_FALSE(creature_tree::LeafOf(tree, Thing(creature_tree::belief_types::k_Tree, 2)).has_value());
	EXPECT_FALSE(creature_tree::LeafOf(creature_tree::Build({}, k_HungerAttributes), Thing(k_Food, 0)).has_value());
}

TEST(CreatureDecisionTree, EntropyOfAgreeingExamplesIsZero)
{
	const std::vector<creature_tree::Episode> same {{.belief = Thing(k_Food, 0), .feedback = 1.0f},
	                                                {.belief = Thing(k_Food, 0), .feedback = 1.0f}};
	EXPECT_FLOAT_EQ(creature_tree::Entropy(same), 0.0f);
	const std::vector<creature_tree::Episode> mixed {{.belief = Thing(k_Food, 0), .feedback = 1.0f},
	                                                 {.belief = Thing(k_Villager, 1), .feedback = -1.0f}};
	// One bit for the signs, one for the steps
	EXPECT_NEAR(creature_tree::Entropy(mixed), 1.0f, 1e-5f);
}

TEST(CreatureDecisionTree, GainPicksTheAttributeThatSeparatesFeedback)
{
	std::vector<creature_tree::Episode> episodes;
	for (int i = 0; i < 4; ++i)
	{
		episodes.push_back({.belief = Thing(k_Food, 0), .feedback = -1.0f});
		episodes.push_back({.belief = Thing(k_Villager, 1), .feedback = 1.0f});
	}
	EXPECT_GT(creature_tree::Gain(episodes, Attribute::Type), 0.0f);
	EXPECT_FLOAT_EQ(creature_tree::Gain(episodes, Attribute::Allegiance), 0.0f);
	// An example without the attribute gives no gain
	episodes.push_back({.belief = {.type = k_Food}, .feedback = 1.0f});
	EXPECT_FLOAT_EQ(creature_tree::Gain(episodes, Attribute::Type), 0.0f);
}

TEST(CreatureDecisionTree, BuildsAndEvaluates)
{
	std::vector<creature_tree::Episode> episodes {{.belief = Thing(k_Food, 0), .feedback = -1.0f},
	                                              {.belief = Thing(k_Villager, 1), .feedback = 1.0f},
	                                              {.belief = Thing(k_Food, 0), .feedback = -1.0f}};
	const auto tree = creature_tree::Build(episodes, k_HungerAttributes);
	ASSERT_FALSE(tree.nodes.empty());
	EXPECT_TRUE(tree.nodes[0].test.has_value());
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, Thing(k_Food, 0)), -1.0f);
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, Thing(k_Villager, 1)), 0.8f);
	// A thing whose values no example had is neither good nor bad
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, Thing(creature_tree::belief_types::k_Tree, 2)), 0.0f);
	EXPECT_FALSE(creature_tree::Describe(tree).empty());
}

TEST(CreatureDecisionTree, TheRootTestsOnlyWhatEveryThingHasAndAKindsBranchAlsoWhatItsKindHas)
{
	const std::array allowed {Attribute::Type, Attribute::Sex};
	const auto villager = [](uint32_t sex) {
		auto belief = Thing(k_Villager, 1);
		belief.Set(Attribute::Sex, sex);
		return belief;
	};
	// Two villagers told apart only by their sex: the root cannot test the sex, which only villagers have
	const std::vector<creature_tree::Episode> villagers {{.belief = villager(0), .feedback = -1.0f},
	                                                     {.belief = villager(1), .feedback = 1.0f}};
	const auto flat = creature_tree::Build(villagers, allowed);
	ASSERT_EQ(flat.nodes.size(), 1u);
	EXPECT_FALSE(flat.nodes[0].test.has_value());
	// Below a test of the kind, the villagers' branch can test it
	auto episodes = villagers;
	episodes.push_back({.belief = Thing(k_Food, 0), .feedback = 1.0f});
	episodes.push_back({.belief = Thing(k_Food, 0), .feedback = 1.0f});
	const auto tree = creature_tree::Build(episodes, allowed);
	ASSERT_FALSE(tree.nodes.empty());
	EXPECT_EQ(tree.nodes[0].test, std::optional(Attribute::Type));
	EXPECT_EQ(tree.nodes[0].branches, creature_tree::k_ValueRanges.at(static_cast<size_t>(Attribute::Type)));
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, villager(0)), -1.0f);
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, villager(1)), 0.8f);
}

TEST(CreatureDecisionTree, AKindWithNoExamplesTakesTheStepOfTheNodeAboveIt)
{
	const std::array allowed {Attribute::Type};
	const std::vector<creature_tree::Episode> episodes {{.belief = Thing(k_Food, 0), .feedback = 1.0f},
	                                                    {.belief = Thing(k_Villager, 1), .feedback = -1.0f}};
	const auto tree = creature_tree::Build(episodes, allowed);
	ASSERT_EQ(tree.nodes[0].test, std::optional(Attribute::Type));
	// An animal goes down the kind's branch that no example went down: the root's step, of the mean 0
	const auto animal = Thing(creature_tree::belief_types::k_Animal, 1);
	EXPECT_EQ(creature_tree::LeafOf(tree, animal), std::optional(creature_tree::Leaf {.node = 0, .emptyBranch = true}));
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, animal), creature_tree::k_Buckets.at(creature_tree::BucketOf(0.0f)));
	// A kind past the range of kinds reaches no leaf
	EXPECT_FALSE(creature_tree::LeafOf(tree, Thing(creature_tree::k_ValueRanges.at(static_cast<size_t>(Attribute::Type)), 1))
	                 .has_value());
}

TEST(CreatureDecisionTree, TheMeanFeedbackIsAddedUpFromTheNewestExample)
{
	// Oldest first, as openblack keeps them. Added up newest first, the mean is within a quarter of -0.4; added up oldest
	// first, its last bit would put it nearer -0.2 first.
	const std::vector<creature_tree::Episode> episodes {
	    {.feedback = 0.05f}, {.feedback = -1.0f}, {.feedback = 0.15f}, {.feedback = -0.3f}, {.feedback = 0.35f}};
	EXPECT_EQ(creature_tree::StepOf(creature_tree::MeanFeedback(episodes)), std::optional<size_t>(3));
	// Feedback further than a quarter from each step has none, and the node then takes the nearest end step
	EXPECT_FALSE(creature_tree::StepOf(1.3f).has_value());
	EXPECT_EQ(creature_tree::BucketOf(1.3f), 10u);
	EXPECT_EQ(creature_tree::BucketOf(-1.3f), 0u);
}

TEST(CreatureDecisionTree, EmptyTreeKnowsNothing)
{
	const auto tree = creature_tree::Build({}, k_HungerAttributes);
	EXPECT_FLOAT_EQ(creature_tree::Evaluate(tree, Thing(k_Food, 0)), 0.0f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(0.0f), 0.1f);
}

TEST(CreatureDecisionTree, UsefulnessFromUtility)
{
	// capped at an eighth, the game's 0.1 x 1.25
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(1.0f), 0.125f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(0.5f), 0.125f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(0.02f), 0.9f * 0.02f + 0.1f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(-1.0f), 0.0f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(-0.5f), 0.05f);
	// and never below nothing, nor no number
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(-2.0f), 0.0f);
	EXPECT_FLOAT_EQ(creature_tree::Usefulness(std::numeric_limits<float>::quiet_NaN()), 0.0f);
}

TEST(CreatureDecisionTree, KeepsTheFirstFifteenExamplesAndTheNewest)
{
	std::vector<creature_tree::Episode> episodes;
	for (int i = 0; i < 20; ++i)
	{
		creature_tree::AddEpisode(episodes, {.belief = Thing(k_Food, 0), .feedback = static_cast<float>(i) / 20.0f});
	}
	ASSERT_EQ(episodes.size(), creature_tree::k_MaxEpisodes);
	// the first fifteen learnt stay, in the order they came
	for (size_t i = 0; i + 1 < creature_tree::k_MaxEpisodes; ++i)
	{
		EXPECT_FLOAT_EQ(episodes.at(i).feedback, static_cast<float>(i) / 20.0f);
	}
	// and the last place holds the newest, each new example taking the place of the one before it
	EXPECT_FLOAT_EQ(episodes.back().feedback, 19.0f / 20.0f);
}

TEST(CreatureDecisionTree, SlotsFollowTheKindOfThing)
{
	EXPECT_EQ(creature_tree::SlotsFor(creature_tree::belief_types::k_Villager).size(), 11u);
	EXPECT_EQ(creature_tree::SlotsFor(creature_tree::belief_types::k_Forest).size(), 8u);
	EXPECT_EQ(creature_tree::SlotsFor(creature_tree::belief_types::k_Animal).size(), 7u);
	const std::vector<uint32_t> slots {1, 0, 1, 7, 0, 0, 6, 1, 16, 1, 0};
	const auto belief = creature_tree::FromSlots(k_Villager, slots);
	EXPECT_EQ(belief.Value(Attribute::Sex), 1u);
	EXPECT_EQ(belief.Value(Attribute::VillagerJob), 16u);
	EXPECT_EQ(creature_tree::ToSlots(belief), slots);
}

TEST(CreatureDecisionTree, BuildingsAndVillagersShowTheirLifeAndWhetherTheyAreBuilt)
{
	EXPECT_EQ(creature_tree::LifeValue(0.0f), 0u);
	EXPECT_EQ(creature_tree::LifeValue(0.2f), 0u);
	EXPECT_EQ(creature_tree::LifeValue(0.21f), 1u);
	EXPECT_EQ(creature_tree::LifeValue(1.0f), 1u);
	// the original's answers, run on its own code for an animal
	EXPECT_EQ(creature_tree::LifeValue(0.1f), 0u);
	EXPECT_EQ(creature_tree::LifeValue(0.2000001f), 1u);
	EXPECT_EQ(creature_tree::LifeValue(0.5f), 1u);
	EXPECT_EQ(creature_tree::LifeValue(std::numeric_limits<float>::quiet_NaN()), 0u);
	EXPECT_EQ(creature_tree::BeingBuiltValue(false), 0u);
	EXPECT_EQ(creature_tree::BeingBuiltValue(true), 1u);
}

TEST(CreatureDecisionTree, AThingIsTheBelieversOwnOnlyWhenItsPlayerIsTheBelieversPlayer)
{
	using creature_tree::Attribute;
	EXPECT_EQ(creature_tree::AllegianceValue(1u, 1u), 0u);
	EXPECT_EQ(creature_tree::AllegianceValue(2u, 1u), 1u);
	// a thing of no player is not the neutral player's, which is a player
	EXPECT_EQ(creature_tree::AllegianceValue(std::nullopt, 7u), 1u);
	EXPECT_EQ(creature_tree::AllegianceValue(7u, 7u), 0u);
	EXPECT_EQ(creature_tree::AllegianceValue(std::nullopt, std::nullopt), 0u);
	EXPECT_EQ(creature_tree::PlayerNumberValue(0u), 0u);
	EXPECT_EQ(creature_tree::PlayerNumberValue(3u), 3u);
	EXPECT_EQ(creature_tree::PlayerNumberValue(std::nullopt), 7u);
	EXPECT_EQ(creature_tree::PlayerNumberValue(9u), 7u);
	const auto belief =
	    creature_tree::CommonBelief(creature_tree::belief_types::k_Spell, 2u, 0u, creature_tree::k_OriginMagic, false);
	EXPECT_EQ(belief.type, creature_tree::belief_types::k_Spell);
	EXPECT_EQ(belief.Value(Attribute::Allegiance), 1u);
	EXPECT_EQ(belief.Value(Attribute::Origin), 2u);
	EXPECT_EQ(belief.Value(Attribute::Animate), 0u);
	EXPECT_EQ(belief.Value(Attribute::PlayerNumber), 2u);
	EXPECT_EQ(belief.Value(Attribute::HarderThanMe), 0u);
	EXPECT_EQ(belief.Value(Attribute::CreatureType), 0u);
	EXPECT_EQ(belief.Value(Attribute::Type), creature_tree::belief_types::k_Spell);
	// the attributes every thing has, and no other
	EXPECT_EQ(creature_tree::ToSlots(belief).size(), 7u);
	EXPECT_FALSE(belief.Value(Attribute::Life).has_value());
}

TEST(CreatureDecisionTree, AnotherCreatureIsHarderOnlyWhenTallerThanThePlayersCreature)
{
	// the original's answers, run on its own code: heights of 15 times the drawn sizes 1, 1.0000001, 0.9999999, 2 and
	// 0.5 against 15, a height that is not a number, and a player with no creature
	EXPECT_EQ(creature_tree::HarderThanMeValue(15.0f, 15.0f), 0u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(1.0000001f * 15.0f, 15.0f), 1u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(0.9999999f * 15.0f, 15.0f), 0u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(30.0f, 7.5f), 1u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(7.5f, 30.0f), 0u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(std::numeric_limits<float>::quiet_NaN(), 15.0f), 1u);
	EXPECT_EQ(creature_tree::HarderThanMeValue(30.0f, std::nullopt), 0u);
}

TEST(CreatureDecisionTree, AnotherCreaturesHeightIsInFourBandsOfTheSizeItIsDrawnAt)
{
	// the original's answers, run on its own code
	const std::array<std::pair<float, uint32_t>, 13> cases {{
	    {0.0f, 0},
	    {0.2499999f, 0},
	    {0.25f, 1},
	    {0.5f, 1},
	    {0.7499999f, 1},
	    {0.75f, 2},
	    {1.0f, 2},
	    {1.2499999f, 2},
	    {1.25f, 3},
	    {2.0f, 3},
	    {4.0f, 3},
	    {-1.0f, 0},
	    {std::numeric_limits<float>::quiet_NaN(), 0},
	}};
	for (const auto& [size, value] : cases)
	{
		EXPECT_EQ(creature_tree::CreatureHeightValue(size), value) << size;
	}
}

TEST(CreatureDecisionTree, AForestIsSmallUnderTenTreesMiddleSizedUnderTwentyElseBig)
{
	EXPECT_EQ(creature_tree::ForestSize(0), 0u);
	EXPECT_EQ(creature_tree::ForestSize(9), 0u);
	EXPECT_EQ(creature_tree::ForestSize(10), 1u);
	EXPECT_EQ(creature_tree::ForestSize(19), 1u);
	EXPECT_EQ(creature_tree::ForestSize(20), 2u);
}

TEST(CreatureDecisionTree, AnotherCreatureShowsItsDesireItsMiraclesAndWhatItCarries)
{
	EXPECT_EQ(creature_tree::DominantDesireValue(16), 16u);
	EXPECT_EQ(creature_tree::DominantDesireValue(40), 40u);
	EXPECT_EQ(creature_tree::DominantDesireValue(41), 40u);
	EXPECT_EQ(creature_tree::SpellKnowledgeValue(0), 0u);
	EXPECT_EQ(creature_tree::SpellKnowledgeValue(5), 5u);
	EXPECT_EQ(creature_tree::SpellKnowledgeValue(50), 42u);
	EXPECT_EQ(creature_tree::CarryingValue(std::nullopt), creature_tree::k_CarriesNothing);
	EXPECT_EQ(creature_tree::CarryingValue(2), 2u);
	EXPECT_EQ(creature_tree::CarryingValue(45), 44u);
}

// The planner

// The thing to use is the first worth most of those that pass the search's tests, each worth the usefulness of a
// thing used times its distance's priority, kept to 0..1; one worth nothing is never taken
// A plan about a whole thing that takes its part first takes the first part most useful to act on of those that suit
// the desire, whatever the action, a part of no use never
TEST(CreaturePlanner, ThePartBeforeTheActionIsTheFirstMostUsefulThatSuits)
{
	using creature_planner::PartCandidate;
	const std::array<PartCandidate, 4> parts {
	    PartCandidate {.id = 1, .suits = true, .usefulness = 0.4f},
	    PartCandidate {.id = 2, .suits = false, .usefulness = 0.9f},
	    PartCandidate {.id = 3, .suits = true, .usefulness = 0.6f},
	    PartCandidate {.id = 4, .suits = true, .usefulness = 0.6f},
	};
	EXPECT_EQ(creature_planner::PartBeforeAction(parts), std::optional<uint32_t>(3));
	const std::array<PartCandidate, 2> useless {
	    PartCandidate {.id = 5, .suits = true, .usefulness = 0.0f},
	    PartCandidate {.id = 6, .suits = false, .usefulness = 1.0f},
	};
	EXPECT_FALSE(creature_planner::PartBeforeAction(useless).has_value());
	EXPECT_FALSE(creature_planner::PartBeforeAction({}).has_value());
}

// A hungry creature leaves a town's thing alone only when compassion for the town is worth strictly more than 0.1
TEST(CreaturePlanner, AHungryCreatureLeavesAThingOfATownItIsFondOf)
{
	EXPECT_FALSE(creature_planner::HungerSparesTownThing(0.0f));
	EXPECT_FALSE(creature_planner::HungerSparesTownThing(creature_planner::k_FondOfTownForHunger));
	EXPECT_TRUE(creature_planner::HungerSparesTownThing(0.11f));
	EXPECT_TRUE(creature_planner::HungerSparesTownThing(1.0f));
}

TEST(CreaturePlanner, TheThingToUseIsTheFirstWorthMostOfThoseThatPass)
{
	using creature_planner::UseCandidate;
	constexpr float k_Usefulness = 0.1f;
	// the nearer one that fails its tests is passed over; of two worth the same the first is taken
	const std::array<UseCandidate, 4> mixed {
	    UseCandidate {.id = 1, .passes = true, .distancePriority = 0.5f},
	    UseCandidate {.id = 2, .passes = false, .distancePriority = 0.9f},
	    UseCandidate {.id = 3, .passes = true, .distancePriority = 0.5f},
	    UseCandidate {.id = 4, .passes = true, .distancePriority = 0.4f},
	};
	EXPECT_EQ(creature_planner::BestToUse(mixed, k_Usefulness), std::optional<uint32_t>(1));
	// one too far to count, or failing, is none
	const std::array<UseCandidate, 2> none {
	    UseCandidate {.id = 5, .passes = true, .distancePriority = 0.0f},
	    UseCandidate {.id = 6, .passes = false, .distancePriority = 1.0f},
	};
	EXPECT_FALSE(creature_planner::BestToUse(none, k_Usefulness).has_value());
	EXPECT_FALSE(creature_planner::BestToUse({}, k_Usefulness).has_value());
	// worth more than 1 at most 1, so a later one worth as much does not replace it
	const std::array<UseCandidate, 2> capped {
	    UseCandidate {.id = 7, .passes = true, .distancePriority = 20.0f},
	    UseCandidate {.id = 8, .passes = true, .distancePriority = 30.0f},
	};
	EXPECT_EQ(creature_planner::BestToUse(capped, k_Usefulness), std::optional<uint32_t>(7));
}

// The actions that use a thing are one list: each row of the tables says so exactly when NeedsInstrument does, 37 of
// them, the town's tree waterings among them
// The desires whose plan about a whole thing takes the part before the action: every desire but seven, anger among them,
// impress and compassion not
TEST(CreatureMindTables, AllButSevenDesiresTakeTheirPartBeforeTheirAction)
{
	const auto info = std::make_unique<InfoConstants>();
	const auto tables = creature_mind_tables::Build(*info);
	size_t count = 0;
	for (const auto& rules : tables.rules)
	{
		count += rules.partBeforeAction ? 1u : 0u;
	}
	EXPECT_EQ(count, 33u);
	EXPECT_TRUE(tables.rules.at(static_cast<size_t>(creature_desires::Desire::Anger)).partBeforeAction);
	EXPECT_FALSE(tables.rules.at(static_cast<size_t>(creature_desires::Desire::Impress)).partBeforeAction);
	EXPECT_FALSE(tables.rules.at(static_cast<size_t>(creature_desires::Desire::Compassion)).partBeforeAction);
}

TEST(CreatureMindTables, TheActionsThatUseAThingAreOneList)
{
	const auto info = std::make_unique<InfoConstants>();
	const auto tables = creature_mind_tables::Build(*info);
	size_t count = 0;
	for (uint32_t row = 0; row < tables.actions.size(); ++row)
	{
		EXPECT_EQ(tables.actions[row].needsObjectToUse, creature_mind_tables::NeedsInstrument(row)) << row;
		count += tables.actions[row].needsObjectToUse ? 1u : 0u;
	}
	EXPECT_EQ(count, 37u);
	EXPECT_TRUE(creature_mind_tables::NeedsInstrument(326));
	EXPECT_TRUE(creature_mind_tables::NeedsInstrument(327));
}

TEST(CreaturePlanner, DistancePriority)
{
	EXPECT_FLOAT_EQ(creature_planner::DistancePriority(true, 500.0f, 0.4f), 1.6f);
	EXPECT_FLOAT_EQ(creature_planner::DistancePriority(false, 0.0f, 0.4f), 1.0f);
	EXPECT_FLOAT_EQ(creature_planner::DistancePriority(false, 100.0f, 0.4f), 0.8f);
	EXPECT_FLOAT_EQ(creature_planner::DistancePriority(false, 900.0f, 0.4f), 0.6f);
}

// A thing is weighed from where the creature believes it to be, to the creature itself or, while its leash is tied, to
// what the leash is tied to
TEST(CreaturePlanner, AThingsDistanceIsFromWhereItIsBelievedToTheCreatureOrItsLeashsPost)
{
	const auto believed = map_coords::FromMetres(glm::vec2(100.0f, 0.0f));
	const auto self = map_coords::FromMetres(glm::vec2(0.0f, 0.0f));
	const auto post = map_coords::FromMetres(glm::vec2(100.0f, 40.0f));
	// the game's own distance, an approximation (100 metres along one axis measure a little over 100)
	EXPECT_EQ(creature_planner::DistanceFromBelief(believed, self, std::nullopt),
	          game_math::GetDistanceInMetres(believed, self));
	EXPECT_EQ(creature_planner::DistanceFromBelief(believed, self, post), game_math::GetDistanceInMetres(believed, post));
	EXPECT_NEAR(creature_planner::DistanceFromBelief(believed, self, std::nullopt), 100.0f, 0.1f);
	EXPECT_NEAR(creature_planner::DistanceFromBelief(believed, self, post), 40.0f, 0.1f);
}

TEST(CreaturePlanner, ActionPriorityAndNovelty)
{
	EXPECT_FLOAT_EQ(creature_planner::ActionPriority(-1.0f), 0.5f);
	EXPECT_FLOAT_EQ(creature_planner::ActionPriority(1.0f), 0.505f);
	EXPECT_FLOAT_EQ(creature_planner::ActionPriority(1.0f, true), 0.0f);
	EXPECT_FLOAT_EQ(creature_planner::Novelty(0, false), 0.0f);
	EXPECT_FLOAT_EQ(creature_planner::Novelty(36000, false), 0.01f);
	EXPECT_FLOAT_EQ(creature_planner::Novelty(900, false), 0.01f);
	EXPECT_NEAR(creature_planner::Novelty(36000, true), 0.01f, 1e-6f);
	EXPECT_NEAR(creature_planner::Novelty(900, true), 4.0f * 0.025f * 0.025f, 1e-6f);
}

TEST(CreaturePlanner, PriorityAndSwitching)
{
	EXPECT_FLOAT_EQ(creature_planner::Priority(1.0f, std::nullopt, 0.5f, 0.1f, std::nullopt), 1.0f);
	EXPECT_FLOAT_EQ(creature_planner::Priority(1.0f, 1.0f, 0.5f, 0.1f, std::nullopt), 10.0f);
	// The action's priority is capped, not floored: an action worth nothing gives a plan worth nothing
	EXPECT_FLOAT_EQ(creature_planner::Priority(1.0f, std::nullopt, 0.0f, 0.1f, std::nullopt), 0.0f);
	EXPECT_TRUE(creature_planner::ShouldSwitch(21.0f, 10.0f));
	EXPECT_FALSE(creature_planner::ShouldSwitch(20.0f, 10.0f));
	EXPECT_TRUE(creature_planner::ShouldSwitch(1.0f, 0.0f));
}

// A turn with no agenda makes the kept plan worth nothing, so a plan it beat before is chosen next
TEST(CreaturePlanner, AKeptPlanWithNoAgendaIsWorthNothing)
{
	creature_planner::PlannerState state;
	state.best.at(static_cast<size_t>(Desire::Hunger)) = creature_planner::Plan {.desire = Desire::Hunger, .priority = 15.0f};
	state.current = creature_planner::Plan {.desire = Desire::Impress, .priority = 10.0f};
	EXPECT_FALSE(creature_planner::Choose(state).has_value());
	creature_planner::NoPlanRuns(state);
	ASSERT_TRUE(state.current.has_value());
	EXPECT_EQ(state.current->priority, 0.0f);
	const auto chosen = creature_planner::Choose(state);
	ASSERT_TRUE(chosen.has_value());
	EXPECT_EQ(chosen->desire, Desire::Hunger);
	// with no plan kept there is nothing to change
	state.current.reset();
	creature_planner::NoPlanRuns(state);
	EXPECT_FALSE(state.current.has_value());
}

TEST(CreaturePlanner, BestDesireOnOneThing)
{
	// The score of a desire is compared with the usefulness of the best desire before it, without its strength
	const std::vector<creature_planner::DesireOnThing> desires {
	    {.desire = Desire::Compassion, .strength = 0.5f, .usefulness = 0.08f},
	    {.desire = Desire::Anger, .strength = 1.0f, .usefulness = 0.09f},
	    {.desire = Desire::BeFriends, .strength = 0.9f, .usefulness = 0.095f},
	};
	EXPECT_EQ(creature_planner::BestDesireOnThing(desires, true), Desire::Anger);
	// No score more than zero: no desire
	const std::vector<creature_planner::DesireOnThing> none {{.desire = Desire::Anger, .strength = 0.0f, .usefulness = 0.1f}};
	EXPECT_FALSE(creature_planner::BestDesireOnThing(none, true).has_value());
	// Anger at a thing of its own player's scores nothing, the other desires as they are
	const std::vector<creature_planner::DesireOnThing> own {
	    {.desire = Desire::BeFriends, .strength = 0.2f, .usefulness = 0.1f, .ownPlayers = true},
	    {.desire = Desire::Anger, .strength = 1.0f, .usefulness = 0.9f, .ownPlayers = true},
	};
	EXPECT_EQ(creature_planner::BestDesireOnThing(own, true), Desire::BeFriends);
	EXPECT_FALSE(creature_planner::BestDesireOnThing(std::span(own).subspan(1), true).has_value());
	// Once its anger no longer spares its own player's things, anger at one scores as any other desire
	EXPECT_EQ(creature_planner::BestDesireOnThing(own, false), Desire::Anger);
}

TEST(CreaturePlanner, GoalUsefulnessTakesWhatWasLearntUnlessATestRulesTheThingOut)
{
	using creature_planner::GoalFacts;
	using creature_planner::GoalUsefulness;
	// A town whose abodes or people it believes in is worth what it learnt of it
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Compassion, {.searchesForGoal = true, .partsBelieved = 2}, 0.35f), 0.35f);
	// A town with none of its parts believed in is worth nothing to a desire that looks for a goal, but a creature is
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Compassion, {.searchesForGoal = true}, 0.35f), 0.0f);
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::BeFriends, {.searchesForGoal = true, .isCreature = true}, 0.35f), 0.35f);
	// A desire that looks for no goal does not ask for the parts
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Hunger, {}, 0.35f), 0.35f);
	// Its leash tied to what belongs to something else, or the thing beyond the area it is kept within: nothing
	const GoalFacts tied {.searchesForGoal = true, .partsBelieved = 1, .leashTiedElsewhere = true};
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Compassion, tied, 0.35f), 0.0f);
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Hunger, {.beyondKeptArea = true}, 0.35f), 0.0f);
	// Anger at a friend is worth nothing; every other desire about a friend is as learnt
	const GoalFacts aFriend {.searchesForGoal = true, .isCreature = true, .aFriend = true};
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::Anger, aFriend, 0.35f), 0.0f);
	EXPECT_FLOAT_EQ(GoalUsefulness(Desire::BeFriends, aFriend, 0.35f), 0.35f);
}

// The plan's priority to the bit, as openblack works it out today, so that each change to it shows its own numbers
TEST(CreaturePlanner, PlanPriorityToTheBit)
{
	// At most a hundredth of the action's priority counts, and the product goes action, object, desire with goal, scale,
	// instrument
	EXPECT_EQ(creature_planner::Priority(1.0f, 0.1f, 0.5f, 0.1f, std::nullopt), 1.0f);
	EXPECT_EQ(creature_planner::Priority(0.75f, 0.3f, 0.5025f, 0.1f, std::nullopt), 0x1.200002p+1f);
	EXPECT_EQ(creature_planner::Priority(0.4954351f, 0.44949105f, 0.007887233f, 0.1f, 0.65159297f), 0x1.6e3bfp+3f);
	// Beyond the farthest a goal counts, the whole weight is taken off
	EXPECT_EQ(creature_planner::DistancePriority(false, 250.0f, 0.091f), 1.0f - 0.091f);
	// and a distance that is no number counts as within it, so the priority is no number either
	const auto unknown = creature_planner::DistancePriority(false, std::numeric_limits<float>::quiet_NaN(), 0.091f);
	EXPECT_NE(unknown, unknown);
	// The game's distance in metres, through the map's fixed point and its table root, is a little short of the exact
	// one, and so is the priority
	EXPECT_FLOAT_EQ(creature_planner::DistancePriority(
	                    false, game_math::GetDistanceInMetres(glm::vec2(0.0f), glm::vec2(100.0f, 0.0f)), 0.4f),
	                0.7999512f);
	EXPECT_EQ(creature_planner::DistancePriority(false, 100.0f, 0.4f), 0x1.99999ap-1f);

	// A desire that doesn't look for a goal counts it as a thing nothing is known about, done to it or not
	const std::vector<creature_planner::ObjectCandidate> nearby {
	    {.id = 1, .distance = 100.0f, .usefulness = 0.4f, .goalUsefulness = 0.4f}};
	const std::vector<creature_planner::ActionCandidate> doneToIt {
	    {.action = 12, .needsObject = true, .opinion = -1.0f, .turnsSinceDone = 0}};
	const auto toIt = creature_planner::PlanDesire(Desire::Hunger, 1.0f, nearby, 0.4f, doneToIt);
	ASSERT_TRUE(toIt.has_value());
	EXPECT_EQ(toIt->object, 1u);
	EXPECT_EQ(toIt->goalUsefulness, 0.1f);
	EXPECT_EQ(toIt->priority, 1.0f);
	const std::vector<creature_planner::ActionCandidate> notToIt {{.action = 12, .opinion = -1.0f, .turnsSinceDone = 0}};
	const auto alone = creature_planner::PlanDesire(Desire::Hunger, 1.0f, nearby, 0.4f, notToIt);
	ASSERT_TRUE(alone.has_value());
	EXPECT_FALSE(alone->object.has_value());
	EXPECT_EQ(alone->priority, 1.0f);
	// and takes a thing worth nothing
	const std::vector<creature_planner::ObjectCandidate> useless {
	    {.id = 1, .distance = 100.0f, .usefulness = 0.0f, .goalUsefulness = 0.0f}};
	const auto toNothing = creature_planner::PlanDesire(Desire::Hunger, 1.0f, useless, 0.4f, doneToIt);
	ASSERT_TRUE(toNothing.has_value());
	EXPECT_EQ(toNothing->object, 1u);
	EXPECT_EQ(toNothing->priority, 1.0f);

	// One that looks for its goal counts it for its worth for the distance, whatever the action
	const creature_planner::GoalSearch searches {.searches = true};
	const auto sought = creature_planner::PlanDesire(Desire::Impress, 1.0f, nearby, 0.4f, doneToIt, searches);
	ASSERT_TRUE(sought.has_value());
	EXPECT_EQ(sought->object, 1u);
	EXPECT_EQ(sought->goalUsefulness, 0x1.47ae16p-2f);
	EXPECT_EQ(sought->priority, 0x1.99999ep+1f);
	EXPECT_EQ(creature_planner::PlanDesire(Desire::Impress, 1.0f, nearby, 0.4f, notToIt, searches)->priority, 0x1.99999ep+1f);
	// and has no plan without a goal worth more than nothing
	EXPECT_FALSE(creature_planner::PlanDesire(Desire::Impress, 1.0f, useless, 0.4f, doneToIt, searches).has_value());
	EXPECT_FALSE(creature_planner::PlanDesire(Desire::Impress, 1.0f, {}, 0.4f, notToIt, searches).has_value());
	// A goal that is itself what the plan is done to counts for how useful it is to act on too
	const creature_planner::GoalSearch actsOnIt {.searches = true, .actsOnGoal = true};
	EXPECT_EQ(creature_planner::PlanDesire(Desire::Anger, 1.0f, nearby, 0.4f, doneToIt, actsOnIt)->priority, 0x1.99999ep+3f);
	// The goal is chosen and counted by its usefulness as a goal, the thing acted on by its usefulness to act on: half as
	// useful to act on, the plan on it is half as pressing, its goal the same
	const std::vector<creature_planner::ObjectCandidate> lessToActOn {
	    {.id = 1, .distance = 100.0f, .usefulness = 0.2f, .goalUsefulness = 0.4f}};
	const auto onIt = creature_planner::PlanDesire(Desire::Anger, 1.0f, nearby, 0.4f, doneToIt, actsOnIt);
	const auto onLess = creature_planner::PlanDesire(Desire::Anger, 1.0f, lessToActOn, 0.4f, doneToIt, actsOnIt);
	ASSERT_TRUE(onIt.has_value());
	ASSERT_TRUE(onLess.has_value());
	EXPECT_EQ(onLess->goalUsefulness, onIt->goalUsefulness);
	EXPECT_EQ(onLess->priority * 2.0f, onIt->priority);
	const std::vector<creature_planner::ObjectCandidate> noGoal {
	    {.id = 1, .distance = 100.0f, .usefulness = 0.4f, .goalUsefulness = 0.0f}};
	EXPECT_FALSE(creature_planner::PlanDesire(Desire::Anger, 1.0f, noGoal, 0.4f, doneToIt, actsOnIt).has_value());
	// A goal found beforehand counts for its own worth
	const creature_planner::GoalSearch found {.searches = true, .foundWorth = 0.25f};
	EXPECT_EQ(creature_planner::PlanDesire(Desire::Compassion, 1.0f, nearby, 0.4f, doneToIt, found)->priority, 0x1.400002p+1f);
}

TEST(CreaturePlanner, PlansTheMostUsefulGoal)
{
	const std::vector<creature_planner::ObjectCandidate> objects {
	    {.id = 1, .distance = 10.0f, .goalUsefulness = 0.0f},
	    {.id = 2, .distance = 150.0f, .goalUsefulness = 0.82f},
	};
	const std::vector<creature_planner::ActionCandidate> actions {{.action = 12, .needsObject = true}};
	const creature_planner::GoalSearch searches {.searches = true};
	const auto plan = creature_planner::PlanDesire(Desire::Impress, 1.0f, objects, 0.05f, actions, searches);
	ASSERT_TRUE(plan.has_value());
	EXPECT_EQ(plan->object, 2u);
	EXPECT_EQ(plan->goalUsefulness, 0x1.941892p-1f);
	// Without anything learnt the nearer wins
	const std::vector<creature_planner::ObjectCandidate> unknown {
	    {.id = 1, .distance = 10.0f},
	    {.id = 2, .distance = 150.0f},
	};
	EXPECT_EQ(creature_planner::PlanDesire(Desire::Hunger, 1.0f, unknown, 0.05f, actions)->object, 1u);
	// An action that needs a goal can't be planned without one
	EXPECT_FALSE(creature_planner::PlanDesire(Desire::Hunger, 1.0f, {}, 0.05f, actions).has_value());
}

TEST(CreaturePlanner, WithoutAGoalTheActionComesFirstThenTheMostUsefulThing)
{
	constexpr float k_Weight = 0.4f;
	const std::vector<creature_planner::ObjectCandidate> things {
	    {.id = 1, .distance = 5.0f, .usefulness = 0.05f},
	    {.id = 2, .distance = 300.0f, .usefulness = 0.12f},
	    {.id = 3, .distance = 10.0f, .usefulness = 0.1f},
	};
	const creature_planner::ActionCandidate liked {.action = 7, .needsObject = true, .opinion = 1.0f, .turnsSinceDone = 0};
	const creature_planner::ActionCandidate disliked {.action = 8, .needsObject = true, .opinion = -1.0f, .turnsSinceDone = 0};
	// The most wanted action has nothing to be done to, so the next is taken, done to the thing most useful to act on
	// for the distance, the first of equals; what it is done to counts for that usefulness
	const std::vector<creature_planner::ActionChoice> choices {{.action = disliked, .objects = things},
	                                                           {.action = liked, .objects = {}}};
	const auto plan = creature_planner::PlanWithoutGoal(Desire::Hunger, 1.0f, choices, k_Weight);
	ASSERT_TRUE(plan.has_value());
	EXPECT_EQ(plan->action, 8u);
	EXPECT_EQ(plan->object, 3u);
	EXPECT_EQ(plan->objectUsefulness, 0x1.916874p-4f);
	EXPECT_EQ(plan->priority, 0x1.f5c29p-1f);
	// The desire's factor for a thing counts too: play takes the far toy, at three times its worth
	auto withToy = things;
	withToy.at(1).actOnFactor = 3.0f;
	const std::vector<creature_planner::ActionChoice> playing {{.action = disliked, .objects = withToy}};
	const auto played = creature_planner::PlanWithoutGoal(Desire::Play, 1.0f, playing, k_Weight);
	ASSERT_TRUE(played.has_value());
	EXPECT_EQ(played->object, 2u);
	EXPECT_EQ(played->priority, 0x1.147ae4p+1f);
	// Of actions as wanted, the later one in the list
	const std::vector<creature_planner::ActionChoice> equals {
	    {.action = liked, .objects = things},
	    {.action = {.action = 9, .needsObject = true, .opinion = 1.0f, .turnsSinceDone = 0}, .objects = things}};
	EXPECT_EQ(creature_planner::PlanWithoutGoal(Desire::Hunger, 1.0f, equals, k_Weight)->action, 9u);
	// An action done to nothing counts what it is done to as a thing nothing is known about
	const std::vector<creature_planner::ActionChoice> alone {
	    {.action = {.action = 10, .opinion = -1.0f, .turnsSinceDone = 0}, .objects = {}}};
	const auto byItself = creature_planner::PlanWithoutGoal(Desire::Rest, 1.0f, alone, k_Weight);
	ASSERT_TRUE(byItself.has_value());
	EXPECT_FALSE(byItself->object.has_value());
	EXPECT_EQ(byItself->priority, 1.0f);
	// Given the creature, an action done to no thing is done to the creature itself, worth the same
	const auto toItself = creature_planner::PlanWithoutGoal(Desire::Rest, 1.0f, alone, k_Weight, 42u);
	ASSERT_TRUE(toItself.has_value());
	EXPECT_EQ(toItself->object, 42u);
	EXPECT_EQ(toItself->priority, 1.0f);
	// An action done to a thing still takes the thing, not the creature
	EXPECT_EQ(creature_planner::PlanWithoutGoal(Desire::Hunger, 1.0f, choices, k_Weight, 42u)->object, 3u);
	// Nothing worth more than nothing, or out of reach, to do any action to: no plan
	const std::vector<creature_planner::ObjectCandidate> worthless {{.id = 1, .usefulness = 0.0f},
	                                                                {.id = 2, .usefulness = 0.1f, .outOfReach = true}};
	const std::vector<creature_planner::ActionChoice> nothing {{.action = liked, .objects = worthless},
	                                                           {.action = disliked, .objects = worthless}};
	EXPECT_FALSE(creature_planner::PlanWithoutGoal(Desire::Hunger, 1.0f, nothing, k_Weight).has_value());
}

// The numbers are the original's own, run for each case
TEST(CreaturePlanner, AThingIsWorthActingOnForItsUsefulnessTheDistanceAndTheDesiresFactor)
{
	using creature_planner::ActOnFacts;
	const auto worth = [](Desire desire, float usefulness, float distance, float weight, const ActOnFacts& facts = {},
	                      bool held = false, std::optional<float> keptWithin = std::nullopt, bool templePart = false) {
		const creature_planner::ObjectCandidate thing {
		    .distance = distance,
		    .held = held,
		    .usefulness = usefulness,
		    .outOfReach = creature_planner::BeyondKeptArea(desire, keptWithin, distance, templePart),
		    .actOnFactor = creature_planner::ActOnFactor(desire, facts),
		};
		return std::bit_cast<uint32_t>(creature_planner::ActOnUsefulness(thing, weight));
	};
	// The usefulness for the distance, the whole weight off beyond 200 away, 1.6 for a thing held, each product
	// rounded to a float
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 100.0f, 0.4f), 0x3EF5C290u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 300.0f, 0.4f), 0x3EB851ECu);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 200.0f, 0.4f), 0x3EB851ECu);
	EXPECT_EQ(worth(Desire::Hunger, 0.3f, 37.3f, 0.091f), 0x3E96FE42u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 100.0f, 0.4f, {}, true), 0x3F75C290u);
	EXPECT_EQ(worth(Desire::Anger, 0.0f, 10.0f, 0.091f), 0u);
	const auto unknown =
	    std::bit_cast<float>(worth(Desire::Anger, 0.3f, std::numeric_limits<float>::quiet_NaN(), 0.091f, {}, false, 50.0f));
	EXPECT_NE(unknown, unknown);
	// Kept within an area: nothing beyond its radius, held or not; the radius itself is within
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 100.0f, 0.4f, {}, false, 50.0f), 0u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 100.0f, 0.4f, {}, true, 50.0f), 0u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 50.0f, 0.4f, {}, false, 50.0f), 0x3F0A3D71u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 40.0f, 0.4f, {}, false, 50.0f), 0x3F0D4FE0u);
	// but hanging around at home, a part of the temple beyond it still counts
	EXPECT_EQ(worth(Desire::HangAroundAtHome, 0.6f, 100.0f, 0.4f, {}, false, 50.0f, true), 0x3EF5C290u);
	EXPECT_EQ(worth(Desire::HangAroundAtHome, 0.6f, 100.0f, 0.4f, {}, false, 50.0f), 0u);
	EXPECT_EQ(worth(Desire::Hunger, 0.6f, 100.0f, 0.4f, {}, false, 50.0f, true), 0u);
	// Play: a villager playing football five times, a toy three times
	EXPECT_EQ(worth(Desire::Play, 0.3f, 37.3f, 0.091f), 0x3E96FE42u);
	EXPECT_EQ(worth(Desire::Play, 0.3f, 37.3f, 0.091f, {.toy = true}), 0x3F627D63u);
	EXPECT_EQ(worth(Desire::Play, 0.3f, 37.3f, 0.091f, {.playingFootball = true}), 0x3FBCBDD2u);
	EXPECT_EQ(worth(Desire::Play, 0.3f, 37.3f, 0.091f, {.playingFootball = true, .toy = true}), 0x3FBCBDD2u);
	EXPECT_EQ(worth(Desire::Play, 0.3f, 37.3f, 0.091f, {.doingSomethingNew = true}), 0x3E96FE42u);
	// Curiosity: something new to it five times, a kind it has looked over a hundredth, unless something new is going on
	EXPECT_EQ(worth(Desire::Curiosity, 0.3f, 37.3f, 0.091f), 0x3E96FE42u);
	EXPECT_EQ(worth(Desire::Curiosity, 0.3f, 37.3f, 0.091f, {.doingSomethingNew = true}), 0x3FBCBDD2u);
	EXPECT_EQ(worth(Desire::Curiosity, 0.3f, 37.3f, 0.091f, {.kindLookedOver = true}), 0x3B414573u);
	EXPECT_EQ(worth(Desire::Curiosity, 0.3f, 37.3f, 0.091f, {.doingSomethingNew = true, .kindLookedOver = true}), 0x3FBCBDD2u);
	EXPECT_EQ(worth(Desire::Curiosity, 0.3f, 37.3f, 0.091f, {.playingFootball = true, .toy = true}), 0x3E96FE42u);
	// Any other desire takes every thing as it is
	const ActOnFacts everything {.playingFootball = true, .toy = true, .doingSomethingNew = true, .kindLookedOver = true};
	EXPECT_EQ(worth(Desire::Compassion, 0.3f, 37.3f, 0.091f, everything), 0x3E96FE42u);
}

// A gift is the thing the creature holds, weighed for each desire as a thing to act on; the numbers are the original's
TEST(CreaturePlanner, AGiftIsWeighedByHowUsefulTheThingItHoldsIsToActOn)
{
	using creature_planner::ActOnFacts;
	const auto held = [](Desire desire, float usefulness, const ActOnFacts& facts = {}) {
		return creature_planner::ActOnUsefulness({.distance = 37.3f,
		                                          .held = true,
		                                          .usefulness = usefulness,
		                                          .actOnFactor = creature_planner::ActOnFactor(desire, facts)},
		                                         0.091f);
	};
	// Held, 1.6 times its usefulness whatever the distance; curiosity five times more for a villager at something new
	EXPECT_EQ(std::bit_cast<uint32_t>(held(Desire::Curiosity, 0.3f)), 0x3EF5C290u);
	const auto curious = held(Desire::Curiosity, 0.3f, {.doingSomethingNew = true});
	EXPECT_EQ(std::bit_cast<uint32_t>(curious), 0x4019999Au);
	// Hunger and playing with the player have no factor
	EXPECT_EQ(std::bit_cast<uint32_t>(held(Desire::Hunger, 0.3f, {.toy = true, .doingSomethingNew = true})), 0x3EF5C290u);
	EXPECT_EQ(std::bit_cast<uint32_t>(held(Desire::PlayWithPlayer, 0.3f, {.playingFootball = true, .toy = true})), 0x3EF5C290u);
	// So curiosity about a villager doing something new wins over a stronger hunger
	const creature_giving::GiftFacts facts {
	    .curiosity = {.desire = 0.3f, .usefulness = curious},
	    .hunger = {.desire = 0.5f, .usefulness = held(Desire::Hunger, 0.3f)},
	    .playWithPlayer = {.desire = 0.4f, .usefulness = held(Desire::PlayWithPlayer, 0.3f)}};
	EXPECT_EQ(creature_giving::ChooseUse(facts).use, creature_giving::Use::Examine);
}

TEST(CreaturePlanner, SomeDesiresArePlannedOnlyInTheirState)
{
	const auto nan = std::numeric_limits<float>::quiet_NaN();
	using creature_planner::MayPlan;
	// Wanderlust: not once past the fifth stage and worn out to eight tenths
	EXPECT_TRUE(MayPlan(Desire::Wanderlust, {.developmentPhase = 5, .exhaustion = 1.0f}));
	EXPECT_FALSE(MayPlan(Desire::Wanderlust, {.developmentPhase = 6, .exhaustion = 0.8f}));
	EXPECT_TRUE(MayPlan(Desire::Wanderlust, {.developmentPhase = 6, .exhaustion = 0.79f}));
	EXPECT_TRUE(MayPlan(Desire::Wanderlust, {.developmentPhase = 6, .exhaustion = nan}));
	// Getting warmer at three tenths of cold or colder, getting colder at three tenths of hot or hotter
	EXPECT_TRUE(MayPlan(Desire::GetWarmer, {.warmth = -0.3f}));
	EXPECT_FALSE(MayPlan(Desire::GetWarmer, {.warmth = -0.29f}));
	EXPECT_TRUE(MayPlan(Desire::GetWarmer, {.warmth = nan}));
	EXPECT_TRUE(MayPlan(Desire::GetColder, {.warmth = 0.3f}));
	EXPECT_FALSE(MayPlan(Desire::GetColder, {.warmth = 0.29f}));
	EXPECT_FALSE(MayPlan(Desire::GetColder, {.warmth = nan}));
	// Running away from the player only when it dislikes the player
	EXPECT_FALSE(MayPlan(Desire::RunAwayFromPlayer, {.attitudeToPlayer = 0.0f}));
	EXPECT_TRUE(MayPlan(Desire::RunAwayFromPlayer, {.attitudeToPlayer = -0.01f}));
	EXPECT_TRUE(MayPlan(Desire::RunAwayFromPlayer, {.attitudeToPlayer = nan}));
	// Hanging around at home only within sixty metres of it
	EXPECT_TRUE(MayPlan(Desire::HangAroundAtHome, {.metresFromHome = 59.9f}));
	EXPECT_FALSE(MayPlan(Desire::HangAroundAtHome, {.metresFromHome = 60.0f}));
	EXPECT_TRUE(MayPlan(Desire::HangAroundAtHome, {.metresFromHome = nan}));
	// Attracting the player's attention only once ignored
	EXPECT_FALSE(MayPlan(Desire::AttractAttention, {}));
	EXPECT_TRUE(MayPlan(Desire::AttractAttention, {.ignoredByPlayer = true}));
	// Following the player only once it noticed a deed of the player's worth copying
	EXPECT_FALSE(MayPlan(Desire::FollowPlayerDesire, {}));
	EXPECT_TRUE(MayPlan(Desire::FollowPlayerDesire, {.noticedDeed = true}));
	// Rest, and the desires with no test of their own, always
	EXPECT_TRUE(MayPlan(Desire::Rest, {.developmentPhase = 6, .exhaustion = 1.0f, .warmth = 0.0f}));
	EXPECT_TRUE(MayPlan(Desire::Hunger, {.attitudeToPlayer = 1.0f}));
}

TEST(CreaturePlanner, OpinionBreaksTies)
{
	const std::vector<creature_planner::ActionCandidate> actions {{.action = 1, .opinion = 1.0f, .turnsSinceDone = 0},
	                                                              {.action = 2, .opinion = -1.0f, .turnsSinceDone = 0}};
	EXPECT_EQ(creature_planner::PlanDesire(Desire::Rest, 0.5f, {}, 0.02f, actions)->action, 1u);
}

TEST(CreaturePlanner, APassGoesOverTheDesiresActivatedAndNotHeldBack)
{
	creature_desires::Desires desires;
	for (auto& state : desires.desires)
	{
		state.activated = false;
	}
	desires[Desire::Hunger].activated = true;
	desires[Desire::Hunger].value = 0.0f;
	desires[Desire::Rest].activated = true;
	desires[Desire::Rest].suppressedTurns = 3;
	const auto listed = creature_planner::PassDesires(desires);
	// whatever its strength, but not while it is held back
	EXPECT_TRUE(listed.at(static_cast<size_t>(Desire::Hunger)));
	EXPECT_FALSE(listed.at(static_cast<size_t>(Desire::Rest)));
	EXPECT_FALSE(listed.at(static_cast<size_t>(Desire::Impress)));
}

TEST(CreaturePlanner, PlansTheEligibleDesiresInPassesTwoATurn)
{
	creature_planner::PlannerState state;
	// Before any pass the pass is over, so the first turn decides and starts one
	EXPECT_TRUE(creature_planner::PassOver(state));
	std::array<bool, creature_desires::k_DesireCount> eligible {};
	eligible.at(static_cast<size_t>(Desire::Hunger)) = true;
	eligible.at(static_cast<size_t>(Desire::Tiredness)) = true;
	eligible.at(static_cast<size_t>(Desire::Rest)) = true;
	creature_planner::StartPass(state, eligible);
	const auto first = creature_planner::NextGoals(state);
	ASSERT_EQ(first.size(), 2u);
	EXPECT_EQ(first[0], Desire::Hunger);
	EXPECT_EQ(first[1], Desire::Tiredness);
	EXPECT_FALSE(creature_planner::PassOver(state));
	const auto second = creature_planner::NextGoals(state);
	ASSERT_EQ(second.size(), 1u);
	EXPECT_EQ(second[0], Desire::Rest);
	EXPECT_TRUE(creature_planner::PassOver(state));
	EXPECT_TRUE(creature_planner::NextGoals(state).empty());
}

// Two desires a turn with one or two creatures in the world, one a turn once there are three or more
TEST(CreaturePlanner, OneGoalATurnWithThreeCreaturesOrMore)
{
	EXPECT_EQ(creature_planner::GoalsPerTurn(0), 2u);
	EXPECT_EQ(creature_planner::GoalsPerTurn(1), 2u);
	EXPECT_EQ(creature_planner::GoalsPerTurn(2), 2u);
	EXPECT_EQ(creature_planner::GoalsPerTurn(3), 1u);
	EXPECT_EQ(creature_planner::GoalsPerTurn(7), 1u);
	creature_planner::PlannerState state;
	std::array<bool, creature_desires::k_DesireCount> eligible {};
	eligible.at(static_cast<size_t>(Desire::Hunger)) = true;
	eligible.at(static_cast<size_t>(Desire::Tiredness)) = true;
	creature_planner::StartPass(state, eligible);
	const auto first = creature_planner::NextGoals(state, creature_planner::GoalsPerTurn(3));
	ASSERT_EQ(first.size(), 1u);
	EXPECT_EQ(first[0], Desire::Hunger);
	EXPECT_FALSE(creature_planner::PassOver(state));
}

TEST(CreaturePlanner, NothingReplacesAForcedPlan)
{
	creature_planner::PlannerState state;
	state.best.at(0) = creature_planner::Plan {.desire = Desire::Impress, .action = 1, .priority = 1.0e30f};
	state.current = creature_planner::Plan {.desire = Desire::Compassion,
	                                        .action = 2,
	                                        .goalUsefulness = creature_planner::k_ForcedScore,
	                                        .actionPriority = creature_planner::k_ForcedScore,
	                                        .priority = creature_planner::k_ForcedScore};
	EXPECT_FALSE(creature_planner::Choose(state).has_value());
}

TEST(CreaturePlanner, ChoosesOnlyWhatIsPressingEnough)
{
	creature_planner::PlannerState state;
	// Nothing is chosen at no priority, and anything above it is with nothing carried out
	state.best.at(0) = creature_planner::Plan {.desire = Desire::Impress, .action = 1, .priority = 0.0f};
	EXPECT_FALSE(creature_planner::Choose(state).has_value());
	state.best.at(0)->priority = 0.001f;
	EXPECT_TRUE(creature_planner::Choose(state).has_value());
	state.best.at(0)->priority = 30.0f;
	state.current = creature_planner::Plan {.desire = Desire::Hunger, .action = 2, .priority = 20.0f};
	EXPECT_FALSE(creature_planner::Choose(state).has_value());
	state.best.at(0)->priority = 41.0f;
	EXPECT_TRUE(creature_planner::Choose(state).has_value());
}

TEST(CreaturePlanner, OfEqualPlansTheActionLaterInTheListWins)
{
	const std::vector<uint32_t> actions {28, 29, 48, 31, 29};
	const creature_planner::Plan first {.action = 48, .priority = 0.5f};
	const creature_planner::Plan later {.action = 31, .priority = 0.5f};
	EXPECT_TRUE(creature_planner::Replaces(later, first, actions));
	EXPECT_FALSE(creature_planner::Replaces(first, later, actions));
	// An action listed twice counts at its last place
	const creature_planner::Plan twice {.action = 29, .priority = 0.5f};
	EXPECT_TRUE(creature_planner::Replaces(twice, later, actions));
	// More pressing wins wherever it is in the list
	const creature_planner::Plan pressing {.action = 28, .priority = 0.6f};
	EXPECT_TRUE(creature_planner::Replaces(pressing, later, actions));
	EXPECT_FALSE(creature_planner::Replaces(later, pressing, actions));
}

TEST(CreaturePlanner, TheFirstDesireWinsATie)
{
	creature_planner::PlannerState state;
	state.best.at(3) = creature_planner::Plan {.desire = static_cast<Desire>(3), .action = 1, .priority = 0.5f};
	state.best.at(7) = creature_planner::Plan {.desire = static_cast<Desire>(7), .action = 2, .priority = 0.5f};
	ASSERT_TRUE(creature_planner::Best(state).has_value());
	EXPECT_EQ(creature_planner::Best(state)->action, 1u);
}

TEST(CreaturePlanner, LettingGoOfWhatThePlanActsOnLeavesItActingOnItself)
{
	creature_planner::PlannerState state;
	// With no plan there is nothing to change
	creature_planner::ActOnItself(state, 5u);
	EXPECT_FALSE(state.current.has_value());
	state.current = creature_planner::Plan {.desire = Desire::Hunger, .action = 65, .object = 12u, .priority = 0.5f};
	creature_planner::ActOnItself(state, 5u);
	ASSERT_TRUE(state.current.has_value());
	EXPECT_EQ(state.current->object, 5u);
	EXPECT_EQ(state.current->action, 65u);
	EXPECT_EQ(state.current->priority, 0.5f);
}

// Learning from feedback

TEST(CreatureLearning, LessonFactor)
{
	EXPECT_FLOAT_EQ(creature_learning::LessonFactor(2.0f, 1.0f), 0.5f);
	EXPECT_FLOAT_EQ(creature_learning::LessonFactor(2.0f, -1.0f), 1.5f);
	EXPECT_FLOAT_EQ(creature_learning::LessonFactor(200.0f, 0.0f), 1.0f);
}

TEST(CreatureLearning, DesireLessonAndDependencies)
{
	auto desires = TwoDesires();
	creature_learning::AllDesireRules rules {};
	auto& hunger = rules.at(static_cast<size_t>(Desire::Hunger));
	hunger = {.initialMax = 2.0f, .decayMin = 0.9f, .decayMax = 0.95f, .lessonDivisor = 2.0f, .learnable = true};
	creature_learning::Dependencies dependencies {};
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Anger)) = -0.5f;
	creature_learning::LearnDesireLesson(desires, Desire::Hunger, 0, 1.0f, rules, dependencies);
	const auto& state = desires[Desire::Hunger];
	// Rewarded, it grows twice as fast, its source drives it sooner, it fades more slowly
	EXPECT_FLOAT_EQ(state.increaseSeconds, 10.0f);
	EXPECT_FLOAT_EQ(state.sources[0].threshold, 0.38f);
	EXPECT_FLOAT_EQ(state.sources[1].threshold, 0.5f);
	EXPECT_FLOAT_EQ(state.max, 2.0f);
	EXPECT_FLOAT_EQ(state.decay, 0.901f);
	// The opposed desire grows slower
	EXPECT_FLOAT_EQ(desires[Desire::Anger].increaseSeconds, 10.0f);
	creature_learning::LearnDesireLesson(desires, Desire::Hunger, 0, -1.0f, rules, dependencies);
	EXPECT_FLOAT_EQ(desires[Desire::Hunger].max, 1.9f);
	EXPECT_FLOAT_EQ(desires[Desire::Hunger].increaseSeconds, 15.0f);
}

// A remembered context's desire lesson moves the threshold of the source it kept as it took the plan up (here the
// second, type 15), not the one driving the desire most at feedback time; a context with no source that says why
// (from feedback or copying the player) teaches the desire nothing
TEST(CreatureLearning, AContextsDesireLessonGoesByTheSourceItKept)
{
	creature_learning::AllDesireRules rules {};
	rules.at(static_cast<size_t>(Desire::Hunger)) = {
	    .initialMax = 2.0f, .decayMin = 0.9f, .decayMax = 0.95f, .lessonDivisor = 2.0f, .learnable = true};
	const creature_learning::Dependencies dependencies {};
	auto kept = TwoDesires();
	creature_learning::LearnContextDesireLesson(kept, Desire::Hunger, 15, 1.0f, rules, dependencies);
	// type 15 is the second source: 0.5 - 0.12 x 1 = 0.38; the first (type 14, the one driving most) stays 0.5
	EXPECT_FLOAT_EQ(kept[Desire::Hunger].sources[1].threshold, 0.38f);
	EXPECT_FLOAT_EQ(kept[Desire::Hunger].sources[0].threshold, 0.5f);
	// the rest of the lesson as any: factor 1 / 2, so 20 s to grow becomes 10
	EXPECT_FLOAT_EQ(kept[Desire::Hunger].increaseSeconds, 10.0f);
	auto none = TwoDesires();
	creature_learning::LearnContextDesireLesson(none, Desire::Hunger, creature_learning::k_NoTellingSource, 1.0f, rules,
	                                            dependencies);
	// no source that says why (61): nothing is taught, 20 s and both thresholds 0.5 as they were
	EXPECT_FLOAT_EQ(none[Desire::Hunger].increaseSeconds, 20.0f);
	EXPECT_FLOAT_EQ(none[Desire::Hunger].sources[0].threshold, 0.5f);
	EXPECT_FLOAT_EQ(none[Desire::Hunger].sources[1].threshold, 0.5f);
}

// Only a desire whose tables let feedback change its weight has it changed: by a third of its starting weight times the
// feedback, kept from 1 to 8
TEST(CreatureLearning, ADesireLessonChangesTheWeightOnlyWhereTheTablesAllowIt)
{
	creature_learning::AllDesireRules rules {};
	auto& hunger = rules.at(static_cast<size_t>(Desire::Hunger));
	hunger = {.initialMax = 2.0f,
	          .decayMin = 0.9f,
	          .decayMax = 0.95f,
	          .initialWeight = 3.0f,
	          .lessonDivisor = 2.0f,
	          .learnable = true};
	const creature_learning::Dependencies dependencies {};
	auto fixed = TwoDesires();
	fixed[Desire::Hunger].weight = 2.0f;
	creature_learning::LearnDesireLesson(fixed, Desire::Hunger, 0, 1.0f, rules, dependencies);
	EXPECT_FLOAT_EQ(fixed[Desire::Hunger].weight, 2.0f);

	hunger.learnsWeight = true;
	auto learns = TwoDesires();
	learns[Desire::Hunger].weight = 2.0f;
	creature_learning::LearnDesireLesson(learns, Desire::Hunger, 0, 0.5f, rules, dependencies);
	EXPECT_FLOAT_EQ(learns[Desire::Hunger].weight, 2.5f);
	creature_learning::LearnDesireLesson(learns, Desire::Hunger, 0, -1.0f, rules, dependencies);
	EXPECT_FLOAT_EQ(learns[Desire::Hunger].weight, 1.5f);
	creature_learning::LearnDesireLesson(learns, Desire::Hunger, 0, -1.0f, rules, dependencies);
	EXPECT_FLOAT_EQ(learns[Desire::Hunger].weight, 1.0f);
}

TEST(CreatureLearning, OpinionsAndFeedbackStrength)
{
	EXPECT_FLOAT_EQ(creature_learning::OpinionAfter(0.0f, 1.0f), 0.8f);
	EXPECT_FLOAT_EQ(creature_learning::OpinionAfter(0.8f, -1.0f), -0.64f);
	EXPECT_FLOAT_EQ(creature_learning::Strengthened(0.2f), 0.5f);
	EXPECT_FLOAT_EQ(creature_learning::Strengthened(-0.9f), -0.9f);
}

TEST(CreatureLearning, SpreadsLessonsByDependency)
{
	creature_learning::Dependencies dependencies {};
	dependencies.at(static_cast<size_t>(Desire::Compassion)).at(static_cast<size_t>(Desire::Anger)) = -0.86f;
	dependencies.at(static_cast<size_t>(Desire::Compassion)).at(static_cast<size_t>(Desire::BeFriends)) = 0.5f;
	const auto spread = creature_learning::Spread(Desire::Compassion, 1.0f, dependencies);
	ASSERT_EQ(spread.size(), 3u);
	EXPECT_EQ(spread[0].first, Desire::Compassion);
	EXPECT_FLOAT_EQ(spread[1].second, -0.86f);
	EXPECT_FLOAT_EQ(spread[2].second, 0.5f);
}

TEST(CreatureLearning, EatingWhatItHoldsIsLearntForHungerAndTheDesiresThatDependOnIt)
{
	// With nothing depending on hunger, as in the game's data, only hunger learns it, as good as can be
	creature_learning::Dependencies dependencies {};
	const auto alone = creature_learning::EatWhatItHoldsLessons(dependencies);
	ASSERT_EQ(alone.size(), 1u);
	EXPECT_EQ(alone[0].first, Desire::Hunger);
	EXPECT_EQ(alone[0].second, 1.0f);
	// Every desire that depends on hunger learns it too, in proportion, in the desires' order after hunger
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Tiredness)) = -0.25f;
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Poo)) = 0.5f;
	// what depends the other way round is not asked
	dependencies.at(static_cast<size_t>(Desire::Water)).at(static_cast<size_t>(Desire::Hunger)) = 0.7f;
	const auto spread = creature_learning::EatWhatItHoldsLessons(dependencies);
	ASSERT_EQ(spread.size(), 3u);
	EXPECT_EQ(spread[0].first, Desire::Hunger);
	EXPECT_EQ(spread[1].first, Desire::Poo);
	EXPECT_EQ(spread[1].second, 0.5f);
	EXPECT_EQ(spread[2].first, Desire::Tiredness);
	EXPECT_EQ(spread[2].second, -0.25f);
}

TEST(CreatureLearning, AStrokesEatingAndForgivingAreJudgedOnTheNewestThingItDid)
{
	using creature_desires::Desire;
	// nothing done yet: no newest
	EXPECT_EQ(creature_learning::Newest({}), nullptr);
	// the newest is the last remembered, whatever is worth more credit
	std::vector<creature_learning::Context> contexts {
	    {.action = 1, .desire = Desire::RunAwayFromPlayer, .running = true},
	    {.action = 2, .desire = Desire::Hunger, .running = false, .turnsSince = 300, .windowSeconds = 10.0f}};
	ASSERT_EQ(creature_learning::BestContext(contexts), 0u);
	const auto* newest = creature_learning::Newest(contexts);
	ASSERT_NE(newest, nullptr);
	EXPECT_EQ(newest->action, 2u);
	// so the stroke does not forgive the running away an older thing was
	EXPECT_FALSE(creature_learning::StrokeForgivesRunningAway(1.0f, newest));
	EXPECT_TRUE(creature_learning::StrokeForgivesRunningAway(1.0f, &contexts.front()));
	// only a stroke forgives, and only a newest thing
	EXPECT_FALSE(creature_learning::StrokeForgivesRunningAway(-1.0f, &contexts.front()));
	EXPECT_FALSE(creature_learning::StrokeForgivesRunningAway(1.0f, nullptr));
	// Forgiven, the source sheds its value and its threshold rises by 0.2, past 1 too, as the game's
	creature_desires::Source source {.type = 0, .value = 0.7f, .threshold = 0.9f};
	creature_learning::ForgiveRunningAway(source);
	EXPECT_FLOAT_EQ(source.value, 0.0f);
	EXPECT_FLOAT_EQ(source.threshold, 0.9f + 0.2f);
	creature_learning::ForgiveRunningAway(source);
	EXPECT_FLOAT_EQ(source.threshold, 0.9f + 0.2f + 0.2f);
	// eating: a stroke, past the first stage, the newest thing's action allowing it
	EXPECT_TRUE(creature_learning::StrokeTeachesEating(0.5f, 1, true));
	EXPECT_FALSE(creature_learning::StrokeTeachesEating(0.5f, 0, true));
	EXPECT_FALSE(creature_learning::StrokeTeachesEating(-0.5f, 3, true));
	EXPECT_FALSE(creature_learning::StrokeTeachesEating(0.5f, 3, false));
}

TEST(CreatureLearning, FeedbackWithNothingWorthCreditingDoesNothingAndOnlyTheYoungFeelItPlainly)
{
	using creature_learning::FeedbackPath;
	constexpr uint32_t k_LessonPhase = 2;
	// nothing it did worth crediting: nothing, whatever its age
	EXPECT_EQ(creature_learning::PathOf(false, true, 0, k_LessonPhase), FeedbackPath::Nothing);
	EXPECT_EQ(creature_learning::PathOf(false, true, 5, k_LessonPhase), FeedbackPath::Nothing);
	// too young, or an action the tables do not know: the plain feedback
	EXPECT_EQ(creature_learning::PathOf(true, true, 1, k_LessonPhase), FeedbackPath::Plain);
	EXPECT_EQ(creature_learning::PathOf(true, false, 5, k_LessonPhase), FeedbackPath::Plain);
	// old enough: its lessons
	EXPECT_EQ(creature_learning::PathOf(true, true, 2, k_LessonPhase), FeedbackPath::Lessons);
	// the plain stroke stirs play, showing how it is and compassion; the slap anger and fear, by half the feedback
	const auto stroke = creature_learning::PlainOf(0.8f);
	EXPECT_EQ(stroke.sources.size(), 3u);
	EXPECT_FLOAT_EQ(stroke.amount, 0.4f);
	const auto slap = creature_learning::PlainOf(-0.6f);
	ASSERT_EQ(slap.sources.size(), 2u);
	EXPECT_EQ(slap.sources[0], creature_desires::sources::k_AngerFromDamage);
	EXPECT_EQ(slap.sources[1], creature_desires::sources::k_FearFromDamage);
	EXPECT_FLOAT_EQ(slap.amount, 0.3f);
}

TEST(CreatureLearning, APlanItCouldCarryOutHasItsThingsAsTheGamesRowsAsk)
{
	using creature_learning::PlanIsValid;
	const creature_learning::Context done {.action = 12, .desire = Desire::Hunger, .object = 5};
	EXPECT_TRUE(PlanIsValid(done, false, false));
	// Done to nothing named: done on the spot, to itself, a plan like any other; no action is none
	EXPECT_TRUE(PlanIsValid({.action = 12, .desire = Desire::Hunger}, false, false));
	EXPECT_FALSE(PlanIsValid({.action = 0, .desire = Desire::Hunger, .object = 5}, false, false));
	// An action done with something needs what it was done with
	EXPECT_FALSE(PlanIsValid(done, false, true));
	EXPECT_TRUE(PlanIsValid({.action = 15, .desire = Desire::Hunger, .object = 5, .used = 6}, false, true));
	// Compassion, which looks for a goal, needs the town it was for
	EXPECT_FALSE(PlanIsValid({.action = 101, .desire = Desire::Compassion, .object = 5}, true, false));
	EXPECT_TRUE(PlanIsValid({.action = 101, .desire = Desire::Compassion, .object = 5, .about = 9}, true, false));
	// The game's rows done with something
	EXPECT_TRUE(creature_mind_tables::NeedsInstrument(15));
	EXPECT_TRUE(creature_mind_tables::NeedsInstrument(327));
	EXPECT_FALSE(creature_mind_tables::NeedsInstrument(12));
}

TEST(CreatureLearning, APlanThatNamesNothingWasDoneToTheCreatureItself)
{
	using creature_learning::OnItself;
	EXPECT_TRUE(OnItself({.action = 12, .desire = Desire::Tiredness}, 5u));
	EXPECT_TRUE(OnItself({.action = 12, .desire = Desire::Tiredness, .object = 5u}, 5u));
	EXPECT_FALSE(OnItself({.action = 12, .desire = Desire::Hunger, .object = 7u}, 5u));
}

// The lessons about things, and the feedback each desire learns them at, as the original gives them (its numbers to the
// bit, for a creature numbered 5)
TEST(CreatureLearning, FeedbackTeachesAboutWhatThePlanWasForThenWhatItWasDoneTo)
{
	using creature_learning::ThingLessons;
	const creature_tree::Belief k_Known {};
	const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
	creature_learning::Dependencies dependencies {};
	dependencies.at(static_cast<size_t>(Desire::Poo)).at(static_cast<size_t>(Desire::Play)) = 0.5f;
	dependencies.at(static_cast<size_t>(Desire::Poo)).at(static_cast<size_t>(Desire::BuildHome)) = -0.25f;
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Poo)) = 0.5f;

	// For a thing and done to another: both, the thing it was for at the full feedback, even for Poo
	const auto both = ThingLessons(
	    {.action = 1, .desire = Desire::Poo, .object = 7u, .belief = k_Known, .about = 9u, .aboutBelief = k_Known}, 5u, 0.9f);
	ASSERT_TRUE(both.goal.has_value());
	ASSERT_TRUE(both.actOn.has_value());
	EXPECT_EQ(bits(*both.goal), 0x3F666666u);
	const auto goal = creature_learning::Spread(Desire::Poo, *both.goal, dependencies);
	ASSERT_EQ(goal.size(), 3u);
	EXPECT_EQ(goal[1].first, Desire::Play);
	EXPECT_EQ(bits(goal[1].second), 0x3EE66666u);
	EXPECT_EQ(goal[2].first, Desire::BuildHome);
	EXPECT_EQ(bits(goal[2].second), 0xBE666666u);
	// Poo's feedback is held to half for the thing done to, before it spreads
	EXPECT_EQ(bits(*both.actOn), 0x3F000000u);
	const auto actOn = creature_learning::Spread(Desire::Poo, *both.actOn, dependencies);
	ASSERT_EQ(actOn.size(), 3u);
	EXPECT_EQ(bits(actOn[1].second), 0x3E800000u);
	EXPECT_EQ(bits(actOn[2].second), 0xBE000000u);

	const auto poo = [&](float feedback) {
		return ThingLessons({.action = 1, .desire = Desire::Poo, .object = 7u, .belief = k_Known}, 5u, feedback)
		    .actOn.value_or(99.0f);
	};
	EXPECT_EQ(bits(poo(-0.9f)), 0xBF000000u);
	EXPECT_EQ(bits(poo(0.3f)), 0x3E99999Au);
	EXPECT_EQ(bits(poo(0.5f)), 0x3F000000u);
	EXPECT_EQ(bits(poo(-0.5f)), 0xBF000000u);
	EXPECT_EQ(bits(poo(std::bit_cast<float>(0x3F000001u))), 0x3F000000u);
	// Another desire's feedback is not held, nor that of the desires depending on Poo's
	const auto hunger = ThingLessons({.action = 1, .desire = Desire::Hunger, .object = 7u, .belief = k_Known}, 5u, 0.9f);
	EXPECT_FALSE(hunger.goal.has_value());
	ASSERT_TRUE(hunger.actOn.has_value());
	EXPECT_EQ(bits(*hunger.actOn), 0x3F666666u);
	const auto fed = creature_learning::Spread(Desire::Hunger, *hunger.actOn, dependencies);
	ASSERT_EQ(fed.size(), 2u);
	EXPECT_EQ(fed[1].first, Desire::Poo);
	EXPECT_EQ(bits(fed[1].second), 0x3EE66666u);

	// Done to the thing it was for: both, since the plan keeps its own copy of each; done to itself: only the thing it was
	// for
	const auto same = ThingLessons(
	    {.action = 1, .desire = Desire::Anger, .object = 9u, .belief = k_Known, .about = 9u, .aboutBelief = k_Known}, 5u, 0.9f);
	EXPECT_TRUE(same.goal.has_value());
	EXPECT_TRUE(same.actOn.has_value());
	const auto itself = ThingLessons(
	    {.action = 1, .desire = Desire::Anger, .object = 5u, .belief = k_Known, .about = 9u, .aboutBelief = k_Known}, 5u, 0.9f);
	EXPECT_TRUE(itself.goal.has_value());
	EXPECT_FALSE(itself.actOn.has_value());
	EXPECT_FALSE(ThingLessons({.action = 1, .desire = Desire::Tiredness}, 5u, 0.9f).actOn.has_value());
}

TEST(CreatureLearning, CreditGoesToRecentActions)
{
	creature_learning::Context running {.action = 1, .running = true, .windowSeconds = 20.0f};
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(running), 1.0f);
	creature_learning::Context finished {.action = 2, .running = false, .turnsSince = 50, .seen = true, .windowSeconds = 20.0f};
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 0.75f);
	finished.turnsSince = 250;
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 0.0f);
	// Finished where the player did not see it, it counts for nothing
	finished.turnsSince = 50;
	finished.seen = false;
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 0.0f);
	creature_learning::Context unlearnable {.action = 3, .learnable = false};
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(unlearnable), 0.0f);

	std::vector<creature_learning::Context> contexts;
	creature_learning::Remember(contexts, {.action = 1, .windowSeconds = 20.0f});
	creature_learning::Finished(contexts, true);
	creature_learning::Age(contexts, 10);
	creature_learning::Remember(contexts, {.action = 2, .windowSeconds = 10.0f});
	creature_learning::Age(contexts, 10);
	ASSERT_EQ(contexts.size(), 2u);
	EXPECT_FALSE(contexts[0].running);
	EXPECT_EQ(creature_learning::BestContext(contexts), 1u);
	creature_learning::Finished(contexts, true);
	creature_learning::Age(contexts, 90);
	// The older action's longer window now gives it the bigger share
	EXPECT_EQ(creature_learning::BestContext(contexts), 0u);
	// Of two as much worth crediting, the newer
	std::vector<creature_learning::Context> equals {{.action = 1, .running = true}, {.action = 2, .running = true}};
	EXPECT_EQ(creature_learning::BestContext(equals), 1u);
	// An action that never finished is forgotten for the next
	creature_learning::Remember(contexts, {.action = 7});
	creature_learning::Remember(contexts, {.action = 8});
	ASSERT_EQ(contexts.size(), 3u);
	EXPECT_EQ(contexts.back().action, 8u);
	for (uint32_t i = 0; i < 20; ++i)
	{
		creature_learning::Remember(contexts, {.action = i});
		creature_learning::Finished(contexts, false);
	}
	// It keeps its last five actions, as the game does
	EXPECT_EQ(creature_learning::k_MaxContexts, 5u);
	EXPECT_EQ(contexts.size(), creature_learning::k_MaxContexts);
	EXPECT_EQ(contexts.front().action, 15u);
}

// Shown to the player as the help tells what the creature wants, the newest action is seen, and finishing it out of
// the camera's view leaves it so; a new action starts unseen
TEST(CreatureLearning, AnActionShownToThePlayerStaysSeenWhenItFinishes)
{
	std::vector<creature_learning::Context> contexts;
	creature_learning::ShownToPlayer(contexts);
	EXPECT_TRUE(contexts.empty());
	creature_learning::Remember(contexts, {.action = 1, .windowSeconds = 20.0f});
	EXPECT_FALSE(contexts.back().seen);
	creature_learning::ShownToPlayer(contexts);
	EXPECT_TRUE(contexts.back().seen);
	creature_learning::Finished(contexts, false);
	EXPECT_FALSE(contexts.back().running);
	EXPECT_TRUE(contexts.back().seen);
	creature_learning::Remember(contexts, {.action = 2, .windowSeconds = 20.0f});
	creature_learning::Finished(contexts, false);
	EXPECT_FALSE(contexts.back().seen);
	EXPECT_TRUE(contexts.front().seen);
}

TEST(CreatureLearning, TheCameraLooksAtWhatIsNearAndInsideTwoThirdsOfItsFieldOfView)
{
	const glm::vec3 eye(0.0f);
	const glm::vec3 focus(0.0f, 0.0f, 10.0f);
	EXPECT_TRUE(creature_learning::LooksAt(eye, focus, glm::vec3(0.0f, 0.0f, 100.0f)));
	// Too far, behind, or outside the cone (its half angle is two thirds of 70 degrees)
	EXPECT_FALSE(creature_learning::LooksAt(eye, focus, glm::vec3(0.0f, 0.0f, 400.0f)));
	EXPECT_FALSE(creature_learning::LooksAt(eye, focus, glm::vec3(0.0f, 0.0f, -100.0f)));
	EXPECT_TRUE(creature_learning::LooksAt(eye, focus, glm::vec3(100.0f, 0.0f, 110.0f)));
	EXPECT_FALSE(creature_learning::LooksAt(eye, focus, glm::vec3(100.0f, 0.0f, 90.0f)));
}

TEST(CreatureLearning, DecidingSuppressesOpposedDesires)
{
	auto desires = TwoDesires();
	creature_learning::Dependencies dependencies {};
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Anger)) = -0.5f;
	creature_learning::SuppressOpposed(desires, Desire::Hunger, dependencies, 10.0f);
	EXPECT_EQ(desires[Desire::Anger].suppressedTurns, 1200u);
	EXPECT_EQ(desires[Desire::Hunger].suppressedTurns, 0u);
	// a desire that opposes itself is held back too (the game's table opposes none to itself)
	dependencies.at(static_cast<size_t>(Desire::Hunger)).at(static_cast<size_t>(Desire::Hunger)) = -0.25f;
	creature_learning::SuppressOpposed(desires, Desire::Hunger, dependencies, 10.0f);
	EXPECT_EQ(desires[Desire::Hunger].suppressedTurns, 600u);
}

TEST(CreatureLearning, APlanIsRememberedUnlessNothingSaysWhy)
{
	using creature_learning::k_LastTellingSource;
	creature_desires::DesireState desire;
	// No sources at all: nothing says why
	EXPECT_FALSE(creature_learning::RemembersPlan(desire));
	desire.sources.push_back({.type = k_LastTellingSource + 5, .drive = 0.0f});
	desire.sources.push_back({.type = 3, .drive = 2.0f});
	// The source that drove it most says why
	EXPECT_TRUE(creature_learning::RemembersPlan(desire));
	desire.sources[1].type = k_LastTellingSource + 2;
	// Neither the most driving nor the first says why
	EXPECT_FALSE(creature_learning::RemembersPlan(desire));
	// The first source says why
	desire.sources[0].type = k_LastTellingSource;
	EXPECT_TRUE(creature_learning::RemembersPlan(desire));
	// Nothing has driven it: the first source has its say
	desire.sources[1].drive = 0.0f;
	desire.sources[0].type = 4;
	desire.sources[1].type = 2;
	EXPECT_TRUE(creature_learning::RemembersPlan(desire));
	desire.sources[0].type = k_LastTellingSource + 1;
	EXPECT_FALSE(creature_learning::RemembersPlan(desire));
}

TEST(CreatureLearning, APlanRemembersTheSourceThatSaysWhy)
{
	using creature_learning::k_LastTellingSource;
	creature_desires::DesireState desire;
	EXPECT_FALSE(creature_learning::PlanSource(desire).has_value());
	desire.sources.push_back({.type = k_LastTellingSource + 5, .drive = 0.0f});
	desire.sources.push_back({.type = 3, .drive = 2.0f});
	// The source that drove it most
	EXPECT_EQ(creature_learning::PlanSource(desire), 3u);
	// Else the first source
	desire.sources[1].type = k_LastTellingSource + 2;
	desire.sources[0].type = 7;
	EXPECT_EQ(creature_learning::PlanSource(desire), 7u);
}

TEST(CreatureLearning, DominanceAndActions)
{
	auto desires = TwoDesires();
	creature_learning::MakeLeastDominant(desires, Desire::Hunger, 1.3f, 0.0f);
	EXPECT_NEAR(desires[Desire::Hunger].value, 0.2f / 1.3f, 1e-6f);
	creature_learning::MakeFullyDominant(desires, Desire::Hunger);
	EXPECT_FLOAT_EQ(desires[Desire::Hunger].value, 2.0f);
	creature_learning::AfterAction(desires, Desire::Hunger, 0.3f, 0.0f);
	EXPECT_FLOAT_EQ(desires[Desire::Hunger].value, 0.6f);
}

TEST(CreatureLearning, ADesireIsSatisfiedOnceItsPlansAreCarriedOutItsWeightInWholeTimes)
{
	creature_desires::DesireState desire;
	// a weight of 1 is satisfied every time
	desire.weight = 1.0f;
	EXPECT_TRUE(creature_learning::CountCompletion(desire));
	EXPECT_EQ(desire.completions, 0u);
	EXPECT_TRUE(creature_learning::CountCompletion(desire));
	// 2, every second time, counting 1 between
	desire.weight = 2.0f;
	EXPECT_FALSE(creature_learning::CountCompletion(desire));
	EXPECT_EQ(desire.completions, 1u);
	EXPECT_TRUE(creature_learning::CountCompletion(desire));
	EXPECT_EQ(desire.completions, 0u);
	// 2.9 counts as 2
	desire.weight = 2.9f;
	EXPECT_FALSE(creature_learning::CountCompletion(desire));
	EXPECT_TRUE(creature_learning::CountCompletion(desire));
	// 8, the eighth time
	desire.weight = 8.0f;
	for (int i = 0; i < 7; ++i)
	{
		EXPECT_FALSE(creature_learning::CountCompletion(desire));
	}
	EXPECT_EQ(desire.completions, 7u);
	EXPECT_TRUE(creature_learning::CountCompletion(desire));
	EXPECT_EQ(desire.completions, 0u);
}

TEST(CreatureLearning, SatisfyingADesireEmptiesOnlyTheSourcesItSpends)
{
	creature_desires::DesireState desire;
	desire.sources = {{.type = 14, .value = 0.8f, .threshold = 0.5f, .spentWhenSatisfied = true},
	                  {.type = 20, .value = 0.6f, .threshold = 0.4f},
	                  {.type = 15, .value = 0.3f, .threshold = 0.2f, .spentWhenSatisfied = true}};
	creature_learning::ClearSourcesAfterSatisfying(desire);
	EXPECT_EQ(desire.sources[0].value, 0.0f);
	EXPECT_EQ(desire.sources[1].value, 0.6f);
	EXPECT_EQ(desire.sources[2].value, 0.0f);
	EXPECT_EQ(desire.sources[0].threshold, 0.5f);
	EXPECT_EQ(desire.sources[1].threshold, 0.4f);
	EXPECT_EQ(desire.sources[2].threshold, 0.2f);
}

TEST(CreatureLearning, AfterAnActionItsDesireIsMultipliedToTheFloorFirstThenItsMaximum)
{
	// within its range: the product
	auto desires = TwoDesires();
	creature_learning::AfterAction(desires, Desire::Hunger, 0.5f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.25f);
	// below the species' floor: the floor
	desires = TwoDesires();
	creature_learning::AfterAction(desires, Desire::Hunger, 0.5f, 0.5f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.5f);
	// a product that compares with nothing: the floor
	desires = TwoDesires();
	creature_learning::AfterAction(desires, Desire::Hunger, std::numeric_limits<float>::quiet_NaN(), 0.125f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.125f);
	// above its maximum: the maximum
	desires = TwoDesires();
	creature_learning::AfterAction(desires, Desire::Hunger, 8.0f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 2.0f);
	// the floor is tested before the maximum
	desires = TwoDesires();
	desires[Desire::Hunger].max = 0.1f;
	creature_learning::AfterAction(desires, Desire::Hunger, 0.5f, 0.3f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.3f);
	// an inactive desire is left alone
	desires = TwoDesires();
	desires[Desire::Hunger].activated = false;
	creature_learning::AfterAction(desires, Desire::Hunger, 0.5f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.5f);
}

TEST(CreatureLearning, FinishingAPlanHoldsSomeDesiresDownByItsDesire)
{
	constexpr float k_PerSecond = 10.0f;
	const auto heldDownFor = [&](Desire desire, uint32_t turns) {
		auto desires = TwoDesires();
		EXPECT_FALSE(creature_learning::AfterCompletion(desires, desire, 0.0f, k_PerSecond));
		EXPECT_EQ(desires[desire].suppressedTurns, turns) << creature_desires::Name(desire);
		EXPECT_TRUE(desires[desire].planVoided) << creature_desires::Name(desire);
		// only for longer than it already was
		desires[desire].planVoided = false;
		desires[desire].suppressedTurns = turns + 1;
		EXPECT_FALSE(creature_learning::AfterCompletion(desires, desire, 0.0f, k_PerSecond));
		EXPECT_EQ(desires[desire].suppressedTurns, turns + 1);
		EXPECT_FALSE(desires[desire].planVoided);
	};
	heldDownFor(Desire::Poo, 600);
	heldDownFor(Desire::IdleWithPlayer, 1200);
	heldDownFor(Desire::AttractAttention, 600);
	heldDownFor(Desire::GetWarmer, 1200);
	heldDownFor(Desire::GetColder, 1200);
	// tiredness is made least dominant: the weakest active desire divided by 1.3
	auto desires = TwoDesires();
	desires[Desire::Tiredness].value = 0.9f;
	EXPECT_FALSE(creature_learning::AfterCompletion(desires, Desire::Tiredness, 0.0f, k_PerSecond));
	EXPECT_EQ(desires[Desire::Tiredness].value, 0.2f / 1.3f);
	EXPECT_EQ(desires[Desire::Tiredness].suppressedTurns, 0u);
	// restoring health asks for the life to go up
	desires = TwoDesires();
	EXPECT_TRUE(creature_learning::AfterCompletion(desires, Desire::RestoreHealth, 0.0f, k_PerSecond));
	EXPECT_EQ(desires[Desire::RestoreHealth].suppressedTurns, 0u);
	// any other desire: nothing
	desires = TwoDesires();
	EXPECT_FALSE(creature_learning::AfterCompletion(desires, Desire::Hunger, 0.0f, k_PerSecond));
	EXPECT_EQ(desires[Desire::Hunger].suppressedTurns, 0u);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.5f);
}

TEST(CreatureLearning, ACommandedPlanLeavesTheDesiresAsTheyWere)
{
	auto desires = TwoDesires();
	desires[Desire::Poo].activated = true;
	desires[Desire::Poo].value = 0.7f;
	desires[Desire::Poo].sources = {{.type = 21, .value = 0.9f, .spentWhenSatisfied = true}};
	const auto result = creature_learning::CompletePlan(
	    desires,
	    {.planDesire = Desire::Poo, .actionDesire = Desire::Poo, .multiplier = 0.01f, .alwaysApplies = true, .commanded = true},
	    10.0f);
	EXPECT_FALSE(result.satisfied);
	EXPECT_FALSE(result.restoreLife);
	EXPECT_EQ(desires[Desire::Poo].completions, 0u);
	EXPECT_EQ(desires[Desire::Poo].value, 0.7f);
	EXPECT_EQ(desires[Desire::Poo].sources[0].value, 0.9f);
	EXPECT_EQ(desires[Desire::Poo].suppressedTurns, 0u);
	// restoring health, commanded, gives no life either
	EXPECT_FALSE(
	    creature_learning::CompletePlan(desires, {.planDesire = Desire::RestoreHealth, .commanded = true}, 10.0f).restoreLife);
}

// A plan forced on the creature but not commanded (a reaction's sleep, a copy of its player) counts for its desire as
// any plan carried out to its end does: only the commanded plans leave the desires alone, as the original's
TEST(CreatureLearning, AForcedPlanThatIsNotCommandedCountsForItsDesire)
{
	auto desires = TwoDesires();
	desires[Desire::Poo].activated = true;
	desires[Desire::Poo].value = 0.7f;
	desires[Desire::Poo].sources = {{.type = 21, .value = 0.9f, .spentWhenSatisfied = true}};
	const auto result = creature_learning::CompletePlan(
	    desires, {.planDesire = Desire::Poo, .actionDesire = Desire::Poo, .multiplier = 0.01f, .alwaysApplies = true}, 10.0f);
	EXPECT_TRUE(result.satisfied);
	EXPECT_EQ(desires[Desire::Poo].sources[0].value, 0.0f);
	EXPECT_GT(desires[Desire::Poo].suppressedTurns, 0u);
}

TEST(CreatureLearning, AnActionOfFullRecoveryDoneToItsEndGivesFullLifeUnlessCommanded)
{
	// sleeping, healing itself, resting to get better and the others the action table marks
	auto desires = TwoDesires();
	EXPECT_TRUE(
	    creature_learning::CompletePlan(desires, {.planDesire = Desire::Poo, .fullRecovery = true}, 10.0f).fullRecovery);
	EXPECT_FALSE(creature_learning::CompletePlan(desires, {.planDesire = Desire::Poo}, 10.0f).fullRecovery);
	// a commanded plan does none of it
	EXPECT_FALSE(
	    creature_learning::CompletePlan(desires, {.planDesire = Desire::Poo, .commanded = true, .fullRecovery = true}, 10.0f)
	        .fullRecovery);
	// and its life is then the full life, the original's 1.0 (0x3F800000)
	EXPECT_EQ(creature_learning::k_FullRecoveryLife, 0x1p0f);
}

TEST(CreatureLearning, RestoringHealthGivesHalfALifeWithNoUpperLimit)
{
	// carried out to its end, satisfied or not, a plan to restore health gives its life back
	auto desires = TwoDesires();
	EXPECT_TRUE(creature_learning::CompletePlan(desires, {.planDesire = Desire::RestoreHealth}, 10.0f).restoreLife);
	EXPECT_FALSE(creature_learning::CompletePlan(desires, {.planDesire = Desire::Poo}, 10.0f).restoreLife);
	// the original's 0.5 (0x3F000000) added to the life, which can go above full
	EXPECT_EQ(creature_learning::k_RestoredLife, 0x1p-1f);
	EXPECT_EQ(creature_learning::LifeAfterRestoringHealth(0.25f), 0.75f);
	EXPECT_EQ(creature_learning::LifeAfterRestoringHealth(0.75f), 1.25f);
	EXPECT_EQ(creature_learning::LifeAfterRestoringHealth(1.0f), 1.5f);
}

TEST(CreatureLearning, ACarriedOutPlanCountsThenSatisfiesThenHoldsDown)
{
	// Poo needing two: the first time it is held down but neither multiplied nor emptied
	auto desires = TwoDesires();
	auto& poo = desires[Desire::Poo];
	poo.activated = true;
	poo.value = 0.7f;
	poo.weight = 2.0f;
	poo.sources = {{.type = 21, .value = 0.9f, .spentWhenSatisfied = true}};
	const creature_learning::Completion completion {
	    .planDesire = Desire::Poo, .actionDesire = Desire::Poo, .multiplier = 0.5f, .alwaysApplies = true};
	auto result = creature_learning::CompletePlan(desires, completion, 10.0f);
	EXPECT_FALSE(result.satisfied);
	EXPECT_EQ(poo.completions, 1u);
	EXPECT_EQ(poo.value, 0.7f);
	EXPECT_EQ(poo.sources[0].value, 0.9f);
	EXPECT_EQ(poo.suppressedTurns, 600u);
	// the second: satisfied, its spent source emptied, then multiplied
	poo.suppressedTurns = 0;
	result = creature_learning::CompletePlan(desires, completion, 10.0f);
	EXPECT_TRUE(result.satisfied);
	EXPECT_EQ(poo.completions, 0u);
	EXPECT_EQ(poo.value, 0.7f * 0.5f);
	EXPECT_EQ(poo.sources[0].value, 0.0f);
	EXPECT_EQ(poo.suppressedTurns, 600u);
}

TEST(CreatureLearning, AnActionThatDoesNotAlwaysApplyMultipliesOnlyWhenItAchievedItsAim)
{
	auto desires = TwoDesires();
	const creature_learning::Completion completion {
	    .planDesire = Desire::Anger, .actionDesire = Desire::Anger, .multiplier = 0.1f};
	EXPECT_TRUE(creature_learning::CompletePlan(desires, completion, 10.0f).satisfied);
	EXPECT_EQ(desires[Desire::Anger].value, 0.2f);
	desires.achieved = true;
	EXPECT_TRUE(creature_learning::CompletePlan(desires, completion, 10.0f).satisfied);
	EXPECT_EQ(desires[Desire::Anger].value, 0.2f * 0.1f);
}

TEST(CreatureLearning, TheActionsDesireIsMultipliedWhileThePlansDesireIsCounted)
{
	auto desires = TwoDesires();
	desires[Desire::IdleWithPlayer].activated = true;
	desires[Desire::IdleWithPlayer].value = 0.8f;
	const creature_learning::Completion obey {
	    .planDesire = Desire::ObeyPlayer, .actionDesire = Desire::IdleWithPlayer, .multiplier = 0.5f, .alwaysApplies = true};
	EXPECT_TRUE(creature_learning::CompletePlan(desires, obey, 10.0f).satisfied);
	EXPECT_EQ(desires[Desire::IdleWithPlayer].value, 0.4f);
	EXPECT_EQ(desires[Desire::IdleWithPlayer].completions, 0u);
	// the hold-down goes by the plan's desire, not the action's
	EXPECT_EQ(desires[Desire::IdleWithPlayer].suppressedTurns, 0u);
	// an action naming none of the desires multiplies nothing, the plan still counted
	desires[Desire::ObeyPlayer].weight = 2.0f;
	const creature_learning::Completion none {.planDesire = Desire::ObeyPlayer, .multiplier = 0.5f, .alwaysApplies = true};
	EXPECT_FALSE(creature_learning::CompletePlan(desires, none, 10.0f).satisfied);
	EXPECT_EQ(desires[Desire::ObeyPlayer].completions, 1u);
	EXPECT_TRUE(creature_learning::CompletePlan(desires, none, 10.0f).satisfied);
	EXPECT_EQ(desires[Desire::IdleWithPlayer].value, 0.4f);
}

TEST(CreatureLearning, LeastDominantIsTheWeakestBelowTwoItselfIncludedWithinTheFloorAndItsMax)
{
	// itself the weakest: its own value, divided
	auto desires = TwoDesires();
	desires[Desire::Hunger].value = 0.1f;
	creature_learning::MakeLeastDominant(desires, Desire::Hunger, 1.3f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.1f / 1.3f);
	// no lower than the species' floor
	desires = TwoDesires();
	creature_learning::MakeLeastDominant(desires, Desire::Hunger, 1.3f, 0.5f);
	EXPECT_EQ(desires[Desire::Hunger].value, 0.5f);
	// no active desire below 2: the first desire's value, active or not
	desires = TwoDesires();
	desires[Desire::Hunger].value = 2.0f;
	desires[Desire::Anger].value = 3.0f;
	desires.desires.front().value = 2.2f;
	creature_learning::MakeLeastDominant(desires, Desire::Hunger, 1.3f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 2.2f / 1.3f);
	// and no higher than its own maximum
	desires[Desire::Hunger].value = 2.0f;
	desires[Desire::Hunger].max = 1.5f;
	creature_learning::MakeLeastDominant(desires, Desire::Hunger, 1.3f, 0.0f);
	EXPECT_EQ(desires[Desire::Hunger].value, 1.5f);
	// a value that compares with nothing is taken as weaker than the one before it, and gives the floor
	desires = TwoDesires();
	desires[Desire::Hunger].value = std::numeric_limits<float>::quiet_NaN();
	creature_learning::MakeLeastDominant(desires, Desire::Anger, 1.3f, 0.25f);
	EXPECT_EQ(desires[Desire::Anger].value, 0.25f);
}

TEST(CreatureLearning, DominantSourceFollowsDrive)
{
	auto desires = TwoDesires();
	creature_desires::UpdateDesires(desires, 10.0f);
	EXPECT_EQ(creature_learning::DominantSource(desires[Desire::Hunger]), 0u);
	creature_learning::ResetDrives(desires[Desire::Hunger]);
	EXPECT_FLOAT_EQ(desires[Desire::Hunger].sources[0].drive, 0.0f);
}

TEST(CreatureLearning, AttitudesToCreatures)
{
	std::vector<creature_learning::CreatureAttitude> attitudes;
	auto& attitude = creature_learning::AttitudeTo(attitudes, 7);
	const auto lessons = creature_learning::ChangeHowNice(attitude, 1.5f);
	EXPECT_FLOAT_EQ(attitude.howNice, 1.0f);
	EXPECT_EQ(lessons[0].first, Desire::BeFriends);
	EXPECT_FLOAT_EQ(lessons[0].second, 0.5f);
	EXPECT_FLOAT_EQ(lessons[1].second, -0.5f);
	EXPECT_EQ(&creature_learning::AttitudeTo(attitudes, 7), &attitudes[0]);
}

TEST(CreatureLearning, ANastierCreatureTeachesAngerFirst)
{
	std::vector<creature_learning::CreatureAttitude> attitudes;
	auto& attitude = creature_learning::AttitudeTo(attitudes, 7);
	const auto lessons = creature_learning::ChangeHowNice(attitude, -0.25f);
	EXPECT_FLOAT_EQ(attitude.howNice, -0.25f);
	EXPECT_EQ(lessons[0].first, Desire::Anger);
	EXPECT_FLOAT_EQ(lessons[0].second, 0.5f);
	EXPECT_EQ(lessons[1].first, Desire::BeFriends);
	EXPECT_FLOAT_EQ(lessons[1].second, -0.5f);
	// No change counts as nicer
	const auto none = creature_learning::ChangeHowNice(attitude, 0.0f);
	EXPECT_EQ(none[0].first, Desire::BeFriends);
}

TEST(CreatureLearning, AYoungCreatureFeelsAtLeastAQuarterOfEachStrokeOrSlap)
{
	EXPECT_FLOAT_EQ(creature_learning::PlainOf(0.1f).amount, 0.25f);
	EXPECT_FLOAT_EQ(creature_learning::PlainOf(-0.3f).amount, 0.25f);
	EXPECT_FLOAT_EQ(creature_learning::PlainOf(0.8f).amount, 0.4f);
	EXPECT_FLOAT_EQ(creature_learning::PlainOf(-1.0f).amount, 0.5f);
}

TEST(CreatureLearning, TheWindowCountsWholeSeconds)
{
	creature_learning::Context finished {.running = false, .seen = true, .windowSeconds = 20.0f};
	// Each turn of the sixth second gives the same share as its first turn
	for (uint32_t turns = 50; turns < 60; ++turns)
	{
		finished.turnsSince = turns;
		EXPECT_EQ(creature_learning::WholeSecondsSince(finished), 5u);
		EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 0.75f);
	}
	// The last turns before the window closes still count
	finished.turnsSince = 199;
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 1.0f - 19.0f / 20.0f);
	finished.turnsSince = 200;
	EXPECT_FLOAT_EQ(creature_learning::LearningPriority(finished), 0.0f);
}

TEST(CreatureLearning, ThoughtsAndLikes)
{
	EXPECT_EQ(creature_learning::DesireLessonText(1.0f, "desire to eat"), "I've learnt to increase my desire to eat");
	EXPECT_EQ(creature_learning::ObjectLessonText(-1.0f, "villagers", "am trying to eat"),
	          "I've learnt to avoid villagers when I am trying to eat");
	creature_desires::DesireState state {.sources = {{.threshold = 0.3f}}};
	const std::array<float, 1> start {0.5f};
	EXPECT_LT(creature_learning::LikesLevel(Desire::Hunger, state, start), 5u);
	state.sources[0].threshold = 0.5f;
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Hunger, state, start), 5u);
	state.value = 1.0f;
	state.max = 1.0f;
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Fear, state, start), 0u);
}

TEST(CreatureLearning, FearAndTirednessAreLikedByTheirShareInTenthsAndNotAtAllWhileHeldBack)
{
	const std::array<float, 0> start {};
	// The share is taken before the tenths: 0.21 of 0.35 is a hair under 0.6, five tenths, so the fourth level, where
	// ten times 0.21 over 0.35 would make six tenths and the third
	creature_desires::DesireState state {.value = 0.21f, .max = 0.35f};
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Fear, state, start), 4u);
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Tiredness, state, start), 4u);
	// Held back, it counts as not felt at all, whatever its strength
	state.value = 1.0f;
	state.max = 1.0f;
	state.suppressedTurns = 5;
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Fear, state, start), 9u);
	// Above its maximum the share is all of it, and with no maximum none of it
	state.suppressedTurns = 0;
	state.value = 2.0f;
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Tiredness, state, start), 0u);
	state.max = 0.0f;
	EXPECT_EQ(creature_learning::LikesLevel(Desire::Tiredness, state, start), 9u);
}

// Learning by watching

TEST(CreatureWatching, LearnsASkillOnceWatchedLongEnough)
{
	const std::vector<creature_watching::SkillRule> skills {{.name = "Build", .watchSeconds = 6.0f, .minPhase = 4}};
	auto knowledge = creature_watching::StartKnowledge(skills, {});
	EXPECT_TRUE(creature_watching::SeeSkill(knowledge, 0, skills, 3, 0, 10.0f).ignored);
	EXPECT_FALSE(creature_watching::SeeSkill(knowledge, 0, skills, 5, 100, 10.0f).learnt);
	EXPECT_FALSE(creature_watching::SeeSkill(knowledge, 0, skills, 5, 150, 10.0f).learnt);
	EXPECT_TRUE(creature_watching::SeeSkill(knowledge, 0, skills, 5, 160, 10.0f).learnt);
	EXPECT_TRUE(knowledge.skillsKnown[0]);
}

// A skill it knows, seen while too young, is ignored and not learnt, which tells it can't learn it yet; old enough, it
// is ignored as known
TEST(CreatureWatching, AKnownSkillSeenTooYoungIsNotLearntYet)
{
	const std::vector<creature_watching::SkillRule> skills {{.name = "Build", .watchSeconds = 6.0f, .minPhase = 4}};
	auto knowledge = creature_watching::StartKnowledge(skills, {});
	knowledge.skillsKnown[0] = true;
	const auto young = creature_watching::SeeSkill(knowledge, 0, skills, 3, 10, 10.0f);
	EXPECT_TRUE(young.ignored);
	EXPECT_FALSE(young.learnt);
	const auto grown = creature_watching::SeeSkill(knowledge, 0, skills, 4, 20, 10.0f);
	EXPECT_TRUE(grown.ignored);
	EXPECT_TRUE(grown.learnt);
}

// The stage of impressing a town, which the guide's next lesson sets, is all the game's tables: the desires each stage
// brings and takes away, summed from the first stage up (the game's lists copied here), and the skills whose least
// stage it is (using a totem, the game's third skill, watched 6 seconds from stage 9 on). The lesson's script asks the
// creature for nothing else (docs/wiki/project/progress/creature/development_phases.md)
TEST(CreatureDevelopment, TheImpressATownStageBringsTheWishToImpressWanderlustSadnessAndBringingThingsHome)
{
	const auto list = [](std::initializer_list<uint32_t> desires) {
		std::vector<Desire> out;
		std::ranges::transform(desires, std::back_inserter(out), [](uint32_t d) { return static_cast<Desire>(d); });
		return out;
	};
	const std::vector<creature_desires::PhaseDesires> phases {
	    {.add = list({5, 8, 9, 17, 18, 21, 24, 28, 35, 23})},
	    {.add = list({4, 6, 29, 38, 3})},
	    {.add = list({15, 19, 20, 36})},
	    {.add = list({14})},
	    {.add = list({33, 7})},
	    {.add = list({16, 37})},
	    {.add = list({16, 37})},
	    {.add = list({31})},
	    {},
	    {.add = list({0, 10, 27, 13})},
	    {.add = list({2})},
	};
	creature_desires::Desires before;
	creature_desires::ActivateForPhase(before, phases, 8);
	creature_desires::Desires after;
	creature_desires::ActivateForPhase(after, phases, 9);
	const std::array brought {Desire::Impress, Desire::Wanderlust, Desire::Sadness, Desire::BringStuffHome};
	for (size_t d = 0; d < creature_desires::k_DesireCount; ++d)
	{
		const auto desire = static_cast<Desire>(d);
		const bool isBrought = std::ranges::find(brought, desire) != brought.end();
		EXPECT_FALSE(before[desire].activated && isBrought) << d;
		EXPECT_EQ(after[desire].activated, before[desire].activated || isBrought) << d;
	}
	EXPECT_FALSE(after[Desire::Anger].activated);

	const std::vector<creature_watching::SkillRule> skills {
	    {.name = "Build", .watchSeconds = 6.0f, .minPhase = 11},
	    {.name = "UseField", .watchSeconds = 6.0f, .minPhase = 4},
	    {.name = "UseTotem", .watchSeconds = 6.0f, .minPhase = 9},
	};
	auto knowledge = creature_watching::StartKnowledge(skills, {});
	EXPECT_TRUE(creature_watching::SeeSkill(knowledge, 2, skills, 8, 10, 10.0f).ignored);
	EXPECT_FALSE(knowledge.skillsSeen[2].turn.has_value());
	EXPECT_FALSE(creature_watching::SeeSkill(knowledge, 2, skills, 9, 20, 10.0f).ignored);
	EXPECT_TRUE(creature_watching::SeeSkill(knowledge, 2, skills, 9, 80, 10.0f).learnt);
	EXPECT_TRUE(creature_watching::SeeSkill(knowledge, 0, skills, 9, 80, 10.0f).ignored);
}

// A creature learns from the villagers it sees from its third stage on, not under a script's control, with no plan or a
// plan that is not for one of its own needs and feelings (the game's list); the state a villager shows is its top state,
// what it goes on to while it waits for an animation, and nothing on its way to the storage pit for food more than 40 m
// from where it goes (docs/wiki/creature/mind.md#who-reports-a-sighting)
TEST(CreatureWatching, AVillagerOfAnotherPlayersOrANeutralTownRaisesTheWishToImpress)
{
	using creature_watching::RaisesWishToImpress;
	EXPECT_FALSE(RaisesWishToImpress(PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE));
	EXPECT_TRUE(RaisesWishToImpress(PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE));
	EXPECT_TRUE(RaisesWishToImpress(PlayerNames::NEUTRAL, PlayerNames::PLAYER_ONE));
	// a neutral town raises it even for a neutral creature
	EXPECT_TRUE(RaisesWishToImpress(PlayerNames::NEUTRAL, PlayerNames::NEUTRAL));
}

// Only a deed for anger done to a thing of the creature's own player lets its anger loose on its player's things
// (docs/wiki/creature/mimicry.md)
TEST(CreatureWatching, CopyingAngerAtAThingOfItsOwnPlayerLetsItsAngerLooseOnThem)
{
	using creature_watching::CopiesAngerAtOwnPlayer;
	constexpr auto k_Anger = static_cast<uint32_t>(creature_desires::Desire::Anger);
	constexpr auto k_Compassion = static_cast<uint32_t>(creature_desires::Desire::Compassion);
	EXPECT_TRUE(CopiesAngerAtOwnPlayer(k_Anger, PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE));
	EXPECT_FALSE(CopiesAngerAtOwnPlayer(k_Anger, PlayerNames::PLAYER_TWO, PlayerNames::PLAYER_ONE));
	EXPECT_FALSE(CopiesAngerAtOwnPlayer(k_Anger, PlayerNames::NEUTRAL, PlayerNames::PLAYER_ONE));
	// a thing with no player, or no thing
	EXPECT_FALSE(CopiesAngerAtOwnPlayer(k_Anger, std::nullopt, PlayerNames::PLAYER_ONE));
	// a deed for another desire
	EXPECT_FALSE(CopiesAngerAtOwnPlayer(k_Compassion, PlayerNames::PLAYER_ONE, PlayerNames::PLAYER_ONE));
}

TEST(CreatureWatching, AVillagerTeachesACreatureFreeToWatchWhatItsStateShows)
{
	using creature_desires::Desire;
	using creature_watching::StateShown;
	using creature_watching::WatchesVillagers;
	EXPECT_TRUE(WatchesVillagers(3, false, std::nullopt));
	EXPECT_FALSE(WatchesVillagers(2, false, std::nullopt));
	EXPECT_FALSE(WatchesVillagers(8, true, std::nullopt));
	constexpr std::array k_Busy {Desire::Impress,   Desire::Compassion, Desire::Anger,         Desire::Play,
	                             Desire::Hunger,    Desire::Fear,       Desire::Poo,           Desire::Tiredness,
	                             Desire::Puke,      Desire::Water,      Desire::RestoreHealth, Desire::BeFriends,
	                             Desire::GetWarmer, Desire::GetColder,  Desire::Scratch,       Desire::RunAwayFromPlayer,
	                             Desire::Rest,      Desire::Illness,    Desire::ObeyCreature,  Desire::Steal};
	for (size_t d = 0; d < creature_desires::k_DesireCount; ++d)
	{
		const auto desire = static_cast<Desire>(d);
		const bool busy = std::ranges::find(k_Busy, desire) != k_Busy.end();
		EXPECT_EQ(WatchesVillagers(8, false, desire), !busy) << d;
	}

	EXPECT_EQ(StateShown(VillagerStates::Fishing, VillagerStates::InvalidState, 0.0f), VillagerStates::Fishing);
	EXPECT_EQ(StateShown(VillagerStates::WaitForAnimation, VillagerStates::Building, 0.0f), VillagerStates::Building);
	EXPECT_EQ(StateShown(VillagerStates::GotoStoragePitForFood, VillagerStates::InvalidState, 40.0f),
	          VillagerStates::GotoStoragePitForFood);
	EXPECT_EQ(StateShown(VillagerStates::GotoStoragePitForFood, VillagerStates::InvalidState, 40.001f),
	          VillagerStates::DecideWhatToDo);
	EXPECT_EQ(StateShown(VillagerStates::WaitForAnimation, VillagerStates::GotoStoragePitForFood, 50.0f),
	          VillagerStates::DecideWhatToDo);
	EXPECT_EQ(StateShown(VillagerStates::GotoStoragePitForFood, VillagerStates::InvalidState,
	                     std::numeric_limits<float>::quiet_NaN()),
	          VillagerStates::GotoStoragePitForFood);
	// the distance is asked of that state only
	EXPECT_EQ(StateShown(VillagerStates::Fishing, VillagerStates::InvalidState, 100.0f), VillagerStates::Fishing);
}

TEST(CreatureWatching, LearnsAMiracleBySightingsAndSpecies)
{
	const std::vector<creature_watching::MiracleRule> miracles {{.name = "Heal", .timesToSee = 10, .minPhase = 8},
	                                                            {.name = "Food", .computerPlayersTeach = true}};
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	// Nothing is known from the start
	EXPECT_FALSE(knowledge.miraclesKnown[0]);
	EXPECT_FALSE(knowledge.miraclesKnown[1]);
	EXPECT_FLOAT_EQ(creature_watching::TimesNeeded(10, 1.5f), 15.0f);
	// Not rounded: a cow needs 1.7 times as many sightings
	EXPECT_FLOAT_EQ(creature_watching::TimesNeeded(9, 1.7f), 15.3f);
	uint32_t turn = 100;
	// Too young, it is told so and nothing counts
	const auto young = creature_watching::SeeMiracle(knowledge, 0, miracles, 7, turn, 3, 1.5f);
	EXPECT_TRUE(young.ignored);
	EXPECT_EQ(young.event, creature_watching::LearningEvent::TooYoung);
	EXPECT_FALSE(knowledge.miraclesKnown[0]);
	// The first sighting counts, and it knows about the miracle from then on
	EXPECT_NEAR(creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f).share, 0.2f, 1e-6f);
	EXPECT_TRUE(knowledge.miraclesKnown[0]);
	// Seen again within 50 turns it doesn't count, and the wait starts again from then
	turn += 10;
	EXPECT_NEAR(creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f).share, 0.2f, 1e-6f);
	turn += creature_watching::k_MiracleSightingTurns;
	EXPECT_NEAR(creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f).share, 0.2f, 1e-6f);
	for (int i = 0; i < 3; ++i)
	{
		turn += creature_watching::k_MiracleSightingTurns + 1;
		EXPECT_FALSE(creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f).learnt);
	}
	// Three quarters of the way, it is nearly learnt
	EXPECT_EQ(creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f).event,
	          creature_watching::LearningEvent::NearlyLearnt);
	turn += creature_watching::k_MiracleSightingTurns + 1;
	const auto learnt = creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f);
	EXPECT_TRUE(learnt.learnt);
	EXPECT_EQ(learnt.event, creature_watching::LearningEvent::Learnt);
	EXPECT_EQ(learnt.meter, 1.0f);
	// It goes on counting, and is told again
	turn += creature_watching::k_MiracleSightingTurns + 1;
	const auto again = creature_watching::SeeMiracle(knowledge, 0, miracles, 13, turn, 3, 1.5f);
	EXPECT_EQ(again.event, creature_watching::LearningEvent::Learnt);
	EXPECT_EQ(knowledge.miraclesSeen[0].count, 18u);
	// 18 is three beyond the 15 needed: the meter no longer shows it
	EXPECT_FALSE(again.meter.has_value());
}

TEST(CreatureWatching, APowerUpTeachesNothingBeforeItsMiracle)
{
	std::vector<creature_watching::MiracleRule> miracles(42, {.timesToSee = 10, .minPhase = 0});
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	// The fireball's first power-up before the fireball
	EXPECT_TRUE(creature_watching::SeeMiracle(knowledge, 2, miracles, 13, 100, 1, 1.0f).ignored);
	EXPECT_EQ(knowledge.miraclesSeen[2].count, 0u);
	(void)creature_watching::SeeMiracle(knowledge, 1, miracles, 13, 100, 1, 1.0f);
	EXPECT_FALSE(creature_watching::SeeMiracle(knowledge, 2, miracles, 13, 100, 1, 1.0f).ignored);
	// The thirst spell needs the skill of building
	EXPECT_TRUE(creature_watching::SeeMiracle(knowledge, 40, miracles, 13, 100, 1, 1.0f).ignored);
	ASSERT_EQ(creature_watching::MiraclePrerequisite(40)->kind, creature_watching::Prerequisite::Kind::Skill);
	EXPECT_FALSE(creature_watching::MiraclePrerequisite(19).has_value());
}

TEST(CreatureWatching, EveryMiraclesPrerequisiteIsTheGames)
{
	using Kind = creature_watching::Prerequisite::Kind;
	struct Row
	{
		size_t miracle;
		Kind kind;
		size_t index;
	};
	// The game's table of what each miracle needs first (docs/wiki/creature/mind.md#considering-a-sighting): the rows that need
	// something
	constexpr std::array<Row, 11> k_Rows {{
	    {.miracle = 2, .kind = Kind::Miracle, .index = 1},
	    {.miracle = 3, .kind = Kind::Miracle, .index = 1},
	    {.miracle = 5, .kind = Kind::Miracle, .index = 4},
	    {.miracle = 6, .kind = Kind::Miracle, .index = 4},
	    {.miracle = 8, .kind = Kind::Miracle, .index = 7},
	    {.miracle = 9, .kind = Kind::Miracle, .index = 8},
	    {.miracle = 11, .kind = Kind::Miracle, .index = 10},
	    {.miracle = 17, .kind = Kind::Miracle, .index = 16},
	    {.miracle = 18, .kind = Kind::Miracle, .index = 17},
	    {.miracle = 40, .kind = Kind::Skill, .index = 0},
	    {.miracle = 41, .kind = Kind::Skill, .index = 0},
	}};
	for (size_t miracle = 0; miracle < 42; ++miracle)
	{
		const auto needs = creature_watching::MiraclePrerequisite(miracle);
		const auto row = std::ranges::find(k_Rows, miracle, &Row::miracle);
		if (row == k_Rows.end())
		{
			EXPECT_FALSE(needs.has_value()) << miracle;
			continue;
		}
		ASSERT_TRUE(needs.has_value()) << miracle;
		EXPECT_EQ(needs->kind, row->kind) << miracle;
		EXPECT_EQ(needs->index, row->index) << miracle;
	}
}

TEST(CreatureWatching, TheTimesNeededAreAFloatProduct)
{
	// 15 times 1.2 in floats is 18 exactly, though in doubles it is a little more than 18
	EXPECT_EQ(creature_watching::TimesNeeded(15, 1.2f), 18.0f);
	EXPECT_GT(15.0 * static_cast<double>(1.2f), 18.0);
	const std::vector<creature_watching::MiracleRule> miracles {{.timesToSee = 15, .minPhase = 0}};
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	uint32_t turn = 100;
	for (uint32_t i = 1; i < 18; ++i)
	{
		EXPECT_FALSE(creature_watching::SeeMiracle(knowledge, 0, miracles, 0, turn, 1, 1.2f).learnt) << i;
		turn += creature_watching::k_MiracleSightingTurns + 1;
	}
	// Learnt at the eighteenth
	EXPECT_TRUE(creature_watching::SeeMiracle(knowledge, 0, miracles, 0, turn, 1, 1.2f).learnt);
	EXPECT_EQ(knowledge.miraclesSeen[0].count, 18u);
}

TEST(CreatureWatching, AMiracleCountsOnlyMoreThanFiftyTurnsAfterItWasLastSeen)
{
	const std::vector<creature_watching::MiracleRule> miracles {{.timesToSee = 100, .minPhase = 0}};
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	const auto& seen = knowledge.miraclesSeen[0];
	(void)creature_watching::SeeMiracle(knowledge, 0, miracles, 0, 100, 1, 1.0f);
	EXPECT_EQ(seen.count, 1u);
	// Exactly 50 turns later it doesn't count, but is the last sighting from then
	(void)creature_watching::SeeMiracle(knowledge, 0, miracles, 0, 150, 1, 1.0f);
	EXPECT_EQ(seen.count, 1u);
	EXPECT_EQ(seen.turn, 150u);
	// 51 turns after the last counts
	(void)creature_watching::SeeMiracle(knowledge, 0, miracles, 0, 201, 1, 1.0f);
	EXPECT_EQ(seen.count, 2u);
	EXPECT_EQ(seen.turn, 201u);
	// A last turn of 0 is never seen: the next sighting counts however soon it comes
	knowledge.miraclesSeen[0].turn = 0u;
	(void)creature_watching::SeeMiracle(knowledge, 0, miracles, 0, 10, 1, 1.0f);
	EXPECT_EQ(seen.count, 3u);
	EXPECT_EQ(seen.turn, 10u);
}

TEST(CreatureWatching, AnIgnoredSightingLeavesTheLastSightingAlone)
{
	std::vector<creature_watching::MiracleRule> miracles(3, {.timesToSee = 10, .minPhase = 8});
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	knowledge.miraclesSeen[1] = {.count = 2, .turn = 100u};
	knowledge.miraclesSeen[2] = {.count = 0, .turn = 40u};
	// Too young: neither the count nor the last turn moves, and it is not known about
	EXPECT_TRUE(creature_watching::SeeMiracle(knowledge, 1, miracles, 7, 300, 3, 1.0f).ignored);
	EXPECT_EQ(knowledge.miraclesSeen[1].count, 2u);
	EXPECT_EQ(knowledge.miraclesSeen[1].turn, 100u);
	EXPECT_FALSE(knowledge.miraclesKnown[1]);
	// The fireball's power-up while it doesn't know about the fireball: the same, and it is told nothing
	const auto early = creature_watching::SeeMiracle(knowledge, 2, miracles, 13, 300, 3, 1.0f);
	EXPECT_TRUE(early.ignored);
	EXPECT_FALSE(early.event.has_value());
	EXPECT_EQ(knowledge.miraclesSeen[2].count, 0u);
	EXPECT_EQ(knowledge.miraclesSeen[2].turn, 40u);
	EXPECT_FALSE(knowledge.miraclesKnown[2]);
}

TEST(CreatureWatching, AScriptTeachesAMiracleAsSeenEnoughTimesTheFractionDropped)
{
	// the times a species must see it, as a float, cut towards zero: 10 x 0.9f is just under 9 exactly, but 9 once
	// rounded to a float, so 9 sightings
	EXPECT_EQ(creature_watching::TaughtSightings(10, 0.9f), 9u);
	EXPECT_EQ(creature_watching::TaughtSightings(10, 1.35f), 13u);
	EXPECT_EQ(creature_watching::TaughtSightings(10, 1.5f), 15u);
	EXPECT_EQ(creature_watching::TaughtSightings(0, 4.0f), 0u);

	const std::vector<creature_watching::MiracleRule> miracles {{.name = "None"}, {.name = "Fireball", .timesToSee = 10}};
	auto knowledge = creature_watching::StartKnowledge({}, miracles);
	knowledge.miraclesSeen[1] = {.count = 2, .turn = 40u};
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 1, 1, true, miracles, 1.35f));
	EXPECT_TRUE(knowledge.miraclesKnown[1]);
	EXPECT_EQ(knowledge.miraclesSeen[1].count, 13u);
	// when it last saw it is not touched
	EXPECT_EQ(knowledge.miraclesSeen[1].turn, 40u);
	// taken away, it keeps its sightings
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 1, 1, false, miracles, 1.35f));
	EXPECT_FALSE(knowledge.miraclesKnown[1]);
	EXPECT_EQ(knowledge.miraclesSeen[1].count, 13u);
}

TEST(CreatureWatching, AScriptTeachesOrTakesAwayASkill)
{
	const std::vector<creature_watching::SkillRule> skills(6);
	auto knowledge = creature_watching::StartKnowledge(skills, {});
	knowledge.skillsSeen[4] = {.count = 3, .turn = 7u};
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 0, 4, true, {}, 1.0f));
	EXPECT_TRUE(knowledge.skillsKnown[4]);
	// how long it watched it is not touched
	EXPECT_EQ(knowledge.skillsSeen[4].count, 3u);
	EXPECT_EQ(knowledge.skillsSeen[4].turn, 7u);
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 0, 4, false, {}, 1.0f));
	EXPECT_FALSE(knowledge.skillsKnown[4]);
}

TEST(CreatureWatching, AScriptTeachesAnyActionNumberPastTheTablesAndLeavesOtherKindsAlone)
{
	const std::vector<creature_watching::SkillRule> skills(6);
	const std::vector<creature_watching::MiracleRule> miracles(2);
	auto knowledge = creature_watching::StartKnowledge(skills, miracles);
	const auto before = knowledge;
	// the scripts teach skill 6, one past the table's last row: the game's list takes it, as any action number
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 0, 6, true, miracles, 1.0f));
	ASSERT_EQ(knowledge.skillsKnown.size(), 7u);
	EXPECT_TRUE(knowledge.skillsKnown[6]);
	EXPECT_TRUE(creature_watching::Knows(knowledge, 0, 6));
	// a miracle past the table is known too, with no sightings to set
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 1, 2, true, miracles, 1.0f));
	EXPECT_TRUE(creature_watching::Knows(knowledge, 1, 2));
	EXPECT_EQ(knowledge.miraclesSeen.size(), before.miraclesSeen.size());
	// taken away past the end, it is absent already
	EXPECT_TRUE(creature_watching::SetKnows(knowledge, 0, 9, false, miracles, 1.0f));
	EXPECT_EQ(knowledge.skillsKnown.size(), 7u);
	// another kind is left alone
	const auto taught = knowledge;
	EXPECT_FALSE(creature_watching::SetKnows(knowledge, 2, 0, true, miracles, 1.0f));
	EXPECT_EQ(knowledge.skillsKnown, taught.skillsKnown);
	EXPECT_EQ(knowledge.miraclesKnown, taught.miraclesKnown);
	EXPECT_EQ(knowledge.miraclesSeen[0].count, 0u);
	EXPECT_EQ(knowledge.miraclesSeen[1].count, 0u);
}

TEST(CreatureWatching, MimicryStages)
{
	const std::vector<creature_watching::MimicRule> rules {
	    {.name = "Play with toy", .chance = 0.9f, .needsLearningLeash = false, .stageSteps = 1, .copiesDesire = true},
	    {.name = "Steal", .chance = 0.9f, .needsLearningLeash = true, .stageSteps = 1},
	    {.name = "Never", .chance = 0.0f, .needsLearningLeash = false, .stageSteps = 1},
	};
	std::optional<creature_watching::Mimicry> mimicry;
	const auto noExtra = [](uint32_t) { return 0u; };
	creature_watching::MimicConditions grown {.phase = 13};
	// A deed ranked 0 is never copied, and one that needs the learning leash not without it
	EXPECT_FALSE(creature_watching::StartMimicry(mimicry, 2, rules, grown, std::nullopt, 0, noExtra));
	EXPECT_FALSE(creature_watching::StartMimicry(mimicry, 1, rules, grown, std::nullopt, 0, noExtra));
	creature_watching::MimicConditions young {.phase = 2};
	EXPECT_FALSE(creature_watching::StartMimicry(mimicry, 0, rules, young, std::nullopt, 0, noExtra));
	// Nothing is rolled: a deed the creature may copy is copied
	ASSERT_TRUE(creature_watching::StartMimicry(mimicry, 0, rules, grown, 5u, 0, noExtra));
	// each stage ends with its one action finished
	uint32_t turn = 1;
	for (const auto stage : {creature_watching::MimicStage::Notice, creature_watching::MimicStage::CopyAction,
	                         creature_watching::MimicStage::CopyDesire})
	{
		ASSERT_TRUE(mimicry.has_value());
		EXPECT_EQ(mimicry->stage, stage);
		EXPECT_EQ(creature_watching::ProcessMimicry(mimicry, rules, turn, 1800, noExtra), stage);
		creature_watching::CountFinishedAction(mimicry);
		EXPECT_EQ(creature_watching::ProcessMimicry(mimicry, rules, turn + 1, 1800, noExtra), std::nullopt);
		turn += 2;
	}
	EXPECT_FALSE(mimicry.has_value());
}

// Carrying out plans

TEST(CreatureLearning, APlanIsAboutWhatItSaysElseItsThingForADesireThatLooksForAGoal)
{
	EXPECT_EQ(creature_learning::PlanActivity(4u, false, 9u), std::optional<uint32_t>(4u));
	EXPECT_EQ(creature_learning::PlanActivity(4u, true, 9u), std::optional<uint32_t>(4u));
	EXPECT_EQ(creature_learning::PlanActivity(std::nullopt, true, 9u), std::optional<uint32_t>(9u));
	EXPECT_EQ(creature_learning::PlanActivity(std::nullopt, false, 9u), std::nullopt);
	EXPECT_EQ(creature_learning::PlanActivity(std::nullopt, true, std::nullopt), std::nullopt);
}

TEST(CreaturePlanActions, BuildsAgendas)
{
	const auto random = [](uint32_t) { return 0u; };
	const auto* eat = creature_plan_actions::For("EatAfterExamining");
	ASSERT_NE(eat, nullptr);
	EXPECT_FALSE(creature_plan_actions::Agenda(*eat, std::nullopt, {}, {}, random).has_value());
	EXPECT_EQ(creature_plan_actions::Agenda(*eat, 3u, {}, {}, random)->size(), 3u);
	const auto* drink = creature_plan_actions::For("DrinkFromTheSea");
	ASSERT_NE(drink, nullptr);
	// The game's table puts no condition on drinking; with no place to drink its agenda can not be made
	EXPECT_TRUE(creature_plan_actions::Possible(*drink, {}));
	EXPECT_FALSE(creature_plan_actions::Agenda(*drink, std::nullopt, {}, {}, random).has_value());
	const auto* wave = creature_plan_actions::For("WaveAtPlayer");
	ASSERT_NE(wave, nullptr);
	creature_plan_actions::Situation situation {.camera = glm::vec2(0.0f, -100.0f)};
	EXPECT_EQ(creature_plan_actions::Agenda(*wave, std::nullopt, {}, situation, random)->size(), 2u);
	EXPECT_EQ(creature_plan_actions::For("PutOutFire"), nullptr);
}

TEST(CreaturePlanActions, TheBodilyActionsAndTheWaveAreOneActionWithNoFaceOfTheirOwn)
{
	// As the game's builders: sneezing, shivering, showing it is hot and scratching are one action each, and waving
	// turns to the camera and waves, looking at the camera through both; none of them pulls a face
	const auto random = [](uint32_t) { return 0u; };
	using creature_face::Cue;
	for (const auto& [action, animation] : std::array<std::pair<std::string_view, size_t>, 4> {
	         {{"Sneeze", 62}, {"Shiver", 59}, {"ShowHotness", 58}, {"Scratch", 60}}})
	{
		const auto* executor = creature_plan_actions::For(action);
		ASSERT_NE(executor, nullptr) << action;
		const auto agenda = creature_plan_actions::Agenda(*executor, std::nullopt, {}, {}, random);
		ASSERT_TRUE(agenda.has_value()) << action;
		ASSERT_EQ(agenda->size(), 1u) << action;
		EXPECT_EQ(agenda->front().kind, creature_mind::Step::Kind::Action) << action;
		EXPECT_EQ(agenda->front().animation, animation) << action;
		EXPECT_EQ(agenda->front().face, Cue::None) << action;
	}
	const auto* wave = creature_plan_actions::For("WaveAtPlayer");
	ASSERT_NE(wave, nullptr);
	EXPECT_FALSE(creature_plan_actions::Possible(*wave, {}));
	const creature_plan_actions::Situation situation {.camera = glm::vec2(0.0f, -100.0f)};
	const auto agenda = creature_plan_actions::Agenda(*wave, std::nullopt, {}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 2u);
	EXPECT_EQ((*agenda)[0].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ((*agenda)[1].animation, 72u);
	for (const auto& step : *agenda)
	{
		EXPECT_EQ(step.face, Cue::None);
		ASSERT_TRUE(step.gaze.has_value());
		EXPECT_TRUE(step.gaze->camera);
	}
}

TEST(CreaturePlanActions, BeingPatheticFollowsTheCameraFirstAndTheHowlIsItsOwnClip)
{
	// As the game's builders: being pathetic follows the camera's point of focus, turns to the camera and plays clip 74;
	// howling turns to the camera and plays clip 217; both look at the camera only while they follow and turn
	const auto random = [](uint32_t) { return 0u; };
	const creature_plan_actions::Situation situation {.camera = glm::vec2(0.0f, -100.0f), .height = 10.0f};
	const auto* pathetic = creature_plan_actions::For("BePatheticToPlayer");
	ASSERT_NE(pathetic, nullptr);
	EXPECT_FALSE(creature_plan_actions::Possible(*pathetic, {}));
	const auto plea = creature_plan_actions::Agenda(*pathetic, std::nullopt, {}, situation, random);
	ASSERT_TRUE(plea.has_value());
	ASSERT_EQ(plea->size(), 3u);
	EXPECT_EQ((*plea)[0].kind, creature_mind::Step::Kind::FollowCamera);
	EXPECT_EQ((*plea)[1].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	EXPECT_EQ((*plea)[2].animation, 74u);
	EXPECT_FALSE((*plea)[2].gaze.has_value());
	const auto* howl = creature_plan_actions::For("HowlAtPlayer");
	ASSERT_NE(howl, nullptr);
	EXPECT_FALSE(creature_plan_actions::Possible(*howl, {}));
	const auto call = creature_plan_actions::Agenda(*howl, std::nullopt, {}, situation, random);
	ASSERT_TRUE(call.has_value());
	ASSERT_EQ(call->size(), 2u);
	EXPECT_EQ((*call)[0].movement.kind, creature_mind::Movement::Kind::TurnToFace);
	ASSERT_TRUE((*call)[0].gaze.has_value());
	EXPECT_TRUE((*call)[0].gaze->camera);
	EXPECT_EQ((*call)[1].animation, 217u);
	EXPECT_FALSE((*call)[1].gaze.has_value());
}

TEST(CreatureMindTables, ADesiresAttributesAreReadToTheListsEndAtMostTen)
{
	using creature_tree::Attribute;
	// the list ends at its first entry with no attribute: what follows it is not read
	const std::array<uint32_t, 5> ended {1, 2, static_cast<uint32_t>(creature_tree::k_NoAttribute), 3, 4};
	EXPECT_EQ(creature_mind_tables::DesireAttributes(ended), (std::vector<Attribute> {Attribute(1), Attribute(2)}));
	// at most ten are read
	std::array<uint32_t, 12> many {};
	EXPECT_EQ(creature_mind_tables::DesireAttributes(many).size(), 10u);
}

TEST(CreaturePlanner, AsWhatItDoesStopsTheOtherActionsOfItsDesireAgeByTheTurnsItRan)
{
	// every other action the stopped plan's desire lists gains the turns it ran, an action listed twice twice; the
	// stopped one is left as it was, and the list ends at its first 0 or at a row past the table
	std::array<uint32_t, 4> turns {5, 7, 9, 0};
	creature_planner::AgeOnStop(turns, std::array<uint32_t, 4> {1, 2, 0, 3}, 2, 40);
	EXPECT_EQ(turns, (std::array<uint32_t, 4> {5, 47, 9, 0}));
	std::array<uint32_t, 3> twice {0, 0, 0};
	creature_planner::AgeOnStop(twice, std::array<uint32_t, 4> {1, 1, 9, 2}, 0, 10);
	EXPECT_EQ(twice, (std::array<uint32_t, 3> {0, 20, 0}));
}

TEST(CreaturePlanActions, EatingFromAPileGoesUpToItAndEatsAPortion)
{
	// The game's plan goes to within its distance of the pile, turns to face the pile itself, makes a portion from it and eats that
	const auto random = [](uint32_t) { return 0u; };
	const auto* pile = creature_plan_actions::For("EatFromFoodPile");
	ASSERT_NE(pile, nullptr);
	EXPECT_EQ(pile->target, creature_plan_actions::Target::FoodPile);
	const creature_plan_actions::Situation situation {.portionApproach = 6.0f};
	const auto agenda = creature_plan_actions::Agenda(*pile, 9u, {40.0f, 50.0f}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	ASSERT_EQ(agenda->size(), 4u);
	using creature_mind::Movement;
	using creature_mind::ObjectOrder;
	using creature_mind::Step;
	EXPECT_EQ((*agenda)[0].kind, Step::Kind::Move);
	EXPECT_EQ((*agenda)[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ((*agenda)[0].movement.point, glm::vec2(40.0f, 50.0f));
	EXPECT_EQ((*agenda)[0].movement.maxDistance, 6.0f);
	EXPECT_EQ((*agenda)[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ((*agenda)[1].movement.object, std::optional(9u));
	EXPECT_EQ((*agenda)[2].kind, Step::Kind::Object);
	EXPECT_EQ((*agenda)[2].order.kind, ObjectOrder::Kind::PickUpPortion);
	EXPECT_EQ((*agenda)[2].order.object, 9u);
	EXPECT_EQ((*agenda)[3].order.kind, ObjectOrder::Kind::Eat);
	EXPECT_EQ((*agenda)[3].effect, creature_mind::Effect::Eat);
	// none without a pile, and none holding something it can eat; holding anything else, it goes all the same
	EXPECT_FALSE(creature_plan_actions::Agenda(*pile, std::nullopt, {}, situation, random).has_value());
	EXPECT_FALSE(creature_plan_actions::Agenda(*pile, 9u, {}, {.holdingEatable = true}, random).has_value());
	const auto holding = creature_plan_actions::Agenda(*pile, 9u, {40.0f, 50.0f}, {.handFull = true}, random);
	ASSERT_TRUE(holding.has_value());
	EXPECT_EQ(holding->size(), 4u);
}

namespace
{
/// Checks a plan for eating from a storage pit, a field or a tree: going to the point within the distance, turning to
/// face the source a tenth of a second, letting go of what the plan acts on (when it does), a portion of the kind from
/// the source, and eating it, with no face of their own
void ExpectEatFrom(const std::vector<creature_mind::Step>& agenda, uint32_t source, glm::vec2 point, float distance,
                   bool clears, PotInfo portion)
{
	using creature_mind::Movement;
	using creature_mind::ObjectOrder;
	using creature_mind::Step;
	ASSERT_EQ(agenda.size(), clears ? 5u : 4u);
	EXPECT_EQ(agenda[0].kind, Step::Kind::Move);
	EXPECT_EQ(agenda[0].movement.kind, Movement::Kind::ToPoint);
	EXPECT_EQ(agenda[0].movement.point, point);
	EXPECT_EQ(std::bit_cast<uint32_t>(agenda[0].movement.maxDistance), std::bit_cast<uint32_t>(distance));
	EXPECT_EQ(agenda[1].kind, Step::Kind::Move);
	EXPECT_EQ(agenda[1].movement.kind, Movement::Kind::TurnToFaceObject);
	EXPECT_EQ(agenda[1].movement.object, source);
	EXPECT_EQ(std::bit_cast<uint32_t>(agenda[1].seconds), 0x3DCCCCCDu);
	const size_t take = clears ? 3 : 2;
	if (clears)
	{
		EXPECT_EQ(agenda[2].kind, Step::Kind::ClearObjectToActOn);
	}
	EXPECT_EQ(agenda[take].kind, Step::Kind::Object);
	EXPECT_EQ(agenda[take].order.kind, ObjectOrder::Kind::PickUpPortion);
	EXPECT_EQ(agenda[take].order.object, source);
	EXPECT_EQ(agenda[take].order.portion, portion);
	EXPECT_EQ(agenda[take + 1].order.kind, ObjectOrder::Kind::Eat);
	EXPECT_EQ(agenda[take + 1].effect, creature_mind::Effect::Eat);
	for (const auto& step : agenda)
	{
		EXPECT_EQ(step.face, creature_face::Cue::None);
	}
}
} // namespace

TEST(CreaturePlanActions, EatingFromAStoragePitGoesToItsFoodPileAndEatsAPortionOfWheat)
{
	// The pit is what the plan is done to; it goes to within its height and two fifths of the pit's food pile, the
	// product a float, faces the pile and takes the portion from it, whatever its hand holds
	const auto random = [](uint32_t) { return 0u; };
	const creature_plan_actions::Executor pit {.action = "EatFromStoragePit",
	                                           .build = creature_plan_actions::Build::EatFromStoragePit};
	creature_plan_actions::Situation situation {
	    .pitPile = 9u, .pitPilePoint = glm::vec2(40.0f, 50.0f), .height = 0.3f, .holdingEatable = true};
	auto agenda = creature_plan_actions::Agenda(pit, 5u, {1.0f, 2.0f}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	ExpectEatFrom(*agenda, 9u, {40.0f, 50.0f}, std::bit_cast<float>(0x3ED70A3Eu), true, PotInfo::WheatInHand);
	situation.height = 10.0f;
	agenda = creature_plan_actions::Agenda(pit, 5u, {1.0f, 2.0f}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	EXPECT_EQ((*agenda)[0].movement.maxDistance, 14.0f);
	// none without a food pile
	situation.pitPile.reset();
	EXPECT_FALSE(creature_plan_actions::Agenda(pit, 5u, {1.0f, 2.0f}, situation, random).has_value());
}

TEST(CreaturePlanActions, EatingFromAFieldGoesToWithinItsHeightAndEatsAPortionOfWheat)
{
	const auto random = [](uint32_t) { return 0u; };
	const creature_plan_actions::Executor field {.action = "EatFromContainer",
	                                             .build = creature_plan_actions::Build::EatFromField};
	creature_plan_actions::Situation situation {.handFull = true, .height = 1.7f};
	// holding something it cannot eat, it goes all the same
	auto agenda = creature_plan_actions::Agenda(field, 6u, {30.0f, -20.0f}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	ExpectEatFrom(*agenda, 6u, {30.0f, -20.0f}, 1.7f, true, PotInfo::WheatInHand);
	// holding something it can eat, it makes no agenda
	situation.holdingEatable = true;
	EXPECT_FALSE(creature_plan_actions::Agenda(field, 6u, {30.0f, -20.0f}, situation, random).has_value());
}

TEST(CreaturePlanActions, EatingFromATreeGoesToWithinTheRadiiAndEatsAPortionOfFruit)
{
	// Within (the tree's radius + its own) x 1.2, as a pile's: 6.1 + 4.3 rounds to 0x41266666, times 1.2 to 0x4147AE15
	const auto random = [](uint32_t) { return 0u; };
	const creature_plan_actions::Executor tree {.action = "EatFromTree", .build = creature_plan_actions::Build::EatFromTree};
	creature_plan_actions::Situation situation {.handFull = true, .portionApproach = creature_eating::PileApproach(6.1f, 4.3f)};
	auto agenda = creature_plan_actions::Agenda(tree, 4u, {-5.0f, 8.0f}, situation, random);
	ASSERT_TRUE(agenda.has_value());
	ExpectEatFrom(*agenda, 4u, {-5.0f, 8.0f}, std::bit_cast<float>(0x4147AE15u), false, PotInfo::TreeFruitInHand);
	situation.holdingEatable = true;
	EXPECT_FALSE(creature_plan_actions::Agenda(tree, 4u, {-5.0f, 8.0f}, situation, random).has_value());
}

TEST(CreaturePlanActions, ThePlannerGivesTheEatingAgendasTheCreaturesHeightOrRadii)
{
	using creature_plan_actions::Build;
	// The rest, home and temple actions, the sacrifice, stealing for the temple and eating from a storage pit or a field go
	// by the creature's height
	for (const auto build : {Build::GoHomeToRecover, Build::GoHome, Build::RunHome, Build::EnterTemple, Build::PrayAtTemple,
	                         Build::Sacrifice, Build::StealAndPutByTemple, Build::EatFromStoragePit, Build::EatFromField,
	                         // and, as the original's builders read the creature's height too: looking another creature
	                         // over, the two temple dances, bringing things home and the thefts for a town
	                         Build::InspectCreature, Build::DanceOutsideTemple, Build::DanceAroundThing, Build::BringHome,
	                         Build::BringFoodHome, Build::TakeFieldFoodHome, Build::StealAndPutInTown,
	                         Build::StealFoodFromStore, Build::StealWoodFromStore, Build::SleepAtHome, Build::WaveAt})
	{
		EXPECT_TRUE(creature_plan_actions::WalksByItsHeight(build)) << static_cast<int>(build);
		EXPECT_FALSE(creature_plan_actions::ApproachesByRadii(build)) << static_cast<int>(build);
	}
	// eating from a food pile or a tree by the two radii
	for (const auto build : {Build::EatPortion, Build::EatFromTree})
	{
		EXPECT_TRUE(creature_plan_actions::ApproachesByRadii(build)) << static_cast<int>(build);
		EXPECT_FALSE(creature_plan_actions::WalksByItsHeight(build)) << static_cast<int>(build);
	}
	// and the others by neither
	for (const auto build : {Build::Emote, Build::Hurl, Build::SitDown, Build::Eat})
	{
		EXPECT_FALSE(creature_plan_actions::WalksByItsHeight(build)) << static_cast<int>(build);
		EXPECT_FALSE(creature_plan_actions::ApproachesByRadii(build)) << static_cast<int>(build);
	}
}

TEST(CreaturePlanActions, AHungryCreatureMayEatFromAStoragePitAFieldOrATree)
{
	// The game's table names eating from a field "EatFromContainer"
	struct Row
	{
		std::string_view action;
		creature_plan_actions::Target target;
		creature_plan_actions::Build build;
	};
	constexpr std::array k_Rows {
	    Row {"EatFromStoragePit", creature_plan_actions::Target::StoragePitWithFood,
	         creature_plan_actions::Build::EatFromStoragePit},
	    Row {"EatFromContainer", creature_plan_actions::Target::FieldWithFood, creature_plan_actions::Build::EatFromField},
	    Row {"EatFromTree", creature_plan_actions::Target::TreeBigEnough, creature_plan_actions::Build::EatFromTree},
	};
	for (const auto& row : k_Rows)
	{
		const auto* executor = creature_plan_actions::For(row.action);
		ASSERT_NE(executor, nullptr) << row.action;
		EXPECT_EQ(executor->target, row.target) << row.action;
		EXPECT_EQ(executor->build, row.build) << row.action;
		EXPECT_EQ(executor->activity, creature_mind::Activity::Eat) << row.action;
	}
}

TEST(CreaturePlanActions, ACreatureRunsFromWhatFrightensIt)
{
	// Other creatures, bats, vultures, lions and miracles, not villagers
	const auto* run = creature_plan_actions::For("RunAwayFromObject");
	ASSERT_NE(run, nullptr);
	EXPECT_EQ(run->target, creature_plan_actions::Target::Frightening);
}

// The model of what is learnt

TEST(CreatureMindModel, LearningRebuildsTrees)
{
	creature_desires::Desires desires;
	auto learnt = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::Goal, Desire::Hunger,
	                           {.belief = Thing(k_Food, 0), .feedback = -1.0f}, k_HungerAttributes);
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::Goal, Desire::Hunger,
	                           {.belief = Thing(k_Villager, 1), .feedback = 1.0f}, k_HungerAttributes);
	const auto& tree = learnt.trees[0][static_cast<size_t>(Desire::Hunger)];
	EXPECT_LT(creature_tree::Evaluate(tree, Thing(k_Food, 0)), 0.0f);
	EXPECT_GT(creature_tree::Evaluate(tree, Thing(k_Villager, 1)), 0.0f);
	for (int i = 0; i < 12; ++i)
	{
		creature_mind_model::Think(learnt, "thought");
	}
	EXPECT_EQ(learnt.thoughts.size(), creature_mind_model::k_MaxThoughts);
}

// A new mind's opinion of each action starts as the action table has it, in the table's order
TEST(CreatureMindModel, ANewMindsOpinionsStartAsTheActionTableHasThem)
{
	auto info = std::make_unique<InfoConstants>();
	info->creatureAction.at(1).startingOpinion = 0.25f;
	info->creatureAction.at(7).startingOpinion = -0.5f;
	const auto tables = creature_mind_tables::Build(*info);
	const auto opinions = creature_mind_tables::StartingOpinions(tables);
	ASSERT_EQ(opinions.size(), tables.actions.size());
	creature_desires::Desires desires;
	const auto learnt = creature_mind_model::Fresh(desires, opinions, {});
	ASSERT_EQ(learnt.opinions.size(), tables.actions.size());
	EXPECT_FLOAT_EQ(learnt.opinions.at(0), 0.0f);
	EXPECT_FLOAT_EQ(learnt.opinions.at(1), 0.25f);
	EXPECT_FLOAT_EQ(learnt.opinions.at(7), -0.5f);
	EXPECT_EQ(learnt.turnsSinceDone.size(), tables.actions.size());
}

// The skills a creature learns by watching are the six rows of the game's table, in its order: each its name, the
// seconds it must watch and the stage it must have reached, as the original reads them
// (docs/wiki/project/progress/creature/learning_by_observation.md)
TEST(CreatureMindModel, TheSkillsToLearnByWatchingAreTheSixRowsOfTheTable)
{
	auto info = std::make_unique<InfoConstants>();
	ASSERT_EQ(info->creatireActionKnownAboutEntry.size(), 6u);
	auto& building = info->creatireActionKnownAboutEntry.at(0);
	building.field0x0.fill('\0');
	building.field0x0.at(0) = 'B';
	building.field0x48 = 12.5f;
	building.field0x50 = 3;
	auto& dancing = info->creatireActionKnownAboutEntry.at(5);
	dancing.field0x48 = 4.0f;
	dancing.field0x50 = 8;
	// the other fields are not the watch's
	dancing.field0x44 = 99;
	dancing.field0x4c = 77;
	const auto tables = creature_mind_tables::Build(*info);
	ASSERT_EQ(tables.skills.size(), 6u);
	EXPECT_EQ(tables.skills.at(0).name, "B");
	EXPECT_FLOAT_EQ(tables.skills.at(0).watchSeconds, 12.5f);
	EXPECT_EQ(tables.skills.at(0).minPhase, 3u);
	EXPECT_TRUE(tables.skills.at(5).name.empty());
	EXPECT_FLOAT_EQ(tables.skills.at(5).watchSeconds, 4.0f);
	EXPECT_EQ(tables.skills.at(5).minPhase, 8u);
	EXPECT_FLOAT_EQ(tables.skills.at(1).watchSeconds, 0.0f);
	EXPECT_EQ(tables.skills.at(1).minPhase, 0u);
}

// As the original saves its examples: every lesson about a thing is of the kind that teaches its tree (1 for the
// first tree, 2 for the second), with no action and no place; the starting lesson brings its own kind
TEST(CreatureMindModel, ALessonIsKeptWithTheKindThatTeachesItsTree)
{
	creature_desires::Desires desires;
	auto learnt = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::Goal, Desire::Hunger,
	                           {.belief = Thing(k_Food, 0), .feedback = -1.0f}, k_HungerAttributes);
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::ActOn, Desire::Anger,
	                           {.belief = Thing(k_Villager, 1), .feedback = 0.5f}, k_HungerAttributes);
	const auto& first = learnt.episodes[0][static_cast<size_t>(Desire::Hunger)];
	const auto& second = learnt.episodes[1][static_cast<size_t>(Desire::Anger)];
	ASSERT_EQ(first.size(), 1u);
	ASSERT_EQ(second.size(), 1u);
	EXPECT_EQ(first[0].saved, (std::array<int32_t, 4> {1, 0, 0, 0}));
	EXPECT_EQ(second[0].saved, (std::array<int32_t, 4> {2, 0, 0, 0}));
	// the starting lesson keeps the kind it brings, whichever tree it is taught to
	creature_mind_model::Learn(learnt, creature_mind_model::TreeKind::Goal, Desire::Hunger,
	                           creature_mind_model::StartingLesson(), k_HungerAttributes);
	EXPECT_EQ(first.back().saved, (std::array<int32_t, 4> {2, 0, 0, 0}));
}

// A new creature's starting lesson, as the original's (its numbers read from the game's code): one example on the
// hunger act-on tree, an enemy villager, alive and not on fire, with the feedback 0.8

TEST(CreatureMindModel, TheStartingLessonIsAnEnemyVillagerGoodToEat)
{
	const auto lesson = creature_mind_model::StartingLesson();
	EXPECT_EQ(lesson.belief.type, k_Villager);
	EXPECT_EQ(creature_tree::ToSlots(lesson.belief), (std::vector<uint32_t> {1, 0, 0, 0, 0, 0, 6, 0, 0, 1, 1}));
	EXPECT_EQ(lesson.feedback, 0x1.99999ap-1f); // 0.8
	EXPECT_EQ(lesson.saved, (std::array<int32_t, 4> {2, 0, 0, 0}));
}

TEST(CreatureMindModel, ANewCreatureFindsEveryThingAsGoodToEatAsTheLessonsStep)
{
	creature_desires::Desires desires;
	auto learnt = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::TeachStartingLesson(learnt, k_HungerAttributes);
	const auto hunger = static_cast<size_t>(Desire::Hunger);
	const auto actOn = static_cast<size_t>(creature_mind_model::TreeKind::ActOn);
	ASSERT_EQ(learnt.episodes[actOn][hunger].size(), 1u);
	// One example makes a single leaf: 0.8 falls into the step 0.6, the first within a quarter of it
	const auto& tree = learnt.trees[actOn][hunger];
	EXPECT_EQ(creature_tree::Evaluate(tree, Thing(k_Villager, 1)), 0x1.333334p-1f); // 0.6
	EXPECT_EQ(creature_tree::Evaluate(tree, Thing(k_Food, 0)), 0x1.333334p-1f);
	// Nothing else learns from it
	for (size_t k = 0; k < creature_mind_model::k_TreeKinds; ++k)
	{
		for (size_t d = 0; d < creature_desires::k_DesireCount; ++d)
		{
			EXPECT_EQ(learnt.episodes[k][d].size(), k == actOn && d == hunger ? 1u : 0u);
		}
	}
}

TEST(CreatureMindModel, TheStartingLessonIsOnlyForACreatureThatKnowsNothingAboutWhatToEat)
{
	creature_desires::Desires desires;
	auto learnt = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::TeachStartingLesson(learnt, k_HungerAttributes);
	creature_mind_model::TeachStartingLesson(learnt, k_HungerAttributes);
	const auto hunger = static_cast<size_t>(Desire::Hunger);
	const auto goal = static_cast<size_t>(creature_mind_model::TreeKind::Goal);
	const auto actOn = static_cast<size_t>(creature_mind_model::TreeKind::ActOn);
	EXPECT_EQ(learnt.episodes[actOn][hunger].size(), 1u);
	auto taught = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::Learn(taught, creature_mind_model::TreeKind::ActOn, Desire::Hunger,
	                           {.belief = Thing(k_Food, 0), .feedback = -1.0f}, k_HungerAttributes);
	creature_mind_model::TeachStartingLesson(taught, k_HungerAttributes);
	ASSERT_EQ(taught.episodes[actOn][hunger].size(), 1u);
	EXPECT_EQ(taught.episodes[actOn][hunger][0].feedback, -1.0f);
	// What it knows of hunger's goals is no lesson about what to eat
	auto ofGoals = creature_mind_model::Fresh(desires, 10, {});
	creature_mind_model::Learn(ofGoals, creature_mind_model::TreeKind::Goal, Desire::Hunger,
	                           {.belief = Thing(k_Food, 0), .feedback = -1.0f}, k_HungerAttributes);
	creature_mind_model::TeachStartingLesson(ofGoals, k_HungerAttributes);
	EXPECT_EQ(ofGoals.episodes[goal][hunger].size(), 1u);
	ASSERT_EQ(ofGoals.episodes[actOn][hunger].size(), 1u);
	EXPECT_EQ(ofGoals.episodes[actOn][hunger][0].feedback, creature_mind_model::k_StartingLessonFeedback);
}

// Which tree a lesson teaches, as the original's lesson chooser answers for each kind (run in the original): a lesson
// about what the plan was for teaches the goal tree, one about what it was done to the act-on tree, the lessons about
// the desire and about the action no tree, nor does a kind past the last

TEST(CreatureMindModel, ALessonAboutWhatThePlanWasForTeachesTheGoalTreeOneAboutWhatItWasDoneToTheActOnTree)
{
	using creature_mind_model::LessonKind;
	using creature_mind_model::TreeKind;
	EXPECT_FALSE(creature_mind_model::TreeOf(static_cast<int32_t>(LessonKind::Desire)).has_value());
	EXPECT_EQ(creature_mind_model::TreeOf(static_cast<int32_t>(LessonKind::Goal)), TreeKind::Goal);
	EXPECT_EQ(creature_mind_model::TreeOf(static_cast<int32_t>(LessonKind::ActOn)), TreeKind::ActOn);
	EXPECT_FALSE(creature_mind_model::TreeOf(static_cast<int32_t>(LessonKind::Opinion)).has_value());
	EXPECT_FALSE(creature_mind_model::TreeOf(4).has_value());
	EXPECT_FALSE(creature_mind_model::TreeOf(-1).has_value());
	// The kinds are kept in a mind file as these numbers, the starting lesson's as 2
	EXPECT_EQ(static_cast<int32_t>(LessonKind::Goal), 1);
	EXPECT_EQ(static_cast<int32_t>(LessonKind::ActOn), 2);
	EXPECT_EQ(creature_mind_model::StartingLesson().saved[0], static_cast<int32_t>(LessonKind::ActOn));
}

// The lessons a remembered plan teaches about its things, as the original's: what it was for in the goal tree, what it
// was done to in the act-on tree, both with the whole feedback; nothing about what it used. What it was done to is
// not taught when that was the creature itself, and is taught when it was the goal itself. For the toilet only the
// second is held within a half.

TEST(CreatureMindModel, APlanTeachesWhatItWasForToTheGoalTreeAndWhatItWasDoneToToTheActOnTree)
{
	using creature_learning::ThingLessons;
	constexpr uint32_t k_Self = 7;
	const creature_learning::Context plan {
	    .desire = Desire::Compassion,
	    .object = 5,
	    .belief = Thing(k_Villager, 1),
	    .used = 6,
	    .about = 9,
	    .aboutBelief = Thing(k_Food, 0),
	};
	const auto lessons = ThingLessons(plan, k_Self, -0.8f);
	EXPECT_EQ(lessons.goal, -0.8f);
	EXPECT_EQ(lessons.actOn, -0.8f);

	// Done to itself: only what it was for
	auto onItself = plan;
	onItself.object = k_Self;
	const auto toItself = ThingLessons(onItself, k_Self, 1.0f);
	EXPECT_TRUE(toItself.goal.has_value());
	EXPECT_FALSE(toItself.actOn.has_value());

	// Done to its goal: both
	auto onGoal = plan;
	onGoal.object = 9;
	const auto toGoal = ThingLessons(onGoal, k_Self, 1.0f);
	EXPECT_TRUE(toGoal.goal.has_value());
	EXPECT_TRUE(toGoal.actOn.has_value());

	// No goal: only what it was done to, held within a half for the toilet
	auto toilet = plan;
	toilet.desire = Desire::Poo;
	toilet.about.reset();
	toilet.aboutBelief.reset();
	const auto poo = ThingLessons(toilet, k_Self, -0.9f);
	EXPECT_FALSE(poo.goal.has_value());
	EXPECT_EQ(poo.actOn, -0.5f);
	EXPECT_EQ(ThingLessons(toilet, k_Self, 0.3f).actOn, 0.3f);
	// Only the second is held
	toilet.aboutBelief = Thing(k_Food, 0);
	EXPECT_EQ(ThingLessons(toilet, k_Self, 0.9f).goal, 0.9f);

	// Nothing known of either: no lesson
	const auto none = ThingLessons({.desire = Desire::Hunger, .object = 5}, k_Self, 1.0f);
	EXPECT_FALSE(none.goal.has_value());
	EXPECT_FALSE(none.actOn.has_value());
}

// What a creature thinks its player wants (Creature/PerceivedDesires.h): the clamped add and its guards, the fade, the
// dominant desire taken and forgotten, whether it sees a point; and the mind's side with a fake leash:
// only the player's own creature, and only when it sees the point, the feedback's desires, and the town needs passed on
// by the game's handler

namespace
{
map_coords::MapCoords At(float x, float z)
{
	return map_coords::FromMetres(glm::vec2(x, z));
}
} // namespace

TEST(PerceivedDesires, TheWeightIsAddedThenHeldBetweenNoneAndOne)
{
	PerceivedDesires desires;
	Increase(desires, 2, 0.75f);
	EXPECT_FLOAT_EQ(desires.player[2], 0.75f);
	Increase(desires, 2, 0.75f);
	EXPECT_EQ(desires.player[2], 1.0f);
	Increase(desires, 2, -1.5f);
	EXPECT_EQ(desires.player[2], 0.0f);
	// not a number is none
	Increase(desires, 3, std::numeric_limits<float>::quiet_NaN());
	EXPECT_EQ(desires.player[3], 0.0f);
	IncreaseTown(desires, 0, 0.5f);
	IncreaseTown(desires, 0, 0.75f);
	EXPECT_EQ(desires.town[0], 1.0f);
	IncreaseTown(desires, 0, -2.0f);
	EXPECT_EQ(desires.town[0], 0.0f);
}

TEST(PerceivedDesires, ADesireOutOfItsArrayIsNothing)
{
	PerceivedDesires desires;
	Increase(desires, 39, 0.5f);
	Increase(desires, 40, 0.5f);
	Increase(desires, -1, 0.5f);
	IncreaseTown(desires, 16, 0.25f);
	IncreaseTown(desires, 17, 0.25f);
	IncreaseTown(desires, -1, 0.25f);
	PerceivedDesires expected;
	expected.player[39] = 0.5f;
	expected.town[16] = 0.25f;
	EXPECT_EQ(desires.player, expected.player);
	EXPECT_EQ(desires.town, expected.town);
}

TEST(PerceivedDesires, EveryValueFadesEachTurn)
{
	PerceivedDesires desires;
	desires.player.fill(1.0f);
	desires.town.fill(0.5f);
	Fade(desires);
	for (const auto value : desires.player)
	{
		EXPECT_EQ(value, k_TurnFade);
	}
	for (const auto value : desires.town)
	{
		EXPECT_EQ(value, 0.5f * k_TurnFade);
	}
}

TEST(PerceivedDesires, TheDominantIsTheLastActivatedOneWantedAndThoseFoundAreForgotten)
{
	PerceivedDesires desires;
	Increase(desires, 1, 0.2f);
	Increase(desires, 2, 0.9f);
	Increase(desires, 5, 0.3f);
	desires.player[7] = -0.5f;
	const auto activated = [](size_t desire) { return desire != 5; };
	EXPECT_EQ(TakeDominant(desires, activated), 2u);
	EXPECT_EQ(desires.player[1], 0.0f);
	EXPECT_EQ(desires.player[2], 0.0f);
	// not activated, or not wanted at all: kept and not taken
	EXPECT_FLOAT_EQ(desires.player[5], 0.3f);
	EXPECT_EQ(desires.player[7], -0.5f);
	EXPECT_FALSE(TakeDominant(desires, activated).has_value());
}

TEST(PerceivedDesires, ACreatureSeesTwoThirdsOfAHalfTurnEitherWayOrInItsCell)
{
	EXPECT_TRUE(CanSeePos(0, 0x2AA, false));
	EXPECT_FALSE(CanSeePos(0, 0x2AB, false));
	EXPECT_TRUE(CanSeePos(0x2AA, 0, false));
	// across the turn's end: the difference folds once past a half turn
	EXPECT_TRUE(CanSeePos(0x7FF, 0x2A9, false));
	EXPECT_TRUE(CanSeePos(0, 0x556, false));
	EXPECT_FALSE(CanSeePos(0, 0x555, false));
	// a half turn exactly does not fold
	EXPECT_FALSE(CanSeePos(0, 0x400, false));
	EXPECT_TRUE(CanSeePos(0, 0x400, true));
}

TEST(PerceivedDesires, WhereItLooksOnTheMap)
{
	const float alongX = std::numbers::pi_v<float> / 2.0f;
	EXPECT_TRUE(CanSeePos(alongX, At(105.0f, 105.0f), At(205.0f, 105.0f)));
	EXPECT_FALSE(CanSeePos(alongX, At(105.0f, 105.0f), At(5.0f, 105.0f)));
	// behind it, in its own cell
	EXPECT_TRUE(CanSeePos(alongX, At(105.0f, 105.0f), At(101.0f, 105.0f)));
	EXPECT_FALSE(CanSeePos(alongX, At(105.0f, 105.0f), At(99.0f, 105.0f)));
	// a body yaw of 0 looks along -z
	EXPECT_TRUE(CanSeePos(0.0f, At(105.0f, 105.0f), At(105.0f, 5.0f)));
	EXPECT_FALSE(CanSeePos(0.0f, At(105.0f, 105.0f), At(105.0f, 205.0f)));
}

TEST(PerceivedDesires, ItLooksWhereItsHeadLooksUnlessAtNothingOrWhereItStands)
{
	const glm::vec3 here(100.0f, 3.0f, 100.0f);
	EXPECT_EQ(LookYaw(std::nullopt, here, 0.25f), 0.25f);
	EXPECT_EQ(LookYaw(glm::vec3(0.0f), here, 0.25f), 0.25f);
	EXPECT_EQ(LookYaw(here, here, 0.25f), 0.25f);
	EXPECT_FLOAT_EQ(LookYaw(glm::vec3(150.0f, 0.0f, 100.0f), here, 0.25f), std::numbers::pi_v<float> / 2.0f);
	EXPECT_FLOAT_EQ(LookYaw(glm::vec3(100.0f, 9.0f, 50.0f), here, 0.25f), 0.0f);
}

namespace
{
/// A registry of its own, the player's creature behind a fake leash, and the minds made by the test
class PerceivedDesiresMindTest: public ::testing::Test
{
protected:
	PerceivedDesiresMindTest()
	{
		leash = &static_cast<FakeLeash&>(Locator::leashSystem::emplace<FakeLeash>(log));
		auto& registry = test::creature_world::World::Registry();
		creature = registry.Create();
		registry.Assign<Transform>(creature, glm::vec3(105.0f, 0.0f, 105.0f), glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<CreatureMindState>(creature);
		auto& moving = registry.Assign<CreatureLocomotion>(creature);
		// a heading of minus a quarter turn faces +x
		moving.started = true;
		moving.heading = -std::numbers::pi_v<float> / 2.0f;
		leash->playersCreature = creature;
	}

	[[nodiscard]] const CreatureMindState& Mind() const
	{
		return std::as_const(test::creature_world::World::Registry()).Get<CreatureMindState>(creature);
	}

	test::creature_world::World world;
	CallLog log;
	const test::RestoreService<Locator::leashSystem> restoreLeash;
	FakeLeash* leash {nullptr};
	entt::entity creature {entt::null};
	ecs::systems::CreatureMindSystem minds;
};
} // namespace

TEST_F(PerceivedDesiresMindTest, ThePlayersCreatureTakesItTheWantsWhatItSees)
{
	minds.EmpathiseWithPlayer(PlayerNames::PLAYER_ONE, CreatureDesires::Compassion, 0.5f, glm::vec3(205.0f, 0.0f, 105.0f));
	minds.EmpathiseWithTownDesire(PlayerNames::PLAYER_ONE, TownDesireInfo::ForWood, 0.5f, glm::vec3(205.0f, 0.0f, 105.0f));
	EXPECT_EQ(Mind().perceivedDesires.player[1], 0.5f);
	EXPECT_EQ(Mind().perceivedDesires.town[1], 0.5f);
}

TEST_F(PerceivedDesiresMindTest, WhatItCannotSeeChangesNothing)
{
	minds.EmpathiseWithPlayer(PlayerNames::PLAYER_ONE, CreatureDesires::Compassion, 0.5f, glm::vec3(5.0f, 0.0f, 105.0f));
	minds.EmpathiseWithTownDesire(PlayerNames::PLAYER_ONE, TownDesireInfo::ForWood, 0.5f, glm::vec3(5.0f, 0.0f, 105.0f));
	EXPECT_EQ(Mind().perceivedDesires.player, PerceivedDesires {}.player);
	EXPECT_EQ(Mind().perceivedDesires.town, PerceivedDesires {}.town);
}

TEST_F(PerceivedDesiresMindTest, APlayerWithNoCreatureOrNoLeashChangesNothing)
{
	leash->playersCreature = std::nullopt;
	minds.EmpathiseWithPlayer(PlayerNames::PLAYER_ONE, CreatureDesires::Anger, 0.5f, glm::vec3(205.0f, 0.0f, 105.0f));
	Locator::leashSystem::reset();
	minds.EmpathiseWithPlayer(PlayerNames::PLAYER_ONE, CreatureDesires::Anger, 0.5f, glm::vec3(205.0f, 0.0f, 105.0f));
	EXPECT_EQ(Mind().perceivedDesires.player[2], 0.0f);
}

TEST_F(PerceivedDesiresMindTest, AStrokeShowsCompassionAndASlapAngerByHowHard)
{
	minds.ReceiveFeedback(creature, 0.25f);
	minds.ReceiveFeedback(creature, -0.75f);
	// too slight to count
	minds.ReceiveFeedback(creature, 0.01f);
	EXPECT_EQ(Mind().perceivedDesires.player[1], 0.25f);
	EXPECT_EQ(Mind().perceivedDesires.player[2], 0.75f);
}

TEST_F(PerceivedDesiresMindTest, AnyFeedbackFirstStopsWhatItWasDoing)
{
	for (const float feedback : {0.25f, -0.75f, 0.01f})
	{
		auto& mind = test::creature_world::World::Registry().Get<CreatureMindState>(creature);
		mind.planActive = true;
		mind.planner.current = creature_planner::Plan {.desire = Desire::Hunger, .action = 12, .priority = 5.0f};
		minds.ReceiveFeedback(creature, feedback);
		EXPECT_FALSE(Mind().planActive);
		EXPECT_FALSE(Mind().planner.current.has_value());
	}
}

// A creature a script made from another learns nothing from feedback: it stops what it was doing, and that is all
TEST_F(PerceivedDesiresMindTest, ACreatureThatLearnsNothingFromFeedbackOnlyStops)
{
	test::creature_world::World::Registry().AssignState<CreatureLearningOff>(creature);
	const float attitude = Mind().attitudeToPlayer;
	for (const float feedback : {0.25f, -0.75f, 0.01f})
	{
		auto& mind = test::creature_world::World::Registry().Get<CreatureMindState>(creature);
		mind.planActive = true;
		mind.planner.current = creature_planner::Plan {.desire = Desire::Hunger, .action = 12, .priority = 5.0f};
		minds.ReceiveFeedback(creature, feedback);
		EXPECT_FALSE(Mind().planActive);
		EXPECT_FALSE(Mind().planner.current.has_value());
	}
	EXPECT_EQ(Mind().perceivedDesires.player, PerceivedDesires {}.player);
	EXPECT_EQ(Mind().attitudeToPlayer, attitude);
}

TEST_F(PerceivedDesiresMindTest, FeedbackThatOnlyMovesTheAttitudeLeavesTheRestAsItWas)
{
	const float attitude = Mind().attitudeToPlayer;
	minds.UpdateAttitudeFromFeedback(creature, -0.5f);
	// it takes its player to want anger and cools to the player, as a slap would
	EXPECT_EQ(Mind().perceivedDesires.player[2], 0.5f);
	EXPECT_LT(Mind().attitudeToPlayer, attitude);
	// but it was not given feedback: nothing remembers it, and it goes on with what it was doing
	EXPECT_FALSE(Mind().lastFeedback.has_value());
}

TEST_F(PerceivedDesiresMindTest, TheGamesHandlerPassesTheTownNeedOnToTheMinds)
{
	const test::RestoreService<Locator::creatureMindSystem> restoreMind;
	CallLog heard;
	Locator::creatureMindSystem::emplace<FakeMind>(heard);
	ecs::creature_mimic::AddMimicEventHandlers(Locator::events::value());
	auto& registry = test::creature_world::World::Registry();
	const auto villager = registry.Create();
	registry.Assign<Transform>(villager, glm::vec3(4.0f, 0.5f, 8.0f), glm::mat3(1.0f), glm::vec3(1.0f));

	ecs::creature_mimic::EmpathiseWithTownDesire(PlayerNames::PLAYER_TWO, TownDesireInfo::ForFood, 0.5f, villager);
	ecs::creature_mimic::EmpathiseWithTownDesire(std::nullopt, TownDesireInfo::ForFood, 0.5f, villager);

	ASSERT_EQ(heard.size(), 1u);
	EXPECT_EQ(heard.front().name, "mind.EmpathiseWithTownDesire");
	EXPECT_EQ(heard.front().args,
	          (std::vector<float> {static_cast<float>(PlayerNames::PLAYER_TWO), 0.0f, 0.5f, 4.0f, 0.5f, 8.0f}));
}

// A creature's compassion for a town

namespace
{
namespace town_compassion = creature_town_compassion;

/// A town that wants food (0), wood (1) and protection (3), in that order, and relaxation (15) last; its other desires
/// have no actions or aren't felt
struct FakeTown
{
	std::array<float, town_compassion::k_TownDesireCount> felt {};
	std::vector<uint32_t> order {0, 1, 3, 15, 2, 4};
	town_compassion::DesireActions actions {};

	FakeTown()
	{
		felt.at(0) = 0.8f;
		felt.at(1) = 0.5f;
		felt.at(3) = 0.3f;
		felt.at(15) = 0.2f;
		actions.at(0) = {29, 28};
		actions.at(1) = {32};
		actions.at(3) = {286};
		actions.at(4) = {38, 101};
		actions.at(15) = {288};
	}
};

std::function<uint32_t(uint32_t)> Always(uint32_t value)
{
	return [value](uint32_t) { return value; };
}
} // namespace

TEST(CreatureTownCompassion, ATownsDesiresToHelpWithRunInItsOrderToTheFirstItDoesntFeel)
{
	FakeTown town;
	EXPECT_EQ(town_compassion::DesiresToHelp(town.order, town.felt, town.actions), (std::vector<uint32_t> {0, 1, 3, 15}));
	// Mercy has actions but isn't felt: the list stops there, even with desires after it
	town.order = {0, 4, 1};
	EXPECT_EQ(town_compassion::DesiresToHelp(town.order, town.felt, town.actions), (std::vector<uint32_t> {0}));
	// Desires without actions are passed over, felt or not
	town.felt.at(2) = 0.9f;
	town.order = {2, 1};
	EXPECT_EQ(town_compassion::DesiresToHelp(town.order, town.felt, town.actions), (std::vector<uint32_t> {1}));
}

TEST(CreatureTownCompassion, ItTakesUpTheFirstDesireAndRemembersMostOfHowMuchTheTownFeelsIt)
{
	const FakeTown town;
	const auto desires = town_compassion::DesiresToHelp(town.order, town.felt, town.actions);
	town_compassion::State state;
	town_compassion::Settle(state, desires, town.felt);
	ASSERT_EQ(state.desire, 0u);
	EXPECT_FLOAT_EQ(state.remembered, 0.8f * 0.85f);
	EXPECT_EQ(town_compassion::Actions(state, town.actions, std::nullopt), (std::vector<uint32_t> {29, 28}));
	// One it is already helping with stays
	state.desire = 3;
	town_compassion::Settle(state, desires, town.felt);
	EXPECT_EQ(state.desire, 3u);
	// With nothing to help with, nothing changes
	state.desire = 7;
	town_compassion::Settle(state, {}, town.felt);
	EXPECT_EQ(state.desire, 7u);
}

TEST(CreatureTownCompassion, ItMovesOnAsItPlansOnlyWhenCompassionLeadsAndHalfAMinuteHasGone)
{
	town_compassion::State state {.lastTurn = 100};
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, true, false, 130));
	EXPECT_TRUE(town_compassion::MovesOnWhilePlanning(state, true, false, 131));
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, false, false, 131));
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, true, true, 131));
	state.choosesFreely = false;
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, true, false, 131));

	const FakeTown town;
	const auto desires = town_compassion::DesiresToHelp(town.order, town.felt, town.actions);
	town_compassion::State going {.desire = 15, .index = 3, .timesKept = 2};
	town_compassion::MoveOnWhilePlanning(going, desires, town.felt, 500);
	EXPECT_EQ(going.desire, 0u);
	EXPECT_EQ(going.index, 0u);
	EXPECT_EQ(going.lastTurn, 500u);
	EXPECT_EQ(going.timesKept, 0u);
	town_compassion::MoveOn(going, {}, town.felt);
	EXPECT_FALSE(going.desire.has_value());
}

TEST(CreatureTownCompassion, HavingHelpedItStaysWithADesireTheTownStillFeelsMoreAFewTimes)
{
	FakeTown town;
	const auto desires = town_compassion::DesiresToHelp(town.order, town.felt, town.actions);
	town_compassion::State state;
	town_compassion::Settle(state, desires, town.felt);
	// The town still wants food more than it remembered: with the low toss it stays three times more
	for (uint32_t times = 1; times <= 3; ++times)
	{
		town_compassion::FinishedHelping(state, desires, town.felt, 10 * times, Always(0));
		EXPECT_EQ(state.desire, 0u);
		EXPECT_EQ(state.timesKept, times);
		EXPECT_EQ(state.lastTurn, 10 * times);
	}
	town_compassion::FinishedHelping(state, desires, town.felt, 40, Always(0));
	EXPECT_EQ(state.desire, 1u);
	EXPECT_EQ(state.timesKept, 0u);
	EXPECT_FLOAT_EQ(state.remembered, 0.5f * 0.85f);
	// Once the town feels it no more than remembered, it moves on at once
	town.felt.at(1) = 0.4f;
	town_compassion::FinishedHelping(state, desires, town.felt, 50, Always(1));
	EXPECT_EQ(state.desire, 3u);
	// It never stays with relaxation
	state = {.desire = 15, .index = 3, .remembered = 0.0f};
	town_compassion::FinishedHelping(state, desires, town.felt, 60, Always(1));
	EXPECT_EQ(state.desire, 0u);
	// Held to a desire by the leash, it doesn't move on
	state = {.desire = 1, .index = 1, .choosesFreely = false};
	town_compassion::FinishedHelping(state, desires, town.felt, 70, Always(1));
	EXPECT_EQ(state.desire, 1u);
	EXPECT_EQ(state.lastTurn, 0u);
}

TEST(CreatureTownCompassion, ALeashTiedToADesireFlagHoldsItToThatDesireUntilTheLeashKeyUntiesIt)
{
	const FakeTown town;
	const auto desires = town_compassion::DesiresToHelp(town.order, town.felt, town.actions);
	town_compassion::State state {.desire = 0, .index = 2, .remembered = 0.5f, .lastTurn = 40, .timesKept = 1};
	// Tied to the wood flag: it helps with wood and chooses no more, the rest kept
	town_compassion::TiedToFlag(state, 1, town.actions);
	EXPECT_EQ(state.desire, 1u);
	EXPECT_FALSE(state.choosesFreely);
	EXPECT_EQ(state.index, 2u);
	EXPECT_FLOAT_EQ(state.remembered, 0.5f);
	EXPECT_EQ(state.lastTurn, 40u);
	EXPECT_EQ(state.timesKept, 1u);
	// Held there, it doesn't move on as it plans or once it has helped
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, true, false, 500));
	town_compassion::FinishedHelping(state, desires, town.felt, 500, Always(1));
	EXPECT_EQ(state.desire, 1u);
	// A flag whose desire has no actions, or no desire, leaves it helping with none and choosing freely
	town_compassion::TiedToFlag(state, 2, town.actions);
	EXPECT_FALSE(state.desire.has_value());
	EXPECT_TRUE(state.choosesFreely);
	state = {.desire = 3, .choosesFreely = false};
	town_compassion::TiedToFlag(state, town_compassion::k_TownDesireCount, town.actions);
	EXPECT_FALSE(state.desire.has_value());
	EXPECT_TRUE(state.choosesFreely);
	// The leash key's untie frees it
	town_compassion::TiedToFlag(state, 3, town.actions);
	town_compassion::UntiedFromFlag(state);
	EXPECT_FALSE(state.desire.has_value());
	EXPECT_TRUE(state.choosesFreely);
}

TEST(CreatureTownCompassion, HurtPeopleMakeItThinkOfHealingFirstOnceItHasSeenHealingEnough)
{
	EXPECT_TRUE(town_compassion::HealFirst(1, false, 7.0f, 10.0f, Always(0)));
	EXPECT_FALSE(town_compassion::HealFirst(1, false, 7.0f, 10.0f, Always(1)));
	EXPECT_FALSE(town_compassion::HealFirst(1, false, 6.0f, 10.0f, Always(0)));
	EXPECT_FALSE(town_compassion::HealFirst(0, false, 10.0f, 10.0f, Always(0)));
	EXPECT_FALSE(town_compassion::HealFirst(1, true, 10.0f, 10.0f, Always(0)));

	const FakeTown town;
	const town_compassion::State state {.desire = 0};
	EXPECT_EQ(town_compassion::Actions(state, town.actions, 101u), (std::vector<uint32_t> {101, 28}));
	// Healing comes first even with no desire to help with
	EXPECT_EQ(town_compassion::Actions({}, town.actions, 101u), (std::vector<uint32_t> {101}));
}

TEST(CreatureTownCompassion, TheListEndsAtADesireFeltByNothingAndHealingFirstAsksAShareStrictlyAboveTheMark)
{
	FakeTown town;
	// a desire felt by a value that compares with nothing ends the list, as one felt not at all does
	town.felt.at(1) = std::numeric_limits<float>::quiet_NaN();
	EXPECT_EQ(town_compassion::DesiresToHelp(town.order, town.felt, town.actions), (std::vector<uint32_t> {0}));
	// the town's count of hurt people may fall below none: that is nobody hurt
	EXPECT_FALSE(town_compassion::HealFirst(-1, false, 10.0f, 10.0f, Always(0)));
	// the share strictly above six tenths: six tenths itself is not enough
	EXPECT_FALSE(town_compassion::HealFirst(1, false, 6.0f, 10.0f, Always(0)));
	EXPECT_TRUE(town_compassion::HealFirst(1, false, 6.5f, 10.0f, Always(0)));
	// a miracle that needs no sightings: any sighting is more than enough, none at all is no number and is not
	EXPECT_TRUE(town_compassion::HealFirst(1, false, 1.0f, 0.0f, Always(0)));
	EXPECT_FALSE(town_compassion::HealFirst(1, false, 0.0f, 0.0f, Always(0)));
}

TEST(CreatureTownCompassion, TakingUpCompassionForATownStartsTheHalfMinuteAfresh)
{
	town_compassion::State state {.lastTurn = 100};
	EXPECT_TRUE(town_compassion::MovesOnWhilePlanning(state, true, false, 200));
	town_compassion::StartHalfMinute(state, 190);
	EXPECT_FALSE(town_compassion::MovesOnWhilePlanning(state, true, false, 200));
	EXPECT_TRUE(town_compassion::MovesOnWhilePlanning(state, true, false, 221));
}

TEST(CreatureTownCompassion, AMemberOfTheTownIsChosenForTheDistanceWithNoLimitOnHowFar)
{
	using creature_planner::ObjectCandidate;
	// compassion weighs the distance by 0.02: 250 m off is still worth 0.98 of itself
	constexpr float k_Weight = 0.02f;
	const std::vector<ObjectCandidate> far {{.id = 1, .distance = 250.0f, .usefulness = 0.1f}};
	EXPECT_EQ(creature_planner::BestActOn(far, k_Weight), 0u);
	// the best for the distance, the first of equals
	const std::vector<ObjectCandidate> two {{.id = 1, .distance = 50.0f, .usefulness = 0.1f},
	                                        {.id = 2, .distance = 50.0f, .usefulness = 0.1f},
	                                        {.id = 3, .distance = 10.0f, .usefulness = 0.05f}};
	EXPECT_EQ(creature_planner::BestActOn(two, k_Weight), 0u);
	// nothing worth nothing, nor out of reach of a creature kept within an area
	const std::vector<ObjectCandidate> none {{.id = 1, .distance = 10.0f, .usefulness = 0.0f},
	                                         {.id = 2, .distance = 10.0f, .usefulness = 0.1f, .outOfReach = true}};
	EXPECT_FALSE(creature_planner::BestActOn(none, k_Weight).has_value());
	EXPECT_FALSE(creature_planner::BestActOn({}, k_Weight).has_value());
}

TEST(CreatureTownCompassion, WhatACreatureMakesOfATown)
{
	EXPECT_EQ(town_compassion::ReligiousBelief(0.19f), 0u);
	EXPECT_EQ(town_compassion::ReligiousBelief(0.2f), 1u);
	EXPECT_EQ(town_compassion::ReligiousBelief(0.5f), 2u);
	EXPECT_EQ(town_compassion::ReligiousBelief(0.6f), 3u);
	EXPECT_EQ(town_compassion::ReligiousBelief(9.0f), 3u);
	EXPECT_EQ(town_compassion::NeedsMost(4), 4u);
	EXPECT_EQ(town_compassion::NeedsMost(-1), 16u);
	EXPECT_EQ(town_compassion::TownSize(19), 0u);
	EXPECT_EQ(town_compassion::TownSize(20), 1u);
	EXPECT_EQ(town_compassion::TownSize(40), 2u);
}

TEST(CreatureLearning, TheSixthActionMakesItForgetTheOldest)
{
	std::vector<creature_learning::Context> contexts;
	for (uint32_t i = 0; i < creature_learning::k_MaxContexts; ++i)
	{
		EXPECT_FALSE(creature_learning::Remember(contexts, {.action = i, .ordered = i == 0}).has_value());
		creature_learning::Finished(contexts, false);
	}
	const auto forgotten = creature_learning::Remember(contexts, {.action = 9});
	ASSERT_TRUE(forgotten.has_value());
	EXPECT_EQ(forgotten->action, 0u);
	EXPECT_TRUE(forgotten->ordered);
	EXPECT_EQ(contexts.size(), creature_learning::k_MaxContexts);
	EXPECT_EQ(contexts.front().action, 1u);
	EXPECT_EQ(contexts.back().action, 9u);
	// An action that never finished gives its place to the next, and nothing is forgotten
	EXPECT_FALSE(creature_learning::Remember(contexts, {.action = 10}).has_value());
	EXPECT_EQ(contexts.back().action, 10u);
}

TEST(CreatureLearning, AForgottenForcedActionTeachesApprovalWhenItsDesireLearnsFromThem)
{
	constexpr float k_Approval = 0.3f;
	const creature_learning::DesireRules approves {.approvesOrders = true};
	const creature_learning::DesireRules ignores {.approvesOrders = false};
	const creature_learning::Context ordered {.action = 4, .running = false, .ordered = true};
	const creature_learning::Context ownChoice {.action = 4, .running = false};
	EXPECT_EQ(creature_learning::ForgottenOrderApproval(ordered, approves, k_Approval), k_Approval);
	EXPECT_FALSE(creature_learning::ForgottenOrderApproval(ordered, ignores, k_Approval).has_value());
	EXPECT_FALSE(creature_learning::ForgottenOrderApproval(ownChoice, approves, k_Approval).has_value());
	// Watched by the player but chosen by itself, it teaches nothing either
	auto seen = ownChoice;
	seen.seen = true;
	EXPECT_FALSE(creature_learning::ForgottenOrderApproval(seen, approves, k_Approval).has_value());
	// A stroke or a slap for it does not stop the approval
	auto slapped = ordered;
	slapped.credited = -1.0f;
	EXPECT_EQ(creature_learning::ForgottenOrderApproval(slapped, approves, k_Approval), k_Approval);
}

TEST(CreatureTownCompassion, ATownsBeliefInACreaturesPlayerIsNoneForACreatureOfNoPlayer)
{
	const std::array<float, 8> beliefs {0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f};
	EXPECT_EQ(town_compassion::ReligiousBeliefIn(beliefs, 1), 2u);
	EXPECT_EQ(town_compassion::ReligiousBeliefIn(beliefs, 7), 3u);
	EXPECT_EQ(town_compassion::ReligiousBeliefIn(beliefs, 0), 0u);
	// the player past the seven and the neutral one: a creature that belongs to nobody
	EXPECT_EQ(town_compassion::ReligiousBeliefIn(beliefs, 8), 0u);
}

// As the original: told what the creature wants while it does its newest action, the player has been told of that
// action, and a step's end seen far enough marks it seen; an action already finished takes neither, and a new one starts
// with neither (docs/wiki/creature/mind.md, the seen mark)
TEST(CreatureLearning, ToldAndSeenAtAStepsEndMarkOnlyTheActionUnderWay)
{
	std::vector<creature_learning::Context> contexts;
	creature_learning::ToldWhileDoing(contexts);
	creature_learning::SeenAtAStepsEnd(contexts);
	EXPECT_TRUE(contexts.empty());
	creature_learning::Remember(contexts, {.action = 1, .windowSeconds = 20.0f});
	EXPECT_FALSE(contexts.back().told);
	creature_learning::ToldWhileDoing(contexts);
	EXPECT_TRUE(contexts.back().told);
	EXPECT_FALSE(contexts.back().seen);
	creature_learning::SeenAtAStepsEnd(contexts);
	EXPECT_TRUE(contexts.back().seen);
	// finished out of view, it stays seen; its successor starts with neither mark
	creature_learning::Finished(contexts, false);
	EXPECT_TRUE(contexts.back().seen);
	creature_learning::Remember(contexts, {.action = 2, .windowSeconds = 20.0f});
	EXPECT_FALSE(contexts.back().told);
	EXPECT_FALSE(contexts.back().seen);
	// once finished, neither mark comes
	creature_learning::Finished(contexts, false);
	creature_learning::ToldWhileDoing(contexts);
	creature_learning::SeenAtAStepsEnd(contexts);
	EXPECT_FALSE(contexts.back().told);
	EXPECT_FALSE(contexts.back().seen);
}
