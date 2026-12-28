/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The pick's placement verifier (ECS/PlacementVerify.h): a thing the walk tests against what the pick's grid filed.

#include <cmath>

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <entt/entity/entity.hpp>
#include <gtest/gtest.h>

#include "ECS/PlacementVerify.h"

using namespace openblack::ecs::placement_verify;

namespace
{
constexpr float k_Cell = 20.0f;

/// A reader's filed things, by entity
struct FakeGrid
{
	std::unordered_map<entt::entity, FiledGeometry> filed;
	[[nodiscard]] FiledFn Fn() const
	{
		return [this](entt::entity entity) -> std::optional<FiledGeometry> {
			const auto found = filed.find(entity);
			return found != filed.end() ? std::optional(found->second) : std::nullopt;
		};
	}
};
} // namespace

TEST(PlacementVerify, AThingFiledWithItsCircleInCellsCoveringItIsRight)
{
	FakeGrid grid;
	const auto tree = entt::entity {3};
	grid.filed[tree] = {.centreXZ = {105.0f, 47.0f}, .radius = 4.0f, .firstCell = {5, 2}, .lastCell = {5, 2}};
	const Check check({}, grid.Fn(), k_Cell);
	EXPECT_FALSE(check.Tested(tree, {.centreXZ = {105.0f, 47.0f}, .radius = 4.0f}).has_value());
}

TEST(PlacementVerify, AThingMovedWithoutATellIsUnstampedUnlessItWasTold)
{
	FakeGrid grid;
	const auto villager = entt::entity {8};
	grid.filed[villager] = {.centreXZ = {105.0f, 47.0f}, .radius = 1.0f, .firstCell = {5, 2}, .lastCell = {5, 2}};
	const WalkGeometry moved {.centreXZ = {106.0f, 47.0f}, .radius = 1.0f};
	const auto report = Check({}, grid.Fn(), k_Cell).Tested(villager, moved);
	ASSERT_TRUE(report.has_value());
	EXPECT_EQ(report->finding, Finding::Unstamped);
	// told since the reader's last take: it may differ
	const std::vector pending {entt::entity {2}, villager};
	EXPECT_FALSE(Check(pending, grid.Fn(), k_Cell).Tested(villager, moved).has_value());
	// a radius a bit off is a move too (compared bit for bit)
	EXPECT_TRUE(Check({}, grid.Fn(), k_Cell)
	                .Tested(villager, {.centreXZ = {105.0f, 47.0f}, .radius = std::nextafter(1.0f, 2.0f)})
	                .has_value());
}

TEST(PlacementVerify, AThingNeverFiledIsUnfiledAndCellsShortOfItsCircleAreFound)
{
	FakeGrid grid;
	const auto rock = entt::entity {5};
	EXPECT_EQ(Check({}, grid.Fn(), k_Cell).Tested(rock, {.centreXZ = {10.0f, 10.0f}, .radius = 2.0f})->finding,
	          Finding::Unfiled);
	// its circle reaches the next cell along x, filed in one only
	grid.filed[rock] = {.centreXZ = {39.0f, 10.0f}, .radius = 2.0f, .firstCell = {1, 0}, .lastCell = {1, 0}};
	EXPECT_EQ(Check({}, grid.Fn(), k_Cell).Tested(rock, {.centreXZ = {39.0f, 10.0f}, .radius = 2.0f})->finding,
	          Finding::CellsShort);
	// a thing kept in the reader's own list has no cells to cover it
	grid.filed[rock].linear = true;
	EXPECT_FALSE(Check({}, grid.Fn(), k_Cell).Tested(rock, {.centreXZ = {39.0f, 10.0f}, .radius = 2.0f}).has_value());
}

TEST(PlacementVerify, EachThingIsToldOnceAndItsLineSaysWhy)
{
	Findings findings;
	const Report report {.entity = entt::entity {12},
	                     .finding = Finding::Unstamped,
	                     .walk = {.centreXZ = {1.0f, 2.0f}, .radius = 3.0f},
	                     .filed = FiledGeometry {.centreXZ = {1.5f, 2.0f}, .radius = 3.0f}};
	EXPECT_TRUE(findings.IsNew(report));
	EXPECT_FALSE(findings.IsNew(report));
	const auto line = Findings::Describe(report);
	EXPECT_NE(line.find("thing 12 moved without telling the placement log"), std::string::npos) << line;
	EXPECT_NE(line.find("filed (1.500, 2.000) r 3.000"), std::string::npos) << line;
	findings.Clear();
	EXPECT_TRUE(findings.IsNew(report));
}
