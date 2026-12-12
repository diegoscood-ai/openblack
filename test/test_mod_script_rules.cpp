/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <gtest/gtest.h>

#include "ModLoader/ScriptRules.h"

using namespace mod_loader;

TEST(ModScriptRules, ThePowerOperatorIsFoundByItsLine)
{
	EXPECT_FALSE(FirstPowerOperator("local a = 2 * 3\nreturn a\n").has_value());
	EXPECT_EQ(FirstPowerOperator("local a = 1\nlocal b = a ^ 2\n"), 2);
	EXPECT_EQ(FirstPowerOperator("x = 2^3"), 1);
}

TEST(ModScriptRules, APowerSignInAStringOrACommentIsNoOperator)
{
	EXPECT_FALSE(FirstPowerOperator("local p = \"^anchored\"\nlocal q = '^%d+$'\n").has_value());
	EXPECT_FALSE(FirstPowerOperator("-- 2 ^ 3 in a comment\nlocal a = 1\n").has_value());
	EXPECT_FALSE(FirstPowerOperator("--[[ a long\ncomment ^ ]] local a = 1\n").has_value());
	EXPECT_FALSE(FirstPowerOperator("local s = [==[ ^ ]] still ^ ]==]\n").has_value());
	EXPECT_FALSE(FirstPowerOperator("local s = \"a \\\" ^ b\"\n").has_value());
	// the lines inside long strings and comments still count
	EXPECT_EQ(FirstPowerOperator("--[[\n\n]]\nlocal s = [[\n]]\nx = 1 ^ 2\n"), 6);
}

TEST(ModScriptRules, APointerFormatIsFound)
{
	EXPECT_TRUE(FormatHasPointer("%p"));
	EXPECT_TRUE(FormatHasPointer("at %-12p now"));
	EXPECT_FALSE(FormatHasPointer("%d%% of %s"));
	EXPECT_FALSE(FormatHasPointer("100%%p"));
	EXPECT_FALSE(FormatHasPointer("%5.2f"));
	EXPECT_FALSE(FormatHasPointer("%"));
}

TEST(ModScriptRules, AModulesNameIsLowerCasePartsAndItsFileIsBelowScripts)
{
	EXPECT_TRUE(IsModuleName("util"));
	EXPECT_TRUE(IsModuleName("econ.houses_2"));
	EXPECT_FALSE(IsModuleName(""));
	EXPECT_FALSE(IsModuleName("Util"));
	EXPECT_FALSE(IsModuleName("a..b"));
	EXPECT_FALSE(IsModuleName("../outside"));
	EXPECT_FALSE(IsModuleName("a/b"));
	EXPECT_EQ(ModuleFile("econ.houses"), "scripts/econ/houses.lua");
	EXPECT_EQ(ModuleFile("main"), "scripts/main.lua");
}

TEST(ModScriptRules, AnAssetPathIsBelowItsFolderWithNoExtension)
{
	EXPECT_TRUE(IsAssetPath("meshes/BuildingCeltic1", "meshes"));
	EXPECT_TRUE(IsAssetPath("meshes/carts/cart-a", "meshes"));
	EXPECT_FALSE(IsAssetPath("meshes/", "meshes"));
	EXPECT_FALSE(IsAssetPath("meshes", "meshes"));
	EXPECT_FALSE(IsAssetPath("textures/oak", "meshes"));
	EXPECT_FALSE(IsAssetPath("meshes/oak.glb", "meshes"));
	EXPECT_FALSE(IsAssetPath("meshes/../oak", "meshes"));
	EXPECT_FALSE(IsAssetPath("meshesx/oak", "meshes"));
}

TEST(ModScriptRules, ABaseIdMayNameItsNamespace)
{
	EXPECT_EQ(WithoutBaseNamespace("base:TreeOak"), "TreeOak");
	EXPECT_EQ(WithoutBaseNamespace("TreeOak"), "TreeOak");
	EXPECT_EQ(WithoutBaseNamespace("econ:TreeOak"), "econ:TreeOak");
}
