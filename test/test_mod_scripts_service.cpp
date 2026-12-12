/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <cstdint>

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "3D/AllMeshes.h"
#include "ECS/Systems/Implementations/ModScripts.h"
#include "InfoConstants.h"
#include "Resources/ResourceManager.h"

// The game's side of the mods' scripts, with a fake mod loader library behind its function table
namespace
{
/// What the fake library was asked, and the host table the game gave it
struct FakeLibrary
{
	int started {0};
	int stopped {0};
	std::string folder;
	std::vector<uint32_t> turns;
	ModSdkHost host {};
	int mods {1};
	/// The data entries the fake data stage gives: mod, table, row, base, field, value
	std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string, int64_t>> data;
};
FakeLibrary g_library; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): the C table has no context

/// The scripts' handle the fake library gives: any address will do, the game never looks inside
ModLoaderScripts* Handle()
{
	return reinterpret_cast<ModLoaderScripts*>(&g_library); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
}

ModLoaderScripts* Start(const char* folder, const ModSdkHost* host)
{
	++g_library.started;
	g_library.folder = folder;
	g_library.host = *host;
	return Handle();
}
int Count(const ModLoaderScripts* /*scripts*/)
{
	return g_library.mods;
}
int RunTurn(ModLoaderScripts* scripts, uint32_t turn)
{
	EXPECT_EQ(scripts, Handle());
	g_library.turns.push_back(turn);
	return 1;
}
int EachData(const ModLoaderScripts* /*scripts*/, ModLoaderDataFn each, void* context)
{
	for (const auto& [mod, table, row, base, field, value] : g_library.data)
	{
		each(mod.c_str(), table.c_str(), row.c_str(), base.c_str(), field.c_str(), value, nullptr, context);
	}
	return static_cast<int>(g_library.data.size());
}
void Stop(ModLoaderScripts* scripts)
{
	EXPECT_EQ(scripts, Handle());
	++g_library.stopped;
}

openblack::ModScriptsLibrary Library()
{
	g_library = {};
	return {.start = &Start,
	        .count = &Count,
	        .runTurn = &RunTurn,
	        .stop = &Stop,
	        .eachData = &EachData,
	        .keep = {},
	        .modsFolder = "Mods"};
}
} // namespace

using openblack::ecs::systems::ModScripts;

TEST(ModScriptsService, ItStartsTheScriptsRunsTheirTurnsAndStopsThemAsItGoes)
{
	{
		ModScripts scripts(Library());
		EXPECT_EQ(g_library.started, 1);
		EXPECT_EQ(g_library.folder, "Mods");
		EXPECT_EQ(scripts.ScriptModCount(), 1u);
		scripts.Turn(3);
		scripts.Turn(4);
		EXPECT_EQ(g_library.turns, (std::vector<uint32_t> {3, 4}));
		EXPECT_EQ(g_library.stopped, 0);
	}
	EXPECT_EQ(g_library.stopped, 1);
}

TEST(ModScriptsService, WithoutALibraryNothingRuns)
{
	ModScripts scripts(openblack::ModScriptsLibrary {});
	EXPECT_EQ(scripts.ScriptModCount(), 0u);
	scripts.Turn(1);
	EXPECT_TRUE(scripts.MeshReplacements().empty());
}

TEST(ModScriptsService, AModsMeshReplacementIsKeptByTheOriginalsMeshName)
{
	ModScripts scripts(Library());
	const auto& host = g_library.host;
	ASSERT_NE(host.replaceMesh, nullptr);
	EXPECT_EQ(host.replaceMesh(host.context, "looks", "BuildingCeltic1", "looks:meshes/BuildingCeltic1", 0), 0);
	EXPECT_EQ(host.replaceMesh(host.context, "looks", "NoSuchMesh", "looks:meshes/x", 0), 1);
	ASSERT_EQ(scripts.MeshReplacements().size(), 1u);
	const auto& replacement = scripts.MeshReplacements().front();
	EXPECT_EQ(replacement.mod, "looks");
	EXPECT_EQ(replacement.baseMesh, static_cast<uint32_t>(openblack::MeshId::BuildingCeltic1));
	EXPECT_EQ(replacement.modMesh, "looks:meshes/BuildingCeltic1");
	EXPECT_FALSE(replacement.inPlay);
}

TEST(ModScriptsService, AMeshNotImportedIsDrawnAsItsBase)
{
	ModScripts scripts(Library());
	const auto& host = g_library.host;
	ASSERT_EQ(host.replaceMesh(host.context, "looks", "BuildingCeltic1", "looks:meshes/BuildingCeltic1", 0), 0);
	// asked for, but its model not imported (no library to import it in this test): the base is drawn
	EXPECT_FALSE(scripts.DrawnMesh(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic1)).has_value());
	EXPECT_FALSE(scripts.DrawnMesh(0).has_value());
}

TEST(ModScriptsService, AnAnimalVariantsRowIsItsBaseRowWithItsFields)
{
	ModScripts scripts(Library());
	g_library.data = {{"herds", "animal", "base:Pig", "", "max_flock_size", 8},
	                  {"herds", "animal", "herds:boar", "base:Pig", "", 0},
	                  {"herds", "animal", "herds:boar", "base:Pig", "hunger", 4},
	                  {"herds", "tree", "herds:sapling", "base:Oak_Tree", "", 0}};
	auto info = std::make_unique<openblack::InfoConstants>();
	const auto name = [](std::array<char, 0x30>& debugString, std::string_view text) {
		debugString.fill('\0');
		std::ranges::copy(text, debugString.begin());
	};
	name(info->animal[3].debugString, "Pig");
	info->animal[3].hunger = 7;
	info->animal[3].stayTime = 11;
	name(info->tree[2].debugString, "Oak Tree");
	scripts.ApplyData(*info);
	ASSERT_EQ(scripts.Variants().size(), 2u);
	const auto* boar = scripts.VariantAnimal(0);
	ASSERT_NE(boar, nullptr);
	// the base's row as the edits left it, with the variant's own fields
	EXPECT_EQ(boar->maxFlockSize, 8u);
	EXPECT_EQ(boar->hunger, 4u);
	EXPECT_EQ(boar->stayTime, 11u);
	EXPECT_EQ(info->animal[3].hunger, 7u);
	EXPECT_EQ(scripts.VariantAnimal(1), nullptr);
	EXPECT_EQ(scripts.VariantAnimal(2), nullptr);
}

TEST(ModScriptsService, AVariantIsMadeOnlyOfAnAnimalThatAModMade)
{
	ModScripts scripts(Library());
	g_library.data = {{"herds", "animal", "herds:boar", "base:Pig", "", 0},
	                  {"herds", "tree", "herds:sapling", "base:Oak_Tree", "", 0}};
	auto info = std::make_unique<openblack::InfoConstants>();
	std::ranges::copy(std::string_view("Pig"), info->animal[3].debugString.begin());
	std::ranges::copy(std::string_view("Oak Tree"), info->tree[2].debugString.begin());
	scripts.ApplyData(*info);
	const auto& host = g_library.host;
	ASSERT_NE(host.makeVariant, nullptr);
	uint32_t thing = 0;
	EXPECT_EQ(host.makeVariant(host.context, "herds:calf", 0, 0, &thing), k_ModSdkNoVariant);
	EXPECT_EQ(host.makeVariant(host.context, "herds:sapling", 0, 0, &thing), k_ModSdkNotMadeYet);
}
