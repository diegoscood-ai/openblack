/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader.h"
#include "ModSdkModel.h"
#include "ModSdkScripts.h"
#include "TestGlb.h"
#include "TestTempFolder.h"

// The SDK's example mods (examples/mods), each copied into a mods folder of its own, switched on and loaded through the
// mod loader library with a fake game behind the host table
namespace
{
struct FakeGame
{
	std::vector<std::string> lines;
	std::vector<std::string> replacements;
	std::vector<std::string> made;

	static void Log(void* context, const char* modId, const char* line)
	{
		static_cast<FakeGame*>(context)->lines.push_back(std::string(modId) + ": " + line);
	}
	static uint32_t Random(void* /*context*/, uint32_t /*n*/) { return 0; }
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int inPlay)
	{
		static_cast<FakeGame*>(context)->replacements.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh + "|" +
		                                                        std::to_string(inPlay));
		return 0;
	}
	static int MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing)
	{
		auto& game = *static_cast<FakeGame*>(context);
		game.made.push_back(std::string(variant) + "|" + std::to_string(x) + "|" + std::to_string(z));
		*thing = game.next++;
		return k_ModSdkMade;
	}
	/// A land of flocks made in the test: things from 50 on, a flock for each made flock, cows 100 and 101 in flock 900
	static int MakeFlock(void* context, const char* variant, int64_t x, int64_t z, uint32_t count, uint32_t* things,
	                     uint32_t* made)
	{
		auto& game = *static_cast<FakeGame*>(context);
		game.flocks.push_back(std::string(variant) + "|" + std::to_string(x) + "|" + std::to_string(z) + "|" +
		                      std::to_string(count));
		for (*made = 0; *made < count; ++*made)
		{
			things[*made] = game.next++;
		}
		return k_ModSdkMade;
	}
	static int JoinFlock(void* context, uint32_t thing, uint32_t other)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (other != 100 && other != 101)
		{
			return 2;
		}
		game.joined.push_back(std::to_string(thing) + ">" + std::to_string(other));
		return 0;
	}
	static int32_t LandNumber(void* /*context*/) { return 1; }
	static uint32_t KindOf(void* /*context*/, uint32_t thing, char* name, uint32_t size)
	{
		const std::string kind = thing == 100 || thing == 101 ? "base:Cow" : thing == 102 ? "base:Pig" : "";
		if (kind.empty() || kind.size() + 1 > size)
		{
			return 0;
		}
		std::copy(kind.begin(), kind.end(), name);
		name[kind.size()] = '\0';
		return static_cast<uint32_t>(kind.size());
	}
	static int FlockOf(void* /*context*/, uint32_t thing, uint32_t* flock)
	{
		if (thing != 100 && thing != 101)
		{
			return 0;
		}
		*flock = thing == 100 ? 900 : 901;
		return 1;
	}
	static int PlaceOf(void* /*context*/, uint32_t thing, int64_t* x, int64_t* z)
	{
		*x = static_cast<int64_t>(thing) * 1000;
		*z = 5000;
		return 1;
	}
	std::vector<std::string> flocks;
	std::vector<std::string> joined;
	uint32_t next {50};
};

class ExampleModsTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
		_folder = openblack::test::UniqueTempPath(std::string("openblack_example_mods_") + test->name());
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder);
		std::ofstream(_folder / "version.txt", std::ios::binary) << k_ModLoaderVersion;
	}
	void TearDown() override
	{
		ModLoader_StopScripts(_scripts);
		std::filesystem::remove_all(_folder);
	}

	/// The example mod copied into the mods folder and switched on
	void UseExample(const std::string& id) const
	{
		std::filesystem::copy(std::filesystem::path(OPENBLACK_EXAMPLE_MODS_DIR) / id, _folder / id,
		                      std::filesystem::copy_options::recursive);
		ASSERT_EQ(ModLoader_SetModEnabled(_folder.string().c_str(), id.c_str(), 1), static_cast<int>(ModLoaderSetResult::Kept));
	}

	int Start()
	{
		_host = ModSdkHost {.context = &_game,
		                    .log = &FakeGame::Log,
		                    .gameRandom = &FakeGame::Random,
		                    .localRandom = &FakeGame::Random,
		                    .replaceMesh = &FakeGame::ReplaceMesh,
		                    .makeVariant = &FakeGame::MakeVariant,
		                    .makeFlock = &FakeGame::MakeFlock,
		                    .joinFlock = &FakeGame::JoinFlock,
		                    .landNumber = &FakeGame::LandNumber,
		                    .kindOf = &FakeGame::KindOf,
		                    .flockOf = &FakeGame::FlockOf,
		                    .placeOf = &FakeGame::PlaceOf,
		                    .groundAt = nullptr};
		_scripts = ModLoader_StartScripts(_folder.string().c_str(), &_host);
		return ModLoader_ScriptModCount(_scripts);
	}

	std::filesystem::path _folder;
	FakeGame _game;
	ModSdkHost _host {};
	ModLoaderScripts* _scripts {nullptr};
};
} // namespace

TEST_F(ExampleModsTest, TheBuildingUpgradeAsksForTheCelticHouseToBeDrawnWithItsModel)
{
	UseExample("example_building_upgrade");
	// its folder follows the mod folder's layout: nothing reported
	std::vector<std::string> problems;
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->id) + "|" + mod->problems);
	};
	EXPECT_EQ(ModLoader_ListMods(_folder.string().c_str(), keep, &problems), 1);
	EXPECT_EQ(problems, (std::vector<std::string> {"example_building_upgrade|"}));
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"example_building_upgrade|BuildingCeltic1|"
	                                                         "example_building_upgrade:meshes/BuildingCeltic1|0"}));
	EXPECT_EQ(_game.lines, (std::vector<std::string> {"example_building_upgrade: the first Celtic house is drawn with "
	                                                  "example_building_upgrade:meshes/BuildingCeltic1"}));
}

TEST_F(ExampleModsTest, TheBuildingUpgradesModelImportsIntoTheGamesMeshForm)
{
	UseExample("example_building_upgrade");
	// the modder's model, here one made in the test, in the example's place for it
	std::filesystem::create_directories(_folder / "example_building_upgrade" / "meshes");
	const auto glb = openblack::test::TriangleGlb("BW_s00_p00", true, 0.0f);
	std::ofstream(_folder / "example_building_upgrade" / "meshes" / "BuildingCeltic1.glb", std::ios::binary)
	    .write(reinterpret_cast<const char*>(glb.data()), static_cast<std::streamsize>(glb.size()));
	EXPECT_EQ(Start(), 1);
	ASSERT_EQ(_game.replacements.size(), 1u);
	struct Imported
	{
		uint32_t submeshes {0};
		std::string reason;
	} imported;
	const auto keep = [](const ModSdkModel* model, void* context) {
		static_cast<Imported*>(context)->submeshes = model->submeshCount;
	};
	const auto tell = [](const char* line, void* context) { static_cast<Imported*>(context)->reason = line; };
	// the replacement's mod mesh, `<modid>:meshes/BuildingCeltic1`, is the example's model
	EXPECT_EQ(ModLoader_ImportModel(_folder.string().c_str(), "example_building_upgrade", "meshes/BuildingCeltic1", keep, tell,
	                                &imported),
	          0)
	    << imported.reason;
	EXPECT_EQ(imported.submeshes, 1u);
}

TEST_F(ExampleModsTest, TheBoarIsAVariantOfThePigMadeInTheDataStage)
{
	UseExample("example_boar");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.lines, (std::vector<std::string> {
	                           "example_boar: the boar is a variant of the pig, in herds of up to 8 pigs and 6 boars"}));
	std::vector<std::string> data;
	EXPECT_EQ(ModLoader_EachData(
	              _scripts,
	              [](const char* modId, const char* table, const char* row, const char* base, const char* field, int64_t value,
	                 const char* text, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(modId) + "|" + table + "|" + row + "|" + base + "|" + field + "|" +
		                  (text != nullptr ? "'" + std::string(text) + "'" : std::to_string(value)));
	              },
	              &data),
	          9);
	// one boar, in the first turn only
	ModLoader_RunTurn(_scripts, 1);
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_EQ(_game.made, (std::vector<std::string> {"example_boar:boar|1905000|2600000"}));
	EXPECT_EQ(_game.lines.back(), "example_boar: a boar was made");
	EXPECT_EQ(data, (std::vector<std::string> {"example_boar|animal|base:Pig||max_flock_size|8",
	                                           "example_boar|animal|example_boar:boar|base:Pig||0",
	                                           "example_boar|animal|example_boar:boar|base:Pig|fears_humans|1",
	                                           "example_boar|animal|example_boar:boar|base:Pig|flee_distance|20",
	                                           "example_boar|animal|example_boar:boar|base:Pig|herd|1",
	                                           "example_boar|animal|example_boar:boar|base:Pig|herd_size|6",
	                                           "example_boar|animal|example_boar:boar|base:Pig|hunger|4",
	                                           "example_boar|animal|example_boar:boar|base:Pig|mesh|'meshes/boar'",
	                                           "example_boar|animal|example_boar:boar|base:Pig|name|'Boar'"}));
}

TEST_F(ExampleModsTest, TheEventsExampleCountsTheAnimalsAndSaysEachDay)
{
	UseExample("example_events");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "animal"), 1);
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 1, 0, "land");
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 2, 0, "land");
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 3, 0, "play");
	ModLoader_RunEvent(_scripts, k_ModSdkEventGone, "animal", 2, 0, "play");
	ModLoader_RunEvent(_scripts, k_ModSdkEventDay, "", 0, 1, "play");
	EXPECT_EQ(_game.lines.back(), "example_events: day 1 begins with 2 animals, 1 of them come in play");
}

TEST_F(ExampleModsTest, TheCartAsksForTheEgyptianCartToBeDrawnWithItsModularModel)
{
	UseExample("example_cart");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"example_cart|BuildingEgyptianCart|example_cart:meshes/cart|0"}));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "abode"), 1);
}

TEST_F(ExampleModsTest, TheNewAnimalsMakeTheirHerdsAndBullsJoinTheCowsOnce)
{
	UseExample("animales_nuevos");
	EXPECT_EQ(Start(), 1);
	// the land's own animals: two cows of two flocks and a pig
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 100, 0, "land");
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 102, 0, "land");
	ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 101, 0, "land");
	ModLoader_RunTurn(_scripts, 1);
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_EQ(_game.flocks,
	          (std::vector<std::string> {"animales_nuevos:boar|1860000|2560000|5", "animales_nuevos:boar|1700000|2440000|5",
	                                     "animales_nuevos:boar|2470000|2660000|5", "animales_nuevos:deer|1980000|3040000|4",
	                                     "animales_nuevos:deer|2540000|2750000|4", "animales_nuevos:deer|1620000|2530000|4"}));
	EXPECT_EQ(_game.made, (std::vector<std::string> {"animales_nuevos:bull|102000|5000", "animales_nuevos:bull|103000|5000"}));
	EXPECT_EQ(_game.joined, (std::vector<std::string> {"77>100", "78>101"}));
	EXPECT_EQ(_game.lines.back(), "animales_nuevos: 2 bulls among the cows");
	// the boar, the deer and the bull, with their traits and looks
	std::vector<std::string> variants;
	ModLoader_EachData(
	    _scripts,
	    [](const char* /*modId*/, const char* /*table*/, const char* row, const char* base, const char* field,
	       int64_t /*value*/, const char* /*text*/, void* context) {
		    if (field[0] == '\0')
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(std::string(row) + "|" + base);
		    }
	    },
	    &variants);
	EXPECT_EQ(variants, (std::vector<std::string> {"animales_nuevos:boar|base:Pig", "animales_nuevos:deer|base:Horse",
	                                               "animales_nuevos:bull|base:Cow"}));
}

TEST_F(ExampleModsTest, ThePlantsModDefinesItsKindsAndRegistersThemWithTheGrassFramework)
{
	UseExample("grass");
	UseExample("plantas_naturales");
	// a mod built on the plants, reading the grass mod's list of the kinds through its export
	std::filesystem::create_directories(_folder / "plant_reader");
	std::ofstream(_folder / "plant_reader" / "mod.lua", std::ios::binary)
	    << "return { id = 'plant_reader', name = 'Plant reader', api = 1, requires = { 'grass' } }\n";
	std::ofstream(_folder / "plant_reader" / "control.lua", std::ios::binary)
	    << "local grass = sdk.mods.get('grass')\n"
	       "local on_sand = grass.by_ground('wet_sand')\n"
	       "print('kinds', #grass.kinds(), 'on wet sand', #on_sand, on_sand[1])\n";
	ASSERT_EQ(ModLoader_SetModEnabled(_folder.string().c_str(), "plant_reader", 1), static_cast<int>(ModLoaderSetResult::Kept));
	EXPECT_EQ(Start(), 3);
	EXPECT_EQ(ModLoader_EachPlant(_scripts, nullptr, nullptr), 80);
	EXPECT_EQ(ModLoader_EachSetting(_scripts, nullptr, nullptr), 4);
	EXPECT_NE(std::ranges::find(_game.lines, "plant_reader: kinds\t80\ton wet sand\t14\tplantas_naturales:rushes_1_shore"),
	          _game.lines.end());
}

TEST_F(ExampleModsTest, TheDisplayOptionsModDeclaresItsTwoChoicesEachKeepingTheGamesOwnFirst)
{
	UseExample("display_options");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> settings;
	EXPECT_EQ(ModLoader_EachSetting(
	              _scripts,
	              [](const char* modId, const char* name, const char* /*label*/, int kind, int64_t /*least*/, int64_t most,
	                 int64_t /*step*/, const char* choices, int64_t defaultValue, int64_t /*value*/, int play, int /*hidden*/,
	                 void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(modId) + "|" + name + "|" + std::to_string(kind) + "|" + std::to_string(most) + "|" +
		                  choices + "|" + std::to_string(defaultValue) + "|" + std::to_string(play));
	              },
	              &settings),
	          2);
	EXPECT_EQ(settings,
	          (std::vector<std::string> {
	              "display_options|frame_counter|" + std::to_string(k_ModSdkChoice) + "|2|as the game\nshown\nhidden|0|0",
	              "display_options|vsync|" + std::to_string(k_ModSdkChoice) + "|2|as the command line\non\noff|0|0"}));
}
