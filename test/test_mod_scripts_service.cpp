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
#include <string_view>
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
	/// How many times the game asked for the plant kinds, and for the ambiences
	int plantsAsked {0};
	int ambiencesAsked {0};
	/// Whether a mod answers sdk.on.ate, and the events the game gave: event, kind, thing, value, why
	bool ates {false};
	std::vector<std::tuple<int, std::string, uint32_t, int64_t, std::string>> events;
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
int EachPlant(const ModLoaderScripts* /*scripts*/, ModLoaderPlantFn /*each*/, void* /*context*/)
{
	++g_library.plantsAsked;
	return 0;
}
int EachAmbience(const ModLoaderScripts* /*scripts*/, ModLoaderAmbienceFn /*each*/, void* /*context*/)
{
	++g_library.ambiencesAsked;
	return 0;
}
int ReadSound(const char* /*modsFolder*/, const char* /*modFolder*/, const char* /*path*/, ModLoaderBytesFn /*each*/,
              void* /*context*/)
{
	return 0;
}
int WantsEvent(const ModLoaderScripts* /*scripts*/, int event, const char* kind)
{
	return event == k_ModSdkEventAte && std::string_view(kind) == "villager" && g_library.ates ? 1 : 0;
}
int RunEvent(ModLoaderScripts* /*scripts*/, int event, const char* kind, uint32_t thing, int64_t value, const char* why)
{
	g_library.events.emplace_back(event, kind, thing, value, why);
	return 1;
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
	        .wantsEvent = &WantsEvent,
	        .runEvent = &RunEvent,
	        .eachPlant = &EachPlant,
	        .eachAmbience = &EachAmbience,
	        .readSound = &ReadSound,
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

TEST(ModScriptsService, AVillagersMealsAreKeptInOrderForTheModsNextStepOnlyWhenAModAnswers)
{
	ModScripts scripts(Library());
	// no mod answers sdk.on.ate: a meal is no event
	scripts.Turn(1);
	scripts.VillagerAte(static_cast<entt::entity>(5), 7, "home");
	scripts.Turn(2);
	EXPECT_TRUE(g_library.events.empty());
	// one does, read at the mods' step: the meals given at the next step, in the order they were eaten
	g_library.ates = true;
	scripts.Turn(3);
	scripts.VillagerAte(static_cast<entt::entity>(5), 7, "home");
	scripts.VillagerAte(static_cast<entt::entity>(4), 3, "worship");
	EXPECT_TRUE(g_library.events.empty());
	scripts.Turn(4);
	using Event = std::tuple<int, std::string, uint32_t, int64_t, std::string>;
	EXPECT_EQ(g_library.events, (std::vector<Event> {{k_ModSdkEventAte, "villager", 5u, 7, "home"},
	                                                 {k_ModSdkEventAte, "villager", 4u, 3, "worship"}}));
	// given once
	scripts.Turn(5);
	EXPECT_EQ(g_library.events.size(), 2u);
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
}

TEST(ModScriptsService, AMeshNotImportedIsDrawnAsItsBase)
{
	ModScripts scripts(Library());
	const auto& host = g_library.host;
	ASSERT_EQ(host.replaceMesh(host.context, "looks", "BuildingCeltic1", "looks:meshes/BuildingCeltic1", 0), 0);
	// asked for, but its model not imported (no library to import it in this test): the base is drawn
	EXPECT_FALSE(scripts.DrawnMesh(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic1)).has_value());
	EXPECT_FALSE(scripts.DrawnMesh(0).has_value());
	// nor does the logic read it, whatever its collision, until its model is in the cache
	ASSERT_EQ(host.replaceMesh(host.context, "plays", "BuildingCeltic2", "plays:meshes/BuildingCeltic2", 1), 0);
	EXPECT_FALSE(scripts.LogicMesh(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic1)).has_value());
	EXPECT_FALSE(scripts.LogicMesh(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic2)).has_value());
	ASSERT_EQ(scripts.MeshReplacements().size(), 2u);
	EXPECT_FALSE(scripts.MeshReplacements()[0].ownCollision);
	EXPECT_TRUE(scripts.MeshReplacements()[1].ownCollision);
}

// the loaded replacements by their base mesh, made once: the last full one wins and says whether the logic reads it;
// the looks keep the mods' order; one not loaded is not there
TEST(ModScriptsService, TheReplacementsAreIndexedByTheirBaseMesh)
{
	using openblack::ecs::systems::MeshReplacement;
	const auto celtic = static_cast<uint32_t>(openblack::MeshId::BuildingCeltic1);
	const auto norse = static_cast<uint32_t>(openblack::MeshId::BuildingCeltic2);
	const std::vector<MeshReplacement> replacements = {
	    {.mod = "a", .baseMesh = celtic, .modMesh = "a:x", .loaded = true, .ownCollision = true},
	    {.mod = "b", .baseMesh = celtic, .modMesh = "b:y", .loaded = true},
	    {.mod = "c", .baseMesh = norse, .modMesh = "c:look1", .loaded = true, .share = 30},
	    {.mod = "d", .baseMesh = norse, .modMesh = "d:look2", .loaded = true, .share = 20},
	    {.mod = "e", .baseMesh = norse, .modMesh = "e:never", .loaded = false},
	};
	const auto index = ModScripts::IndexOfReplacements(replacements);
	const auto& first = index.at(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic1));
	EXPECT_EQ(first.drawn, entt::hashed_string("b:y").value());
	EXPECT_FALSE(first.logic.has_value());
	const auto& second = index.at(openblack::resources::HashIdentifier(openblack::MeshId::BuildingCeltic2));
	EXPECT_FALSE(second.drawn.has_value());
	EXPECT_EQ(second.lookShares, (std::vector<uint8_t> {30, 20}));
	EXPECT_EQ(second.lookMeshes,
	          (std::vector<entt::id_type> {entt::hashed_string("c:look1").value(), entt::hashed_string("d:look2").value()}));
	EXPECT_EQ(index.size(), 2u);
}

TEST(ModScriptsService, ThePlantKindsAreReadWhenTheDataStageGivesTheTablesNothing)
{
	// a plant mod alone (grass and plantas_naturales): no entry for the game's tables
	ModScripts scripts(Library());
	auto info = std::make_unique<openblack::InfoConstants>();
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.plantsAsked, 1);
	// and with entries too
	g_library.data = {{"herds", "animal", "base:Pig", "", "max_flock_size", 8}};
	std::ranges::copy(std::string_view("Pig"), info->animal[3].debugString.begin());
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.plantsAsked, 2);
}

// as the audio device closes (a game's reset), the ambiences are let go on it, none kept for the next device, and asked
// for again once, at the next turn
TEST(ModScriptsService, TheAmbiencesLetGoAsTheAudioDeviceClosesAreMadeAgainAtTheNextTurn)
{
	ModScripts scripts(Library());
	auto info = std::make_unique<openblack::InfoConstants>();
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.ambiencesAsked, 1);
	scripts.Turn(1);
	EXPECT_EQ(g_library.ambiencesAsked, 1);
	scripts.AudioClosing();
	EXPECT_EQ(g_library.ambiencesAsked, 1);
	scripts.Turn(2);
	EXPECT_EQ(g_library.ambiencesAsked, 2);
	scripts.Turn(3);
	EXPECT_EQ(g_library.ambiencesAsked, 2);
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
	// one of the game's own animals by its base name, spaces as _; another name is none
	EXPECT_EQ(ModScripts::BaseAnimalOf("base:Pig", info->animal), static_cast<openblack::AnimalInfo>(3));
	EXPECT_FALSE(ModScripts::BaseAnimalOf("base:Dragon", info->animal).has_value());
	EXPECT_FALSE(ModScripts::BaseAnimalOf("Pig", info->animal).has_value());
	EXPECT_EQ(host.makeVariant(host.context, "base:Dragon", 0, 0, &thing), k_ModSdkNoVariant);
	uint32_t made = 0;
	std::array<uint32_t, k_ModSdkMostInAFlock> things {};
	EXPECT_EQ(host.makeFlock(host.context, "base:Dragon", 0, 0, 3, things.data(), &made), k_ModSdkNoVariant);
	EXPECT_EQ(made, 0u);
	// the animals' preview finds no model for a variant not imported, nor for one that is no animal
	EXPECT_FALSE(scripts.VariantModel("herds:boar").has_value());
	EXPECT_FALSE(scripts.VariantModel("herds:sapling").has_value());
}
