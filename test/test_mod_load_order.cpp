/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <map>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader/LoadOrder.h"

using namespace mod_loader;

namespace
{
LoadCandidate Mod(std::string id, std::vector<std::string> required = {}, std::string version = "1.0.0")
{
	return LoadCandidate {.id = std::move(id), .version = std::move(version), .required = std::move(required)};
}
} // namespace

TEST(ModLoadOrder, ARequirementIsAnIdWithOptionalBounds)
{
	const auto plain = ParseRequirement("grass");
	ASSERT_TRUE(plain.has_value());
	EXPECT_EQ(plain->id, "grass");
	EXPECT_TRUE(plain->bounds.empty());
	const auto range = ParseRequirement(" render_plus >= 1.2 < 2 ");
	ASSERT_TRUE(range.has_value());
	EXPECT_EQ(range->id, "render_plus");
	EXPECT_EQ(range->range, ">= 1.2 < 2");
	ASSERT_EQ(range->bounds.size(), 2U);
	EXPECT_EQ(range->bounds[0].comparison, ">=");
	EXPECT_EQ(range->bounds[0].version, "1.2");
	EXPECT_EQ(range->bounds[1].comparison, "<");
	EXPECT_EQ(ParseRequirement("grass==1.0")->bounds.at(0).comparison, "=");
	EXPECT_FALSE(ParseRequirement("").has_value());
	EXPECT_FALSE(ParseRequirement("Grass").has_value());
	EXPECT_FALSE(ParseRequirement("grass ~ 1").has_value());
	EXPECT_FALSE(ParseRequirement("grass >= one").has_value());
}

TEST(ModLoadOrder, VersionsComparePartByPart)
{
	EXPECT_EQ(CompareVersions("1.2", "1.2.0"), 0);
	EXPECT_LT(CompareVersions("1.2.0", "1.10.0"), 0);
	EXPECT_GT(CompareVersions("2", "1.99"), 0);
	EXPECT_EQ(CompareVersions("1.0.0-beta", "1.0.0"), 0);
	EXPECT_LT(CompareVersions("", "0.1"), 0);
	const auto range = *ParseRequirement("grass >= 1.2 < 2");
	EXPECT_TRUE(MeetsBounds("1.2.0", range));
	EXPECT_TRUE(MeetsBounds("1.9", range));
	EXPECT_FALSE(MeetsBounds("1.1.9", range));
	EXPECT_FALSE(MeetsBounds("2.0", range));
	EXPECT_TRUE(MeetsBounds("anything", *ParseRequirement("grass")));
}

TEST(ModLoadOrder, ModsLoadAfterWhatTheyRequireTheFreeOnesById)
{
	auto before = Mod("zeta");
	before.loadBefore = {"beta", "not_here"};
	auto after = Mod("alpha");
	after.loadAfter = {"gamma", "not_here"};
	const auto plan =
	    PlanLoadOrder({Mod("plantas", {"grass >= 1.0"}), Mod("grass"), Mod("gamma"), Mod("beta", {"plantas"}), before, after});
	EXPECT_TRUE(plan.refused.empty());
	EXPECT_EQ(plan.order, (std::vector<std::string> {"gamma", "alpha", "grass", "plantas", "zeta", "beta"}));
}

TEST(ModLoadOrder, AMissingOrOutOfRangeRequirementRefusesTheModAndItsDependents)
{
	const auto plan = PlanLoadOrder({Mod("grass", {}, "0.9"), Mod("plantas", {"grass >= 1.0"}), Mod("flowers", {"plantas"}),
	                                 Mod("lonely", {"missing"}), Mod("typo", {"Grass!"}), Mod("free")});
	EXPECT_EQ(plan.order, (std::vector<std::string> {"free", "grass"}));
	EXPECT_EQ(plan.refused, (std::map<std::string, std::string> {
	                            {"flowers", "it requires plantas, which is refused"},
	                            {"lonely", "it requires missing, which is not switched on"},
	                            {"plantas", "it requires grass >= 1.0, and grass is 0.9"},
	                            {"typo", "its requires entry \"Grass!\" is not a mod id with an optional range (such as "
	                                     "\"grass >= 1.0\")"},
	                        }));
}

TEST(ModLoadOrder, EveryModOfACycleIsRefusedAndTheModsRequiringThem)
{
	auto soft = Mod("soft_a");
	soft.loadAfter = {"soft_b"};
	auto other = Mod("soft_b");
	other.loadAfter = {"soft_a"};
	auto follower = Mod("follower");
	follower.loadAfter = {"ring_a"};
	const auto plan = PlanLoadOrder({Mod("ring_a", {"ring_c"}), Mod("ring_b", {"ring_a"}), Mod("ring_c", {"ring_b"}),
	                                 Mod("self", {"self"}), Mod("user", {"ring_b"}), soft, other, follower});
	EXPECT_EQ(plan.order, (std::vector<std::string> {"follower"}));
	EXPECT_EQ(plan.refused.at("ring_a"), "it is in a cycle of requires and load order: ring_a, ring_b, ring_c");
	EXPECT_EQ(plan.refused.at("ring_c"), "it is in a cycle of requires and load order: ring_a, ring_b, ring_c");
	EXPECT_EQ(plan.refused.at("self"), "it is in a cycle of requires and load order: self");
	EXPECT_EQ(plan.refused.at("soft_b"), "it is in a cycle of requires and load order: soft_a, soft_b");
	EXPECT_EQ(plan.refused.at("user"), "it requires ring_b, which is refused");
	EXPECT_EQ(plan.refused.size(), 7U);
}

TEST(ModLoadOrder, AModRefusedBeforeTheOrderTakesItsDependentsWithIt)
{
	auto later = Mod("later");
	later.refused = "its scripts are written for the SDK's API level 2, the game's is 1";
	const auto plan = PlanLoadOrder({later, Mod("user", {"later"})});
	EXPECT_TRUE(plan.order.empty());
	EXPECT_EQ(plan.refused.at("later"), "its scripts are written for the SDK's API level 2, the game's is 1");
	EXPECT_EQ(plan.refused.at("user"), "it requires later, which is refused");
}
