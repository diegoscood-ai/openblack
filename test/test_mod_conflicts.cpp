/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModConflicts.h"

using namespace openblack::mod_conflicts;

TEST(ModConflicts, AThingTwoModsChangeIsAConflictTheLaterWins)
{
	const std::vector<Claim> claims = {
	    {.mod = "hd_meshes", .thing = "Data/AllMeshes.g3d"}, {.mod = "hd_meshes", .thing = "Data/Textures/grass.tga"},
	    {.mod = "herds", .thing = "animal base:Pig hunger"}, {.mod = "pigs", .thing = "animal base:Pig hunger"},
	    {.mod = "rounded", .thing = "data\\allmeshes.G3D"},  {.mod = "pigs", .thing = "animal base:Pig hunger"},
	};
	const auto conflicts = Find(claims);
	ASSERT_EQ(conflicts.size(), 2u);
	// a file's path without its case or its slashes' kind
	EXPECT_EQ(conflicts[0], (Conflict {.thing = "Data/AllMeshes.g3d", .mods = {"hd_meshes", "rounded"}}));
	EXPECT_EQ(conflicts[0].Winner(), "rounded");
	// a mod claiming a thing twice is in it once
	EXPECT_EQ(conflicts[1], (Conflict {.thing = "animal base:Pig hunger", .mods = {"herds", "pigs"}}));
	EXPECT_EQ(Of(conflicts, "pigs").size(), 1u);
	EXPECT_EQ(Of(conflicts, "hd_meshes").size(), 1u);
	EXPECT_TRUE(Of(conflicts, "nobody").empty());
}

TEST(ModConflicts, AThingOneModChangesAloneIsNone)
{
	const std::vector<Claim> claims = {{.mod = "a", .thing = "x"}, {.mod = "a", .thing = "x"}, {.mod = "b", .thing = "y"}};
	EXPECT_TRUE(Find(claims).empty());
	EXPECT_TRUE(Find({}).empty());
}
