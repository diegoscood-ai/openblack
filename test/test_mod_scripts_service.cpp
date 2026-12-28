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
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <gtest/gtest.h>
#include <spdlog/sinks/ringbuffer_sink.h>
#include <spdlog/spdlog.h>

#include "3D/AllMeshes.h"
#include "Common/GameRandomTesting.h"
#include "ECS/Components/Abode.h"
#include "ECS/Components/AnimalBrain.h"
#include "ECS/Components/ModSent.h"
#include "ECS/Components/ModVariant.h"
#include "ECS/Components/Town.h"
#include "ECS/Components/Villager.h"
#include "ECS/ObjectCreationIndex.h"
#include "ECS/Registry.h"
#include "ECS/Systems/Implementations/ModScripts.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Resources/ResourceManager.h"
#include "Resources/Resources.h"
#include "support/FileSystemFakes.h"
#include "support/LandFakes.h"

// The game's side of the mods' scripts, with a fake mod loader library behind its function table
namespace
{
/// A setting a mod of the fake library declares
struct FakeSetting
{
	std::string mod;
	std::string name;
	int kind {k_ModSdkToggle};
	int64_t least {0};
	int64_t most {1};
	int64_t step {1};
	int64_t defaultValue {0};
};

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
	/// The text fields it gives after them: mod, table, row, field, text (a grass row's pictures)
	std::vector<std::tuple<std::string, std::string, std::string, std::string, std::string>> texts;
	/// How many pictures the game asked the library to import (none is there: each import fails)
	int imagesAsked {0};
	/// How many times the game asked for the plant kinds, and for the ambiences
	int ambiencesAsked {0};
	/// whether a mod defines an ambience ("sea" of "birds"), and how many times a sound was read
	bool ambience {false};
	int soundsRead {0};
	/// Whether a mod answers sdk.on.ate, and the events the game gave: event, kind, thing, value, why
	bool ates {false};
	/// Whether a mod answers sdk.on.built, the villagers' made events and sdk.on.land
	bool builts {false};
	bool mades {false};
	bool lands {false};
	/// The mods' stops as the game asks for them: "clear" for every one let go, "<mod>/<reason>/<turn>" for one taken
	std::vector<std::string> stopCalls;
	std::vector<std::tuple<int, std::string, uint32_t, int64_t, std::string>> events;
	/// The settings the mods declare, the values the game set ("<mod>/<name>=<value>") and the names the library refuses
	std::vector<FakeSetting> settings;
	std::vector<std::string> setCalls;
	std::set<std::string> refused;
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
	for (const auto& [mod, table, row, field, text] : g_library.texts)
	{
		each(mod.c_str(), table.c_str(), row.c_str(), "", field.c_str(), 0, text.c_str(), context);
	}
	return static_cast<int>(g_library.data.size() + g_library.texts.size());
}
int ImportImage(const char* /*modsFolder*/, const char* /*modFolder*/, const char* /*path*/, ModLoaderPictureFn /*each*/,
                void* /*context*/)
{
	++g_library.imagesAsked;
	return 1;
}
int EachAmbience(const ModLoaderScripts* /*scripts*/, ModLoaderAmbienceFn each, void* context)
{
	++g_library.ambiencesAsked;
	if (g_library.ambience && each != nullptr)
	{
		each("birds", "sea", "sounds/sea", "coast", 50, context);
	}
	return g_library.ambience ? 1 : 0;
}
int ReadSound(const char* /*modsFolder*/, const char* /*modFolder*/, const char* /*path*/, ModLoaderBytesFn /*each*/,
              void* /*context*/)
{
	++g_library.soundsRead;
	return 0;
}
int WantsEvent(const ModLoaderScripts* /*scripts*/, int event, const char* kind)
{
	if (event == k_ModSdkEventBuilt && std::string_view(kind) == "abode")
	{
		return g_library.builts ? 1 : 0;
	}
	if (event == k_ModSdkEventMade && std::string_view(kind) == "villager")
	{
		return g_library.mades ? 1 : 0;
	}
	if (event == k_ModSdkEventLand)
	{
		return g_library.lands ? 1 : 0;
	}
	return event == k_ModSdkEventAte && std::string_view(kind) == "villager" && g_library.ates ? 1 : 0;
}
int RunEvent(ModLoaderScripts* /*scripts*/, int event, const char* kind, uint32_t thing, int64_t value, const char* why)
{
	g_library.events.emplace_back(event, kind, thing, value, why);
	return 1;
}
void ClearStops(ModLoaderScripts* /*scripts*/)
{
	g_library.stopCalls.emplace_back("clear");
}
int StopMod(ModLoaderScripts* /*scripts*/, const char* modId, int reason, uint32_t turn)
{
	g_library.stopCalls.push_back(std::string(modId) + "/" + std::to_string(reason) + "/" + std::to_string(turn));
	return 1;
}
int EachSetting(const ModLoaderScripts* /*scripts*/, ModLoaderSettingFn each, void* context)
{
	for (const auto& setting : g_library.settings)
	{
		each(setting.mod.c_str(), setting.name.c_str(), setting.name.c_str(), setting.kind, setting.least, setting.most,
		     setting.step, "", setting.defaultValue, setting.defaultValue, 0, 0, context);
	}
	return static_cast<int>(g_library.settings.size());
}
int SetSetting(ModLoaderScripts* /*scripts*/, const char* modId, const char* name, int64_t value)
{
	g_library.setCalls.push_back(std::string(modId) + "/" + name + "=" + std::to_string(value));
	return g_library.refused.contains(name) ? 1 : 0;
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
	        .stopMod = &StopMod,
	        .clearStops = &ClearStops,
	        .eachData = &EachData,
	        .wantsEvent = &WantsEvent,
	        .runEvent = &RunEvent,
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

// A land's beginning comes before every event of the land, also one queued before the land's first step by a mod that
// answers no made or gone event (a meal)
TEST(ModScriptsService, ALandsBeginningComesBeforeAMealQueuedBeforeTheLandsFirstStep)
{
	ModScripts scripts(Library());
	g_library.lands = true;
	g_library.ates = true;
	scripts.Turn(1);
	using Event = std::tuple<int, std::string, uint32_t, int64_t, std::string>;
	EXPECT_EQ(g_library.events, (std::vector<Event> {{k_ModSdkEventLand, "", 0, 0, "land"}}));
	g_library.events.clear();
	scripts.LandCleared();
	scripts.VillagerAte(static_cast<entt::entity>(5), 7, "home");
	scripts.Turn(2);
	EXPECT_EQ(g_library.events,
	          (std::vector<Event> {{k_ModSdkEventLand, "", 0, 0, "land"}, {k_ModSdkEventAte, "villager", 5u, 7, "home"}}));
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

TEST(ModScriptsService, TheNatureIsReadWhenTheDataStageGivesTheTablesNothing)
{
	// a nature mod alone (grass): no entry for the game's tables, and the nature (its ambiences among it) read all the same
	ModScripts scripts(Library());
	auto info = std::make_unique<openblack::InfoConstants>();
	const int before = g_library.ambiencesAsked;
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.ambiencesAsked, before + 1);
	// and with entries too
	g_library.data = {{"herds", "animal", "base:Pig", "", "max_flock_size", 8}};
	std::ranges::copy(std::string_view("Pig"), info->animal[3].debugString.begin());
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.ambiencesAsked, before + 2);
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

// an ambience's sound is read and decoded once: made again as the audio device opens again (or as the looks are made
// again), its buffers alone are made, with no read or decode in the turn
TEST(ModScriptsService, AnAmbiencesSoundIsReadOnceAndNotAgainAsTheDeviceOpensAgain)
{
	ModScripts scripts(Library());
	g_library.ambience = true;
	auto info = std::make_unique<openblack::InfoConstants>();
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.soundsRead, 1);
	scripts.AudioClosing();
	scripts.Turn(1);
	EXPECT_EQ(g_library.ambiencesAsked, 2);
	EXPECT_EQ(g_library.soundsRead, 1);
	scripts.ApplyData(*info);
	EXPECT_EQ(g_library.soundsRead, 1);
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

TEST(ModScriptsService, AModThatOnlyDrawsMakesNoStorageInTheRegistry)
{
	// a land's registry and its land, and mods that answer no event and make, send or attach nothing (the presentation
	// mods): their data, their steps, a save and their going leave the registry's storages as they were (the game's
	// state hash counts them, so a mod that only draws would otherwise move the game)
	using openblack::Locator;
	auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
	Locator::terrainSystem::emplace<openblack::test::FlatDryIsland>(uint8_t {20});
	const auto storagesOf = [&registry] {
		std::set<entt::id_type> ids;
		registry.EachStorage([&ids](entt::id_type id, const auto& /*storage*/) { ids.insert(id); });
		return ids;
	};
	const auto before = storagesOf();
	{
		ModScripts scripts(Library());
		auto info = std::make_unique<openblack::InfoConstants>();
		scripts.ApplyData(*info);
		scripts.Turn(1);
		scripts.Turn(2);
		std::ignore = scripts.SaveState({}, 0);
		scripts.Turn(3);
	}
	EXPECT_EQ(storagesOf(), before);
	Locator::terrainSystem::reset();
	Locator::entitiesRegistry::reset();
}

TEST(ModScriptsService, TheProbeCountsTheHandlesOfThingsGoneTheModsAskAboutUntilTheLandIsCleared)
{
	using openblack::Locator;
	auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
	{
		ModScripts scripts(Library());
		const auto& host = g_library.host;
		ASSERT_NE(host.placeOf, nullptr);
		const auto kept = registry.Create();
		const auto gone = registry.Create();
		registry.Destroy(gone);
		int64_t x = 0;
		int64_t z = 0;
		// a live thing is no stale handle; a thing gone is, each time it is asked about
		std::ignore = host.placeOf(host.context, static_cast<uint32_t>(kept), &x, &z);
		EXPECT_EQ(scripts.Probe().deadThingAsks, 0u);
		std::ignore = host.placeOf(host.context, static_cast<uint32_t>(gone), &x, &z);
		std::ignore = host.placeOf(host.context, static_cast<uint32_t>(gone), &x, &z);
		EXPECT_EQ(scripts.Probe().deadThingAsks, 2u);
		// the registry's marks, none made
		EXPECT_EQ(scripts.Probe().sent, 0u);
		EXPECT_EQ(scripts.Probe().attached, 0u);
		// counted again from the next land
		scripts.LandCleared();
		EXPECT_EQ(scripts.Probe().deadThingAsks, 0u);
	}
	Locator::entitiesRegistry::reset();
}

TEST(ModScriptsService, AVariantsAbodeFinishedInTheFirstTurnAfterALoadIsToldBuilt)
{
	using openblack::Locator;
	namespace components = openblack::ecs::components;
	auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
	{
		ModScripts scripts(Library());
		g_library.builts = true;
		components::Abode unbuilt {};
		unbuilt.buildFlags = 0;
		// a variant's abode watched by a turn before the save, and one made after that turn, which no turn watched yet
		const auto watched = registry.Create();
		registry.Assign<components::ModVariant>(watched, components::ModVariant {.index = 0});
		registry.Assign<components::Abode>(watched, unbuilt);
		scripts.Turn(1);
		const auto late = registry.Create();
		registry.Assign<components::ModVariant>(late, components::ModVariant {.index = 0});
		registry.Assign<components::Abode>(late, unbuilt);
		const std::unordered_map<entt::entity, uint32_t> numbers {{watched, 1}, {late, 2}};
		const auto text = scripts.SaveState(numbers, 7);
		scripts.LandCleared();
		scripts.LoadState(
		    text, [watched, late](uint32_t number) { return number == 1   ? watched
			                                                : number == 2 ? late
			                                                              : entt::null; }, 7);
		// both finished in the first turn after the load: the watched one is told built, as the game played on would
		registry.Get<components::Abode>(watched).buildFlags = components::Abode::k_Built;
		registry.Get<components::Abode>(late).buildFlags = components::Abode::k_Built;
		g_library.events.clear();
		scripts.Turn(2);
		ASSERT_EQ(g_library.events.size(), 1u);
		EXPECT_EQ(std::get<0>(g_library.events[0]), k_ModSdkEventBuilt);
		EXPECT_EQ(std::get<1>(g_library.events[0]), "abode");
		EXPECT_EQ(std::get<2>(g_library.events[0]), static_cast<uint32_t>(watched));
		// a side file written before the watched ones were kept: every unbuilt one is watched at its load
		scripts.LandCleared();
		registry.Get<components::Abode>(late).buildFlags = 0;
		scripts.LoadState(
		    "openblack mod state 1\nworld 7\n", [](uint32_t) { return entt::null; }, 7);
		registry.Get<components::Abode>(late).buildFlags = components::Abode::k_Built;
		g_library.events.clear();
		scripts.Turn(3);
		ASSERT_EQ(g_library.events.size(), 1u);
		EXPECT_EQ(std::get<2>(g_library.events[0]), static_cast<uint32_t>(late));
	}
	Locator::entitiesRegistry::reset();
}

// The same land with its components made in two orders: the towns a mod is given, the events of its turn (the sent things
// whose walks broke) and the game's random streams after the turn are the same
TEST(ModScriptsService, AModsTurnGivesTheSameWhateverOrderTheComponentsWereMadeIn)
{
	using openblack::Locator;
	namespace components = openblack::ecs::components;
	using Event = std::tuple<int, std::string, uint32_t, int64_t, std::string>;
	struct Seen
	{
		std::vector<uint32_t> towns;
		std::vector<Event> events;
		openblack::GameRandomSeeds seeds;
	};
	const auto run = [](bool reversed) {
		Locator::gameRandom::emplace<openblack::GameRandomTesting>();
		auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
		constexpr std::array<uint32_t, 4> k_TownIds {7, 3, 9, 1};
		std::array<entt::entity, 4> things {};
		for (auto& thing : things)
		{
			thing = registry.Create();
		}
		const std::array<size_t, 4> order = reversed ? std::array<size_t, 4> {3, 2, 1, 0} : std::array<size_t, 4> {0, 1, 2, 3};
		for (const auto i : order)
		{
			components::Town town {};
			town.id = k_TownIds.at(i);
			registry.Assign<components::Town>(things.at(i), town);
			// a sent animal whose walk the game broke (its states no script's)
			registry.Assign<components::AnimalBrain>(things.at(i));
			registry.Assign<components::ModSent>(things.at(i), components::ModSent {.mod = "herds"});
		}
		Seen seen;
		{
			ModScripts scripts(Library());
			const auto& host = g_library.host;
			host.towns(
			    host.context,
			    [](uint32_t town, void* context) { static_cast<std::vector<uint32_t>*>(context)->push_back(town); },
			    &seen.towns);
			scripts.Turn(1);
			seen.events = g_library.events;
			seen.seeds = Locator::gameRandom::value().Current();
		}
		Locator::entitiesRegistry::reset();
		return seen;
	};
	const auto forwards = run(false);
	const auto backwards = run(true);
	// the towns by their own numbers: 1, 3, 7, 9
	ASSERT_EQ(forwards.towns.size(), 4u);
	EXPECT_EQ(forwards.towns, backwards.towns);
	// the four lost, by their handles
	ASSERT_EQ(forwards.events.size(), 4u);
	EXPECT_EQ(forwards.events, backwards.events);
	EXPECT_TRUE(std::ranges::is_sorted(forwards.events, {}, [](const Event& event) { return std::get<2>(event); }));
	EXPECT_EQ(forwards.seeds.synced, backwards.seeds.synced);
	EXPECT_EQ(forwards.seeds.local, backwards.seeds.local);
}

// A game saved and loaded hands its things new handles in its own order, their creation indices kept: the sent things
// whose walks broke are lost to their mods in the same order, thing for thing, as in the game played on
TEST(ModScriptsService, TheLostEventsComeInTheSameOrderAfterALoadThatGaveOtherHandles)
{
	using openblack::Locator;
	namespace components = openblack::ecs::components;
	constexpr std::array<uint32_t, 4> k_Created {40, 10, 30, 20};
	const auto run = [&k_Created](bool loaded) {
		auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
		std::array<entt::entity, 4> things {};
		for (auto& thing : things)
		{
			thing = registry.Create();
		}
		// loaded: each thing has the handle another had as it was played on
		if (loaded)
		{
			std::ranges::reverse(things);
		}
		for (size_t i = 0; i < things.size(); ++i)
		{
			registry.Assign<components::ObjectCreationIndex>(things.at(i), components::ObjectCreationIndex {k_Created.at(i)});
			registry.Assign<components::AnimalBrain>(things.at(i));
			registry.Assign<components::ModSent>(things.at(i), components::ModSent {.mod = "herds"});
		}
		std::vector<uint32_t> created;
		{
			ModScripts scripts(Library());
			scripts.Turn(1);
			for (const auto& event : g_library.events)
			{
				const auto thing = static_cast<entt::entity>(std::get<2>(event));
				created.push_back(registry.Get<const components::ObjectCreationIndex>(thing).value);
			}
		}
		Locator::entitiesRegistry::reset();
		return created;
	};
	const auto played = run(false);
	EXPECT_EQ(played, (std::vector<uint32_t> {10, 20, 30, 40}));
	EXPECT_EQ(run(true), played);
}

// A load lets every mod's stop go before it takes the saved game's (none of the game played before): with no stop in
// the file, every one is let go; with one, it is taken after
TEST(ModScriptsService, ALoadLetsTheStopsGoBeforeItTakesTheSavedGames)
{
	ModScripts scripts(Library());
	scripts.LoadState(
	    "openblack mod state 1\nworld 7\n", [](uint32_t) { return entt::null; }, 7);
	EXPECT_EQ(g_library.stopCalls, (std::vector<std::string> {"clear"}));
	g_library.stopCalls.clear();
	scripts.LoadState(
	    "openblack mod state 1\nworld 7\nstopped herds 2 40\n", [](uint32_t) { return entt::null; }, 7);
	EXPECT_EQ(g_library.stopCalls, (std::vector<std::string> {"clear", "herds/2/40"}));
	// even a side file of another world lets them go: the stops are the loaded game's alone
	g_library.stopCalls.clear();
	scripts.LoadState(
	    "openblack mod state 1\nworld 8\nstopped herds 2 40\n", [](uint32_t) { return entt::null; }, 7);
	EXPECT_EQ(g_library.stopCalls, (std::vector<std::string> {"clear"}));
}

// A land's beginning (sdk.on.land) is told once a land, before any of its things' made events: the first land's, a land
// changed to (why "land"), and a saved game loaded (why "load")
TEST(ModScriptsService, ALandsBeginningIsToldOnceBeforeItsThingsMadeEvents)
{
	using openblack::Locator;
	namespace components = openblack::ecs::components;
	using Event = std::tuple<int, std::string, uint32_t, int64_t, std::string>;
	auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
	{
		ModScripts scripts(Library());
		g_library.mades = true;
		g_library.lands = true;
		// the first land, its listeners connected at the first step: its beginning told at once
		scripts.Turn(1);
		EXPECT_EQ(g_library.events, (std::vector<Event> {{k_ModSdkEventLand, "", 0, 0, "land"}}));
		// a villager made in play: no beginning again
		g_library.events.clear();
		const auto born = registry.Create();
		registry.Assign<components::Villager>(born);
		scripts.Turn(2);
		EXPECT_EQ(g_library.events,
		          (std::vector<Event> {{k_ModSdkEventMade, "villager", static_cast<uint32_t>(born), 0, "play"}}));
		// a land changed to: its beginning, then its things
		g_library.events.clear();
		scripts.LandCleared();
		const auto first = registry.Create();
		registry.Assign<components::Villager>(first);
		scripts.Turn(3);
		EXPECT_EQ(g_library.events,
		          (std::vector<Event> {{k_ModSdkEventLand, "", 0, 0, "land"},
		                               {k_ModSdkEventMade, "villager", static_cast<uint32_t>(first), 0, "land"}}));
		// a saved game loaded, of the same land: its beginning a load's, then its things
		g_library.events.clear();
		scripts.LandCleared();
		const auto loaded = registry.Create();
		registry.Assign<components::Villager>(loaded);
		scripts.LoadState(
		    "", [](uint32_t) { return entt::null; }, 7);
		scripts.Turn(4);
		EXPECT_EQ(g_library.events,
		          (std::vector<Event> {{k_ModSdkEventLand, "", 0, 0, "load"},
		                               {k_ModSdkEventMade, "villager", static_cast<uint32_t>(loaded), 0, "load"}}));
	}
	Locator::entitiesRegistry::reset();
}

// the owners' index lets go of a thing as its mark goes, by the registry's own listener: a thing destroyed, its owner
// taken away, its land cleared
TEST(ModScriptsService, TheOwnersIndexLetsGoOfAThingAsItsMarkGoes)
{
	using openblack::Locator;
	auto& registry = Locator::entitiesRegistry::emplace<openblack::ecs::Registry>();
	{
		ModScripts scripts(Library());
		const auto& host = g_library.host;
		ASSERT_NE(host.setOwner, nullptr);
		const auto owner = registry.Create();
		const auto first = registry.Create();
		const auto second = registry.Create();
		EXPECT_EQ(host.setOwner(host.context, "herds", static_cast<uint32_t>(first), static_cast<uint32_t>(owner)),
		          k_ModSdkSent);
		EXPECT_EQ(host.setOwner(host.context, "herds", static_cast<uint32_t>(second), static_cast<uint32_t>(owner)),
		          k_ModSdkSent);
		EXPECT_EQ(scripts.Probe().ownedIndexed, 2u);
		// destroyed, without a read of its owner: out of the index at once
		registry.Destroy(first);
		EXPECT_EQ(scripts.Probe().ownedIndexed, 1u);
		// its owner taken away
		EXPECT_EQ(host.setOwner(host.context, "herds", static_cast<uint32_t>(second), k_ModSdkNoThing), k_ModSdkSent);
		EXPECT_EQ(scripts.Probe().ownedIndexed, 0u);
		// given again, then the land's things all go
		EXPECT_EQ(host.setOwner(host.context, "herds", static_cast<uint32_t>(second), static_cast<uint32_t>(owner)),
		          k_ModSdkSent);
		EXPECT_EQ(scripts.Probe().ownedIndexed, 1u);
		registry.Reset();
		EXPECT_EQ(scripts.Probe().ownedIndexed, 0u);
	}
	Locator::entitiesRegistry::reset();
}

// A mod's settings as the player keeps them in the profile, written by hand: each value that is one of its setting's
// values is set, and a bad one leaves the setting's default with one log line naming the file, the line and the setting
// (docs/wiki/sdk/mods.md#settings-d22)
TEST(ModScriptsService, ASavedSettingThatIsNoneOfItsValuesKeepsTheDefaultWithOneLogLine)
{
	auto library = Library();
	library.eachSetting = &EachSetting;
	library.setSetting = &SetSetting;
	g_library.settings = {
	    {.mod = "grass", .name = "sway", .kind = k_ModSdkToggle, .least = 0, .most = 1, .step = 1, .defaultValue = 1},
	    {.mod = "grass", .name = "density", .kind = k_ModSdkSlider, .least = 0, .most = 100, .step = 10, .defaultValue = 50},
	    {.mod = "grass", .name = "locked", .kind = k_ModSdkToggle, .least = 0, .most = 1, .step = 1, .defaultValue = 0}};
	g_library.refused = {"locked"};
	ModScripts scripts(std::move(library));

	// the profile's file for the mod, as a player edits it: a comment and a blank line, then one value a line
	auto& files = static_cast<openblack::test::MemoryFileSystem&>(
	    openblack::Locator::filesystem::emplace<openblack::test::MemoryFileSystem>());
	const std::filesystem::path profile = "Profiles/Player";
	const std::string text = "-- kept by hand\n\nsway = false\ndensity = 35\nlocked = true\n";
	files.files[profile / "mods_config" / "grass.txt"] = {text.begin(), text.end()};
	// the game's log, its lines kept
	const auto gameLogger = spdlog::get("game");
	const auto sink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(16);
	spdlog::drop("game");
	spdlog::register_logger(std::make_shared<spdlog::logger>("game", sink));

	scripts.ReadSettings(profile);
	const auto lines = sink->last_formatted();
	const auto logged = [&lines](std::string_view part) {
		return std::ranges::count_if(lines, [part](const std::string& line) { return line.contains(part); });
	};

	// line 3, sway = false: a toggle's false is 0, set and taken. Line 4, density = 35: 35 is within 0..100 but not on
	// its step of 10 from 0 (35 % 10 = 5), so it is never set and the default 50 stays. Line 5, locked = true: a
	// toggle's true is 1, set, and the library refuses it, so its default 0 stays too
	EXPECT_EQ(g_library.setCalls, (std::vector<std::string> {"grass/sway=0", "grass/locked=1"}));
	// one line for each kept default, with the file's path, the line number, the value and the setting's name
	EXPECT_EQ(logged("Mods: Profiles/Player/mods_config/grass.txt:4: 35 is not one of the values of density, its "
	                 "default kept"),
	          1);
	EXPECT_EQ(logged("Mods: Profiles/Player/mods_config/grass.txt:5: true is not one of the values of locked, its "
	                 "default kept"),
	          1);
	// and none for the taken value (line 3) or for the comment and blank line: two such lines in all
	EXPECT_EQ(logged("grass.txt:3:"), 0);
	EXPECT_EQ(logged("its default kept"), 2);

	spdlog::drop("game");
	if (gameLogger != nullptr)
	{
		spdlog::register_logger(gameLogger);
	}
	openblack::Locator::filesystem::reset();
}

// A grass mod published without its pictures (images are left out of a publish but its previews): every row's
// picture fails to import, so the grass is left out with one line, nothing crashes and nothing is drawn; the rows of
// pictures that do not read never refuse the mod
TEST(ModScriptsService, AGrassWhosePicturesAreMissingIsLeftOutWithOneLine)
{
	auto library = Library();
	library.importImage = &ImportImage;
	g_library.texts = {{"grass", "grass", "meadow", "pictures", "a.png,b.png"},
	                   {"grass", "grass", "dandelions", "pictures", "yellow_1.png"}};
	g_library.data = {{"grass", "grass", "meadow", "", "density", 800},
	                  {"grass", "grass", "dandelions", "", "over", 1},
	                  {"grass", "grass", "dandelions", "", "density", 30}};
	const bool ownResources = !openblack::Locator::resources::has_value();
	if (ownResources)
	{
		openblack::Locator::resources::emplace<openblack::resources::Resources>();
	}
	const auto gameLogger = spdlog::get("game");
	const auto sink = std::make_shared<spdlog::sinks::ringbuffer_sink_mt>(32);
	spdlog::drop("game");
	spdlog::register_logger(std::make_shared<spdlog::logger>("game", sink));
	{
		ModScripts scripts(library);
		auto info = std::make_unique<openblack::InfoConstants>();
		scripts.ApplyData(*info);
		const auto lines = sink->last_formatted();
		const auto logged = [&lines](std::string_view part) {
			return std::ranges::count_if(lines, [part](const std::string& line) { return line.contains(part); });
		};
		// each of the three pictures asked for and not read, a line each; the grass left out, one line
		EXPECT_EQ(g_library.imagesAsked, 3);
		EXPECT_EQ(logged("does not read"), 3);
		EXPECT_EQ(logged("data.grass.meadow (grass): no picture reads; the grass is left out"), 1);
		EXPECT_EQ(scripts.GrassOfMods(), nullptr);
	}
	spdlog::drop("game");
	if (gameLogger != nullptr)
	{
		spdlog::register_logger(gameLogger);
	}
	if (ownResources)
	{
		openblack::Locator::resources::reset();
	}
}
