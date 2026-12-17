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
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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
	/// Whether a line was logged that holds the text
	[[nodiscard]] bool Logged(std::string_view text) const
	{
		return std::ranges::any_of(lines, [text](const std::string& line) { return line.find(text) != std::string::npos; });
	}
	/// the land's wet sand by the sea, its points in metres (sdk.world.ground's), when a test gives the fake a land
	std::vector<std::pair<int64_t, int64_t>> beach;
	/// plain sand by the sea, and the sea's water, their points in metres
	std::vector<std::pair<int64_t, int64_t>> dryBeach;
	std::vector<std::pair<int64_t, int64_t>> sea;
	[[nodiscard]] bool HasLand() const { return !beach.empty() || !dryBeach.empty() || !sea.empty(); }
	static int GroundAt(void* context, int64_t x, int64_t z, uint32_t* material, uint32_t* flags)
	{
		const auto& game = *static_cast<FakeGame*>(context);
		const std::pair point {x / 1000, z / 1000};
		const bool wet = std::ranges::find(game.beach, point) != game.beach.end();
		const bool dry = std::ranges::find(game.dryBeach, point) != game.dryBeach.end();
		const bool water = std::ranges::find(game.sea, point) != game.sea.end();
		const auto named = [](std::string_view name, const auto& names) {
			return static_cast<uint32_t>(std::ranges::find(names, name) - names.begin());
		};
		*material = named(wet ? "wet_sand" : dry ? "sand" : water ? "shallow_water" : "grass", k_ModSdkGrounds);
		*flags = (wet || dry || water ? named("sea", k_ModSdkAmbients) << k_ModSdkAmbientShift : 0U) |
		         (water ? k_ModSdkGroundWater : 0U);
		return 1;
	}
	std::vector<std::string> replacements;
	std::vector<std::string> made;

	static void Log(void* context, const char* modId, const char* line)
	{
		static_cast<FakeGame*>(context)->lines.push_back(std::string(modId) + ": " + line);
	}
	static uint32_t Random(void* /*context*/, uint32_t /*n*/) { return 0; }
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int ownCollision)
	{
		static_cast<FakeGame*>(context)->replacements.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh +
		                                                        (ownCollision != 0 ? "|own" : ""));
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
	static int BuildVariant(void* context, const char* variant, int64_t x, int64_t z, int64_t angle, uint32_t* thing)
	{
		auto& game = *static_cast<FakeGame*>(context);
		game.built.push_back(std::string(variant) + "|" + std::to_string(x) + "|" + std::to_string(z) + "|" +
		                     std::to_string(angle));
		*thing = game.next++;
		return k_ModSdkMade;
	}
	/// The buildings of the test: 77, built whole in town 3 with 20 wood
	static int BuildingOf(void* /*context*/, uint32_t thing, ModSdkBuilding* building)
	{
		if (thing != 77)
		{
			return 0;
		}
		*building = ModSdkBuilding {.built = 1, .percent = 1000, .town = 3, .food = 0, .wood = 20};
		return 1;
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
	static int32_t LandNumber(void* context) { return static_cast<FakeGame*>(context)->land; }
	/// the land's side: a land of 512 cells of 10 m, in thousandths
	static int64_t LandSide(void* /*context*/) { return 5120000; }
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
	/// A land of words for the herds' reads (sdk.world.read), when a test asks for it: meadow grass west of the land's
	/// middle, forest grass east of it, the sea's water along its north edge (z under 200 m)
	bool wordsLand {false};
	static int ReadAt(void* context, int64_t x, int64_t z, ModSdkReading* reading)
	{
		const auto& game = *static_cast<FakeGame*>(context);
		if (!game.wordsLand || x < 0 || z < 0 || x >= 5120000 || z >= 5120000)
		{
			return 0;
		}
		const auto word = [](const auto& words, std::string_view name) {
			return static_cast<uint32_t>(std::ranges::find(words, name, &ModSdkWord::word) - words.begin()) + 1U;
		};
		*reading = ModSdkReading {};
		const bool sea = z < 200000;
		reading->biomeWord = sea ? 0U : word(k_ModSdkBiomeWords, x < 2560000 ? "meadow" : "forest");
		reading->groundWord = word(k_ModSdkGroundWords, sea ? "water" : "grass");
		reading->flags = sea ? k_ModSdkGroundWater : 0U;
		reading->freshWater = k_ModSdkFarFromWater;
		return 1;
	}
	std::vector<std::string> flocks;
	std::vector<std::string> built;
	std::vector<std::string> joined;
	uint32_t next {50};
	int32_t land {1};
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

	/// A mod of the test's own, switched on: its mod.txt (requiring the Serapeum Library) and its files, by path
	void WriteMod(const std::string& id, const std::vector<std::pair<std::string, std::string>>& files) const
	{
		std::filesystem::create_directories(_folder / id);
		std::ofstream(_folder / id / "mod.txt", std::ios::binary)
		    << "id: " << id << "\nname: " << id << "\napi: " << k_ModSdkApiLevel << "\nrequires: serapeum_library\n";
		for (const auto& [path, text] : files)
		{
			std::filesystem::create_directories((_folder / id / path).parent_path());
			std::ofstream(_folder / id / path, std::ios::binary) << text;
		}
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
		                    .landSide = &FakeGame::LandSide,
		                    .kindOf = &FakeGame::KindOf,
		                    .flockOf = &FakeGame::FlockOf,
		                    .placeOf = &FakeGame::PlaceOf,
		                    .groundAt = _game.HasLand() ? &FakeGame::GroundAt : nullptr,
		                    .buildVariant = &FakeGame::BuildVariant,
		                    .buildingOf = &FakeGame::BuildingOf};
		_host.readAt = &FakeGame::ReadAt;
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
	                                                         "example_building_upgrade:assets/BuildingCeltic1"}));
	EXPECT_EQ(_game.lines, (std::vector<std::string> {"example_building_upgrade: the first Celtic house is drawn with "
	                                                  "example_building_upgrade:assets/BuildingCeltic1"}));
}

// The animals: the variants with a model defined and those without left out saying so; over the land's first turns the
// herds are placed by its words, the game's own animals and the variants each in its biome, the predators off by
// default, then nothing more on that land; its own tests pass
TEST_F(ExampleModsTest, TheAnimalsPlaceTheirHerdsByTheLandsWordsOnceALand)
{
	UseExample("serapeum_library");
	UseExample("animals");
	std::filesystem::create_directories(_folder / "animals" / "assets");
	for (const char* name : {"boar.glb", "deer.glb"})
	{
		std::ofstream(_folder / "animals" / "assets" / name, std::ios::binary) << "model";
	}
	_game.wordsLand = true;
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("animals:bull: no assets/bull.glb, left out"));
	EXPECT_TRUE(_game.Logged("animals:sea_turtle: no assets/sea_turtle.glb, left out"));
	// 128 points a side, 256 a turn: the whole land in 64 turns at most
	for (int turn = 1; turn <= 70; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
	}
	const auto count = [this](std::string_view kind) {
		return std::ranges::count_if(_game.flocks, [kind](const std::string& flock) { return flock.starts_with(kind); });
	};
	// the meadow's (west) and the forest's (east): each its herds a land at Normal
	EXPECT_EQ(count("base:Sheep|"), 2);
	EXPECT_EQ(count("base:Cow|"), 2);
	EXPECT_EQ(count("base:Horse|"), 1);
	EXPECT_EQ(count("base:Pig|"), 1);
	EXPECT_EQ(count("base:Goat|"), 1);
	EXPECT_EQ(count("animals:boar|"), 2);
	EXPECT_EQ(count("animals:deer|"), 2);
	// none of the savanna's or the snow's here, and the predators off
	EXPECT_EQ(count("base:Zebra|"), 0);
	EXPECT_EQ(count("base:Wolf|"), 0);
	EXPECT_EQ(count("base:Tiger|"), 0);
	// every herd at its least (this fake's draws are 0), on land, not in the sea
	for (const auto& flock : _game.flocks)
	{
		const auto z = std::stoll(flock.substr(flock.find('|', flock.find('|') + 1) + 1));
		EXPECT_GE(z, 200000) << flock;
	}
	EXPECT_TRUE(_game.Logged("herds on land 1:"));
	// the land done: nothing more on it
	const auto made = _game.flocks.size();
	for (int turn = 71; turn <= 80; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
	}
	EXPECT_EQ(_game.flocks.size(), made);
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	ModLoader_RunTests(_scripts, keep, &results);
	size_t animalsTests = 0;
	for (const auto& result : results)
	{
		if (result.starts_with("animals|"))
		{
			++animalsTests;
			EXPECT_NE(result.find("|1|"), std::string::npos) << result;
		}
	}
	EXPECT_EQ(animalsTests, 8U);
}

TEST_F(ExampleModsTest, TheBuildingUpgradesModelImportsIntoTheGamesMeshForm)
{
	UseExample("example_building_upgrade");
	// the modder's model, here one made in the test, in the example's place for it
	std::filesystem::create_directories(_folder / "example_building_upgrade" / "assets");
	const auto glb = openblack::test::TriangleGlb("BW_s00_p00", true, 0.0f);
	std::ofstream(_folder / "example_building_upgrade" / "assets" / "BuildingCeltic1.glb", std::ios::binary)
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
	// the replacement's mod mesh, `<modid>:assets/BuildingCeltic1`, is the example's model
	EXPECT_EQ(ModLoader_ImportModel(_folder.string().c_str(), "example_building_upgrade", "assets/BuildingCeltic1", keep, tell,
	                                &imported),
	          0)
	    << imported.reason;
	EXPECT_EQ(imported.submeshes, 1u);
}

TEST_F(ExampleModsTest, TheLongHutIsABuildingVariantMadeWholeOnceOnLandOne)
{
	UseExample("example_building_variant");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> data;
	ModLoader_EachData(
	    _scripts,
	    [](const char* /*modId*/, const char* table, const char* row, const char* base, const char* field, int64_t /*value*/,
	       const char* text, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(table) + "|" + row + "|" + base + "|" +
		                                                               field + "|" + (text != nullptr ? text : ""));
	    },
	    &data);
	EXPECT_EQ(data, (std::vector<std::string> {"abode|example_building_variant:longhut|base:Celtic_Hut||",
	                                           "abode|example_building_variant:longhut|base:Celtic_Hut|mesh|assets/longhut",
	                                           "abode|example_building_variant:longhut|base:Celtic_Hut|name|Long hut"}));
	ModLoader_RunTurn(_scripts, 1);
	ModLoader_RunTurn(_scripts, 2);
	EXPECT_EQ(_game.made, (std::vector<std::string> {"example_building_variant:longhut|1935000|2600000"}));
	EXPECT_EQ(_game.built, (std::vector<std::string> {"example_building_variant:longhut|1955000|2620000|1571"}));
	EXPECT_EQ(_game.lines.back(), "example_building_variant: a long hut is being built");
	// built by the town: its state read
	ASSERT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventBuilt, "abode"), 1);
	ModLoader_RunEvent(_scripts, k_ModSdkEventBuilt, "abode", 77, 0, "example_building_variant:longhut");
	EXPECT_EQ(_game.lines.back(),
	          "example_building_variant: example_building_variant:longhut built in town 3, 1000 thousandths, 20 wood");
}

// every example mod, switched on together, loads: no problem in its folder or its texts, none refused by the load order
// or its scripts (a setting's id not a name, a text's key not one, would refuse it)
// the Serapeum Library alone starts: its own modules found by their names, its settings declared, nothing refused
TEST_F(ExampleModsTest, TheSerapeumLibraryAloneStartsWithNothingRefused)
{
	UseExample("serapeum_library");
	EXPECT_EQ(Start(), 1);
	for (const auto& line : _game.lines)
	{
		EXPECT_EQ(line.find("refused"), std::string::npos) << line;
		EXPECT_EQ(line.find("require:"), std::string::npos) << line;
	}
	int settings = 0;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* /*name*/, const char* /*label*/, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t /*defaultValue*/, int64_t /*value*/, int /*play*/, int /*hidden*/,
	       void* context) {
		    if (std::string_view(modId) == "serapeum_library")
		    {
			    ++*static_cast<int*>(context);
		    }
	    },
	    &settings);
	EXPECT_GT(settings, 0);
	// its own tests (tests/modules.lua) pass
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	EXPECT_EQ(ModLoader_RunTests(_scripts, keep, &results), 6);
	for (const auto& result : results)
	{
		EXPECT_TRUE(result.starts_with("serapeum_library|modules.")) << result;
		EXPECT_NE(result.find("|1|"), std::string::npos) << result;
	}
}

// nature's settings are five: the draw distance, the amount, the wind, the hand's bend and the frame rate kept, with
// their defaults; the rest of nature's numbers are the engine's
TEST_F(ExampleModsTest, TheLibrarysNatureHasFiveSettings)
{
	UseExample("serapeum_library");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> settings;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* /*label*/, int kind, int64_t least, int64_t most, int64_t /*step*/,
	       const char* /*choices*/, int64_t defaultValue, int64_t /*value*/, int play, int hidden, void* context) {
		    if (std::string_view(modId) == "serapeum_library")
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(
			        std::string(name) + "|" + std::to_string(kind) + "|" + std::to_string(least) + "-" + std::to_string(most) +
			        "|" + std::to_string(defaultValue) + "|" + std::to_string(play) + std::to_string(hidden));
		    }
	    },
	    &settings);
	EXPECT_EQ(settings, (std::vector<std::string> {"distance|1|20-200|60|00", "amount|1|0-100|100|00", "wind|1|0-200|100|00",
	                                               "hand_bend|1|0-200|100|00", "keep_fps|1|0-240|60|00"}));
}

// serapeum_library.models asks for a replacement by the original's name or number, the original's collision unless
// "own"; a wrong key or form fails there, by its words
TEST_F(ExampleModsTest, TheLibrarysModelsReplaceAnOriginalsMesh)
{
	UseExample("serapeum_library");
	WriteMod("houses", {{"data.lua", "local models = require('serapeum_library.models')\n"
	                                 "models.replace({ mesh = 'BuildingCelticHouse', model = 'assets/models/house' })\n"
	                                 "models.replace({ mesh = 12, model = 'assets/models/hut', collision = 'own' })\n"
	                                 "print(pcall(models.replace, { mesh = 'X', model = 'models/hut' }))\n"
	                                 "print(pcall(models.replace, { mesh = 'X', model = 'assets/x', colision = 'own' }))\n"}});
	EXPECT_EQ(Start(), 2);
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"houses|BuildingCelticHouse|houses:assets/models/house",
	                                                         "houses|12|houses:assets/models/hut|own"}));
	EXPECT_TRUE(_game.Logged("serapeum_library.models.replace: model is a .glb of the mod's assets/, without its extension"));
	EXPECT_TRUE(_game.Logged("serapeum_library.models.replace: no key colision"));
}

TEST_F(ExampleModsTest, EveryExampleModLoadsWithNothingRefused)
{
	std::vector<std::string> ids;
	for (const auto& entry : std::filesystem::directory_iterator(OPENBLACK_EXAMPLE_MODS_DIR))
	{
		if (entry.is_directory())
		{
			ids.push_back(entry.path().filename().string());
		}
	}
	ASSERT_FALSE(ids.empty());
	for (const auto& id : ids)
	{
		UseExample(id);
	}
	std::vector<std::string> wrong;
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		auto& found = *static_cast<std::vector<std::string>*>(context);
		if (mod->problems != nullptr && mod->problems[0] != '\0')
		{
			found.push_back(std::string(mod->id) + " problems: " + mod->problems);
		}
		if (mod->refused != nullptr && mod->refused[0] != '\0')
		{
			found.push_back(std::string(mod->id) + " refused: " + mod->refused);
		}
	};
	EXPECT_EQ(ModLoader_ListMods(_folder.string().c_str(), keep, &wrong), static_cast<int>(ids.size()));
	EXPECT_TRUE(wrong.empty()) << wrong.front();
	Start();
	for (const auto& line : _game.lines)
	{
		EXPECT_EQ(line.find("refused"), std::string::npos) << line;
	}
}

// the template follows the mod folder's layout and runs: its module required by both stages, its setting on
TEST_F(ExampleModsTest, TheTemplateModLoadsAndSaysHelloEachDay)
{
	UseExample("serapeum_library");
	UseExample("template");
	std::vector<std::string> problems;
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(mod->id) + "|" + mod->problems);
	};
	EXPECT_EQ(ModLoader_ListMods(_folder.string().c_str(), keep, &problems), 2);
	EXPECT_EQ(problems, (std::vector<std::string> {"serapeum_library|", "template|"}));
	std::vector<std::string> texts;
	const auto keepText = [](const char* key, const char* value, void* context) {
		static_cast<std::vector<std::string>*>(context)->emplace_back(std::string(key) + "=" + value);
	};
	EXPECT_EQ(ModLoader_ModTexts(_folder.string().c_str(), "template", "es", keepText, &texts), 3);
	EXPECT_EQ(texts.at(1), "name=Plantilla");
	EXPECT_EQ(Start(), 2);
	ModLoader_RunEvent(_scripts, k_ModSdkEventDay, "", 0, 3, "play");
	EXPECT_EQ(_game.lines.back(), "template: Hello from the template mod, on day 3");
}

// a mod's tests/: each file's tests run in the mod's own state, each passing or failing with why
TEST_F(ExampleModsTest, TheTemplatesTestsRunAndAFailingOneSaysWhy)
{
	UseExample("serapeum_library");
	UseExample("template");
	std::ofstream(_folder / "template" / "tests" / "zz_wrong.lua", std::ios::binary)
	    << "local greeting = require('greeting')\n"
	       "return { a_wrong_line = function() sdk.test.equal(greeting.line(1), 'Goodbye') end }\n";
	std::ofstream(_folder / "template" / "tests" / "zz_broken.lua", std::ios::binary) << "return 3\n";
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	// the template's 3 and the Serapeum Library's own 6, which it requires
	EXPECT_EQ(ModLoader_RunTests(_scripts, keep, &results), 9);
	std::erase_if(results, [](const std::string& result) { return !result.starts_with("template|"); });
	EXPECT_EQ(results, (std::vector<std::string> {
	                       "template|greeting.a_day_has_its_line|1|",
	                       "template|zz_broken|0|tests/zz_broken.lua does not load or return a table of tests",
	                       "template|zz_wrong.a_wrong_line|0|template:tests/zz_wrong.lua:2: sdk.test.equal: expected "
	                       "Goodbye, got Hello from the template mod, on day 1"}));
	// the mod runs on as before
	ModLoader_RunEvent(_scripts, k_ModSdkEventDay, "", 0, 3, "play");
	EXPECT_EQ(_game.lines.back(), "template: Hello from the template mod, on day 3");
}

// The terrain example: it takes the retexture role, its renamed textures give their words over the library's defaults,
// its page is the role's with the meshes' switch hidden, and its own tests pass
TEST_F(ExampleModsTest, TheTerrainTakesTheRetextureRoleAndItsRenamedTexturesGiveTheirWords)
{
	UseExample("serapeum_library");
	UseExample("terrain");
	const auto lands = _folder / "terrain" / "assets" / "textures" / "lands";
	std::filesystem::create_directories(lands / "EgyptianGod");
	std::ofstream(lands / "EgyptianGod" / "DesertSand_EgyptianGod_Sand_2.png", std::ios::binary) << "png";
	std::ofstream(lands / "EgyptianGod" / "EgyptianGod_Rock_1.png", std::ios::binary) << "png";
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> roles;
	ModLoader_EachRole(
	    _scripts,
	    [](const char* modId, const char* role, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + role);
	    },
	    &roles);
	EXPECT_EQ(roles, (std::vector<std::string> {"terrain|retexture"}));
	std::vector<std::string> words;
	ModLoader_EachGroundWords(
	    _scripts,
	    [](const char* modId, const char* texture, const char* biome, const char* ground, void* context) {
		    if (std::string_view(modId) == "terrain")
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(std::string(texture) + "|" + biome + "|" + ground);
		    }
	    },
	    &words);
	EXPECT_EQ(words, (std::vector<std::string> {"EgyptianGod_Sand_2|desert|sand"}));
	struct Setting
	{
		std::string name;
		int hidden {0};
	};
	std::vector<Setting> settings;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* /*label*/, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t /*defaultValue*/, int64_t /*value*/, int /*play*/, int hidden,
	       void* context) {
		    if (std::string_view(modId) == "terrain")
		    {
			    static_cast<std::vector<Setting>*>(context)->push_back({.name = name, .hidden = hidden});
		    }
	    },
	    &settings);
	const auto find = [&settings](std::string_view name) { return std::ranges::find(settings, name, &Setting::name); };
	ASSERT_NE(find("lands"), settings.end());
	ASSERT_NE(find("max_texture_size"), settings.end());
	ASSERT_NE(find("tiling"), settings.end());
	ASSERT_NE(find("meshes"), settings.end());
	EXPECT_EQ(find("meshes")->hidden, 1);
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	ModLoader_RunTests(_scripts, keep, &results);
	size_t terrainTests = 0;
	for (const auto& result : results)
	{
		if (result.starts_with("terrain|"))
		{
			++terrainTests;
			EXPECT_NE(result.find("|1|"), std::string::npos) << result;
		}
	}
	EXPECT_EQ(terrainTests, 2U);
}

// The grass example: each picture of its assets/ a kind of grass by its name, growing by the land's words (its kind's,
// or the picture's own), its kind's numbers shared by its pictures; a name that breaks the rule is left out, saying why;
// its own tests pass
TEST_F(ExampleModsTest, TheGrassMakesAKindOfEachPictureGrowingByTheLandsWords)
{
	UseExample("serapeum_library");
	UseExample("grass");
	// the test's own pictures in place of the mod's samples
	std::filesystem::remove_all(_folder / "grass" / "assets");
	std::filesystem::create_directories(_folder / "grass" / "assets");
	for (const char* name : {"grass_a_1P.png", "grass_b_2P.png", "SavannaGrass_dry_grass_c_1P.png",
	                         "Desert_tall_grass_d_3P.png", "grass_e.png", "Swamp_grass_f_1P.png", "moss_g_1P.png"})
	{
		std::ofstream(_folder / "grass" / "assets" / name, std::ios::binary) << "picture";
	}
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("assets/grass_e.png: its name ends with its planes, _0P to _3P, left out"));
	EXPECT_TRUE(_game.Logged("assets/Swamp_grass_f_1P.png: no biome or ground is called Swamp, left out"));
	EXPECT_TRUE(_game.Logged("assets/moss_g_1P.png: it names none of the kinds, left out"));
	// the page's labels are the mod's texts (setting.grass) and the library's (setting.shown, setting.amount)
	std::map<std::string, std::string> labels;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* label, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t /*defaultValue*/, int64_t /*value*/, int /*play*/, int /*hidden*/,
	       void* context) {
		    if (std::string_view(modId) == "grass")
		    {
			    (*static_cast<std::map<std::string, std::string>*>(context))[name] = label;
		    }
	    },
	    &labels);
	EXPECT_EQ(labels["grass_amount"], "Grass");
	EXPECT_EQ(labels["grass_kinds.grass_a.enabled"], "Shown");
	EXPECT_EQ(labels["grass_kinds.grass_a.amount"], "Amount");
	std::map<std::string, ModSdkPlantWords> words;
	EXPECT_EQ(ModLoader_EachPlantWords(
	              _scripts,
	              [](const char* /*modId*/, const char* name, const ModSdkPlantWords* given, void* context) {
		              (*static_cast<std::map<std::string, ModSdkPlantWords>*>(context))[name] = *given;
	              },
	              &words),
	          4);
	// meadow, forest and jungle are the first three biome words, savanna the fourth and desert the fifth; grass the first
	// ground word, soil the seventh
	ASSERT_TRUE(words.contains("grass_a"));
	EXPECT_EQ(words["grass_a"].biomes, 0b111U);
	EXPECT_EQ(words["grass_a"].grounds, 0b1U);
	EXPECT_EQ(words["grass_a"].slopeFull, 24000);
	EXPECT_EQ(words["grass_a"].slopeNone, 31000);
	// a picture's own words in place of its kind's: the savanna's grass alone, and the desert's (a picture may say so)
	ASSERT_TRUE(words.contains("savannagrass_dry_grass_c"));
	EXPECT_EQ(words["savannagrass_dry_grass_c"].biomes, 1U << 3U);
	EXPECT_EQ(words["savannagrass_dry_grass_c"].grounds, 0b1U);
	ASSERT_TRUE(words.contains("desert_tall_grass_d"));
	EXPECT_EQ(words["desert_tall_grass_d"].biomes, 1U << 4U);
	EXPECT_EQ(words["desert_tall_grass_d"].grounds, 0b1U);
	// the grass's 60 a cell shared by its two pictures
	std::map<std::string, int64_t> densities;
	ModLoader_EachPlant(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char*, const char*, const char*, const char*, int64_t density,
	       int64_t, int64_t, int, int, int, int64_t, int, int64_t, const char*, int64_t, const char*, int, int,
	       void* context) { (*static_cast<std::map<std::string, int64_t>*>(context))[name] = density; },
	    &densities);
	EXPECT_EQ(densities["grass_a"], 30000);
	EXPECT_EQ(densities["grass_b"], 30000);
	EXPECT_EQ(densities["savannagrass_dry_grass_c"], 40000);
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	ModLoader_RunTests(_scripts, keep, &results);
	for (const auto& result : results)
	{
		if (result.starts_with("grass|"))
		{
			EXPECT_NE(result.find("|1|"), std::string::npos) << result;
		}
	}
}

// The plants example: each file a kind of its table by its name, in its group, growing by the land's words; the flat
// flowers' group off by default; its own tests pass
TEST_F(ExampleModsTest, ThePlantsMakeAKindOfEachFileInItsGroupByTheLandsWords)
{
	UseExample("serapeum_library");
	UseExample("plants");
	std::filesystem::create_directories(_folder / "plants" / "assets");
	for (const char* name : {"flower_red_1P.png", "bush_round_2P.png", "dry_bush_a_2P.png", "cactus_tall_3P.png",
	                         "dune_plant_a_2P.png", "Savanna_bush_b_2P.png"})
	{
		std::ofstream(_folder / "plants" / "assets" / name, std::ios::binary) << "picture";
	}
	EXPECT_EQ(Start(), 2);
	std::map<std::string, ModSdkPlantWords> words;
	ModLoader_EachPlantWords(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const ModSdkPlantWords* given, void* context) {
		    (*static_cast<std::map<std::string, ModSdkPlantWords>*>(context))[name] = *given;
	    },
	    &words);
	// meadow, forest, jungle, savanna, desert, beach: bits 0 to 5; grass, sand, rock, mud, snow, ice, soil: 0 to 6
	ASSERT_TRUE(words.contains("cactus_tall"));
	EXPECT_EQ(words["cactus_tall"].biomes, 1U << 4U);
	EXPECT_EQ(words["cactus_tall"].grounds, (1U << 1U) | (1U << 2U) | (1U << 6U));
	EXPECT_EQ(words["cactus_tall"].patchMean, 350);
	ASSERT_TRUE(words.contains("savanna_bush_b"));
	EXPECT_EQ(words["savanna_bush_b"].biomes, 1U << 3U);
	ASSERT_TRUE(words.contains("dune_plant_a"));
	EXPECT_EQ(words["dune_plant_a"].biomes, (1U << 4U) | (1U << 5U));
	// the groups and their switches: the flat flowers off by default
	std::map<std::string, int64_t> defaults;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* /*label*/, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t defaultValue, int64_t /*value*/, int /*play*/, int /*hidden*/,
	       void* context) {
		    if (std::string_view(modId) == "plants")
		    {
			    (*static_cast<std::map<std::string, int64_t>*>(context))[name] = defaultValue;
		    }
	    },
	    &defaults);
	ASSERT_TRUE(defaults.contains("all_amount"));
	ASSERT_TRUE(defaults.contains("flowers_enabled"));
	EXPECT_EQ(defaults["flowers_enabled"], 0);
	EXPECT_EQ(defaults["bushes_enabled"], 1);
	EXPECT_EQ(defaults["desert_enabled"], 1);
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	ModLoader_RunTests(_scripts, keep, &results);
	size_t plantsTests = 0;
	for (const auto& result : results)
	{
		if (result.starts_with("plants|"))
		{
			++plantsTests;
			EXPECT_NE(result.find("|1|"), std::string::npos) << result;
		}
	}
	EXPECT_EQ(plantsTests, 2U);
}

// The plants' water's edge: the reeds by fresh water on any bank's ground (the desert's too, by no biome), the water
// plants on the game's own wet grounds, both by fresh water
TEST_F(ExampleModsTest, ThePlantsReedsAndWaterPlantsGrowByFreshWater)
{
	UseExample("serapeum_library");
	UseExample("plants");
	std::filesystem::create_directories(_folder / "plants" / "assets");
	for (const char* name : {"rushes_tall_2P.png", "water_plant_lily_0P.png"})
	{
		std::ofstream(_folder / "plants" / "assets" / name, std::ios::binary) << "picture";
	}
	EXPECT_EQ(Start(), 2);
	std::map<std::string, ModSdkPlantWords> words;
	ModLoader_EachPlantWords(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const ModSdkPlantWords* given, void* context) {
		    (*static_cast<std::map<std::string, ModSdkPlantWords>*>(context))[name] = *given;
	    },
	    &words);
	ASSERT_TRUE(words.contains("rushes_tall"));
	EXPECT_EQ(words["rushes_tall"].biomes, 0U);
	EXPECT_NE(words["rushes_tall"].grounds, 0U);
	struct Plant
	{
		std::string grounds;
		int flat {0};
		int64_t nearFreshWater {0};
	};
	std::map<std::string, Plant> plants;
	ModLoader_EachPlant(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char*, const char*, const char* grounds, const char*, int64_t,
	       int64_t, int64_t, int flat, int, int, int64_t, int, int64_t, const char*, int64_t nearFreshWater, const char*, int,
	       int, void* context) {
		    (*static_cast<std::map<std::string, Plant>*>(context))[name] = {
		        .grounds = grounds, .flat = flat, .nearFreshWater = nearFreshWater};
	    },
	    &plants);
	EXPECT_EQ(plants["rushes_tall"].nearFreshWater, 3);
	ASSERT_TRUE(plants.contains("water_plant_lily"));
	EXPECT_EQ(plants["water_plant_lily"].flat, 1);
	EXPECT_EQ(plants["water_plant_lily"].nearFreshWater, 1);
	EXPECT_NE(plants["water_plant_lily"].grounds.find("shallow_water"), std::string::npos);
	// a water plant is no kind of words: it grows on the game's own wet grounds
	EXPECT_FALSE(words.contains("water_plant_lily") && words["water_plant_lily"].grounds != 0U);
}

// The plants' beach: its things lying on the beach's sand by the sea, the algae and coral in the shallows by the game's
// own grounds, 30% of the group kept in the shallows
TEST_F(ExampleModsTest, ThePlantsBeachThingsLieOnTheBeachAndInTheShallows)
{
	UseExample("serapeum_library");
	UseExample("plants");
	std::filesystem::create_directories(_folder / "plants" / "assets");
	for (const char* name : {"shells_spiral_0P.png", "coral_red_0P.png", "algae_green_0P.png"})
	{
		std::ofstream(_folder / "plants" / "assets" / name, std::ios::binary) << "picture";
	}
	EXPECT_EQ(Start(), 2);
	struct Plant
	{
		std::string grounds;
		std::string near;
		int flat {0};
	};
	std::map<std::string, Plant> plants;
	ModLoader_EachPlant(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char*, const char*, const char* grounds, const char* near, int64_t,
	       int64_t, int64_t, int flat, int, int, int64_t, int, int64_t, const char*, int64_t, const char*, int, int,
	       void* context) {
		    (*static_cast<std::map<std::string, Plant>*>(context))[name] = {.grounds = grounds, .near = near, .flat = flat};
	    },
	    &plants);
	ASSERT_EQ(plants.size(), 3U);
	EXPECT_EQ(plants["shells_spiral"].flat, 1);
	EXPECT_NE(plants["shells_spiral"].near.find("sea"), std::string::npos);
	EXPECT_EQ(plants["coral_red"].grounds, "shallow_water");
	EXPECT_NE(plants["algae_green"].grounds.find("wet_sand"), std::string::npos);
	std::map<std::string, int64_t> defaults;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* /*label*/, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t defaultValue, int64_t /*value*/, int /*play*/, int /*hidden*/,
	       void* context) {
		    if (std::string_view(modId) == "plants")
		    {
			    (*static_cast<std::map<std::string, int64_t>*>(context))[name] = defaultValue;
		    }
	    },
	    &defaults);
	EXPECT_EQ(defaults["beach_shallows"], 30);
}

// The plants' 3D plants: each model a kind of the table's models (a picture's kind and a model's apart: a flat flower and
// a 3D flower are two kinds), growing by the land's words; a model naming no 3D kind is left out
TEST_F(ExampleModsTest, ThePlantsModelsAreTheirOwnKinds)
{
	UseExample("serapeum_library");
	UseExample("plants");
	std::filesystem::create_directories(_folder / "plants" / "assets");
	for (const char* name : {"flower_daisy.glb", "flower_red_1P.png", "fern_big.glb", "Jungle_flower_orchid.glb", "cactus.glb"})
	{
		std::ofstream(_folder / "plants" / "assets" / name, std::ios::binary) << "model";
	}
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("assets/cactus.glb: it names none of the 3D kinds, left out"));
	std::map<std::string, std::string> meshes;
	ModLoader_EachPlant(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char* /*texture*/, const char* mesh, const char*, const char*,
	       int64_t, int64_t, int64_t, int, int, int, int64_t, int, int64_t, const char*, int64_t, const char*, int, int,
	       void* context) { (*static_cast<std::map<std::string, std::string>*>(context))[name] = mesh; },
	    &meshes);
	EXPECT_EQ(meshes["flower_daisy"], "assets/flower_daisy");
	EXPECT_EQ(meshes["flower_red"], "");
	EXPECT_EQ(meshes["fern_big"], "assets/fern_big");
	std::map<std::string, ModSdkPlantWords> words;
	ModLoader_EachPlantWords(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const ModSdkPlantWords* given, void* context) {
		    (*static_cast<std::map<std::string, ModSdkPlantWords>*>(context))[name] = *given;
	    },
	    &words);
	// a 3D flower of meadow and forest grass; one named for the jungle grows there alone
	EXPECT_EQ(words["flower_daisy"].biomes, 0b11U);
	EXPECT_EQ(words["jungle_flower_orchid"].biomes, 1U << 2U);
	EXPECT_EQ(words["fern_big"].biomes, (1U << 1U) | (1U << 2U));
}

// A table of kinds read from the folders its spec names alone (one missing is skipped), and two files naming one kind
// give it once: the later is refused with one line
TEST_F(ExampleModsTest, TheLibrarysListedKindsReadTheirFoldersAloneAndAKindNamedTwiceOnce)
{
	UseExample("serapeum_library");
	WriteMod("ferns", {{"data.lua", "require('serapeum_library.kinds').listed({ group = 'ferns', folders = { 'wanted', "
	                                "'missing' }, kinds = { { word = 'fern', density = 10, size = { 1, 2 }, ground = { "
	                                "'grass' } } } })\n"},
	                   {"assets/wanted/fern_a_1P.png", "picture"},
	                   {"assets/wanted/fern_A_2P.png", "picture"},
	                   {"assets/wanted/fern_c_1P.png", "picture"},
	                   {"assets/other/fern_b_1P.png", "picture"},
	                   {"assets/other/moss_1P.png", "picture"}});
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("assets/wanted/fern_a_1P.png: it names the kind fern_a, assets/wanted/fern_A_2P.png's "
	                         "already, left out"));
	EXPECT_FALSE(_game.Logged("moss_1P"));
	std::map<std::string, int> defined;
	ModLoader_EachPlant(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const char*, const char*, const char*, const char*, int64_t, int64_t,
	       int64_t, int, int, int, int64_t, int, int64_t, const char*, int64_t, const char*, int, int,
	       void* context) { ++(*static_cast<std::map<std::string, int>*>(context))[name]; },
	    &defined);
	EXPECT_EQ(defined, (std::map<std::string, int> {{"fern_a", 1}, {"fern_c", 1}}));
}

// serapeum_library.movement's builders check their numbers, its presets build, and the critters' kinds take their words
// (a file's own over its kind's) and their movement to the game
TEST_F(ExampleModsTest, TheLibrarysMovementGivesACritterKindItsRoutineAndWords)
{
	UseExample("serapeum_library");
	WriteMod(
	    "bugs",
	    {{"data.lua", "local movement = require('serapeum_library.movement')\n"
	                  "print(pcall(movement.walk, { jump = 1 }))\n"
	                  "print(pcall(movement.hover, { loop = 50 }))\n"
	                  "require('serapeum_library.kinds').critters({ kinds = { { 'butterfly', 'butterflies' } }, colours = {},\n"
	                  "  places = {}, no_kind = 'no kind', no_place = 'no place', volumes = {}, groups = {},\n"
	                  "  numbers = { butterflies = { density = 3, size = { 80, 120 }, loop = 400, group = 'butterflies',\n"
	                  "    words = { biomes = { 'meadow', 'forest' }, grounds = { 'grass' } },\n"
	                  "    movement = movement.presets.butterfly } } })\n"},
	     {"assets/butterfly_blue.gif", "gif"},
	     {"assets/SavannaGrass_butterfly_dry.gif", "gif"}});
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("serapeum_library.movement.walk: no key jump"));
	EXPECT_TRUE(_game.Logged("serapeum_library.movement.hover: loop is a number from 0 to 10"));
	std::map<std::string, ModSdkCritterMovement> given;
	EXPECT_EQ(ModLoader_EachCritterMovement(
	              _scripts,
	              [](const char* /*modId*/, const char* name, const ModSdkCritterMovement* movement, void* context) {
		              (*static_cast<std::map<std::string, ModSdkCritterMovement>*>(context))[name] = *movement;
	              },
	              &given),
	          2);
	ASSERT_TRUE(given.contains("butterfly_blue"));
	EXPECT_EQ(given["butterfly_blue"].biomes, 0b11U);
	EXPECT_EQ(given["butterfly_blue"].grounds, 0b1U);
	EXPECT_EQ(given["butterfly_blue"].routine, k_ModSdkRoutineHover);
	EXPECT_EQ(given["butterfly_blue"].loop, 400);
	EXPECT_EQ(given["butterfly_blue"].restMost, 6000);
	EXPECT_EQ(given["butterfly_blue"].reach, 15000);
	// its file's own words over its kind's: the savanna's grass
	ASSERT_TRUE(given.contains("savannagrass_butterfly_dry"));
	EXPECT_EQ(given["savannagrass_butterfly_dry"].biomes, 1U << 3U);
	EXPECT_EQ(given["savannagrass_butterfly_dry"].grounds, 0b1U);
}

// The critters example: each GIF of its assets/ a critter kind by its name, living by its kind's words or the file's own
// and moving by its kind's preset; its own tests pass
TEST_F(ExampleModsTest, TheCrittersMakeAKindOfEachPictureLivingByTheLandsWords)
{
	UseExample("serapeum_library");
	UseExample("critters");
	std::filesystem::create_directories(_folder / "critters" / "assets");
	for (const char* name :
	     {"butterfly_blue.gif", "Beach_crab_red.gif", "SavannaGrass_butterfly_dry.gif", "ant_black.gif", "Swamp_crab_x.gif"})
	{
		std::ofstream(_folder / "critters" / "assets" / name, std::ios::binary) << "gif";
	}
	EXPECT_EQ(Start(), 2);
	std::map<std::string, ModSdkCritterMovement> given;
	ModLoader_EachCritterMovement(
	    _scripts,
	    [](const char* /*modId*/, const char* name, const ModSdkCritterMovement* movement, void* context) {
		    (*static_cast<std::map<std::string, ModSdkCritterMovement>*>(context))[name] = *movement;
	    },
	    &given);
	// the butterflies: meadow and forest grass, hovering by the approved routine
	ASSERT_TRUE(given.contains("butterfly_blue"));
	EXPECT_EQ(given["butterfly_blue"].biomes, 0b11U);
	EXPECT_EQ(given["butterfly_blue"].grounds, 0b1U);
	EXPECT_EQ(given["butterfly_blue"].routine, k_ModSdkRoutineHover);
	EXPECT_EQ(given["butterfly_blue"].restMost, 6000);
	// a file's own words in place of its kind's
	ASSERT_TRUE(given.contains("savannagrass_butterfly_dry"));
	EXPECT_EQ(given["savannagrass_butterfly_dry"].biomes, 1U << 3U);
	// the crabs on the beach (the sixth biome word), walking sideways; the ants of the meadow, desert and savanna
	ASSERT_TRUE(given.contains("beach_crab_red"));
	EXPECT_EQ(given["beach_crab_red"].biomes, 1U << 5U);
	EXPECT_EQ(given["beach_crab_red"].routine, k_ModSdkRoutineWalk);
	EXPECT_EQ(given["beach_crab_red"].sideways, 1);
	ASSERT_TRUE(given.contains("ant_black"));
	EXPECT_EQ(given["ant_black"].biomes, (1U << 0U) | (1U << 3U) | (1U << 4U));
	// a word the SDK has not leaves the file out
	EXPECT_FALSE(given.contains("swamp_crab_x"));
	std::vector<std::string> results;
	const auto keep = [](const char* modId, const char* test, int passed, const char* why, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + test + "|" +
		                                                           std::to_string(passed) + "|" + why);
	};
	ModLoader_RunTests(_scripts, keep, &results);
	size_t crittersTests = 0;
	for (const auto& result : results)
	{
		if (result.starts_with("critters|"))
		{
			++crittersTests;
			EXPECT_NE(result.find("|1|"), std::string::npos) << result;
		}
	}
	EXPECT_EQ(crittersTests, 3U);
}

// serapeum_library.land's questions, required by a mod built on the Serapeum Library and run in that mod's own state: the
// land's side from the land, and with no land to read (this fake game has none) each reading says nothing, never an error
TEST_F(ExampleModsTest, TheLibrarysLandAnswersTheLandsSizeAndNothingWithNoLand)
{
	UseExample("serapeum_library");
	std::filesystem::create_directories(_folder / "asker");
	std::ofstream(_folder / "asker" / "mod.txt", std::ios::binary)
	    << "id: asker\nname: Asker\napi: 1\nrequires: serapeum_library\n";
	std::ofstream(_folder / "asker" / "control.lua", std::ios::binary)
	    << "local land = require('serapeum_library.land')\n"
	       "sdk.on.turn(function()\n"
	       "  print('read', land.biome_at(0, 0), land.slope_at(0, 0), land.near_fresh_water(0, 0, 20),\n"
	       "        land.on_figure(0, 0), land.reading(0, 0), land.size())\n"
	       "end)\n";
	ASSERT_EQ(ModLoader_SetModEnabled(_folder.string().c_str(), "asker", 1), static_cast<int>(ModLoaderSetResult::Kept));
	EXPECT_EQ(Start(), 2);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_NE(std::ranges::find(_game.lines, "asker: read\tnil\tnil\tfalse\tfalse\tnil\t5120"), _game.lines.end());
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
	EXPECT_EQ(_game.replacements,
	          (std::vector<std::string> {"example_cart|BuildingEgyptianCart|example_cart:assets/cart/cart"}));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "abode"), 1);
}

// A mod's settings.lua returns its settings, made by serapeum_library.settings: in their order, a play setting marked as one,
// and a misspelt key refused by the setting's id
TEST_F(ExampleModsTest, TheLibrarysUiBuildsTheSettingsASettingsFileReturns)
{
	UseExample("serapeum_library");
	std::filesystem::create_directories(_folder / "page_user");
	std::ofstream(_folder / "page_user" / "mod.txt", std::ios::binary)
	    << "id: page_user\nname: Page user\napi: 1\nrequires: serapeum_library\n";
	std::ofstream(_folder / "page_user" / "settings.lua", std::ios::binary)
	    << "local ui = require('serapeum_library.settings')\n"
	       "print(pcall(ui.toggle, { id = 'oops', defualt = true }))\n"
	       "return {\n"
	       "  ui.section({ id = 'general', label = 'General' }),\n"
	       "  ui.toggle({ id = 'wind', default = true, label = 'Wind' }),\n"
	       "  ui.slider({ id = 'herds', min = 0, max = 6, step = 1, default = 3, label = 'Herds', affects = 'play' }),\n"
	       "  ui.list({ id = 'kinds', items = { 'fern' }, preview = 'plant', label = 'Each kind',\n"
	       "            fields = { size = { type = 'slider', min = 25, max = 400, step = 5, default = 100 } } }),\n"
	       "}\n";
	ASSERT_EQ(ModLoader_SetModEnabled(_folder.string().c_str(), "page_user", 1), static_cast<int>(ModLoaderSetResult::Kept));
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(std::ranges::any_of(_game.lines, [](const std::string& line) {
		return line.find("serapeum_library.settings: setting oops has no key defualt") != std::string::npos;
	}));
	std::vector<std::string> settings;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* label, int kind, int64_t /*least*/, int64_t most, int64_t /*step*/,
	       const char* /*choices*/, int64_t /*defaultValue*/, int64_t /*value*/, int play, int /*hidden*/, void* context) {
		    if (std::string_view(modId) == "page_user")
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(std::string(name) + "|" + label + "|" +
			                                                               std::to_string(kind) + "|" + std::to_string(most) +
			                                                               "|" + std::to_string(play));
		    }
	    },
	    &settings);
	EXPECT_EQ(settings, (std::vector<std::string> {"general|General|" + std::to_string(k_ModSdkHeading) + "|0|0",
	                                               "wind|Wind|0|1|0", "herds|Herds|1|6|1", "kinds.fern.size|size|1|400|0"}));
	std::vector<std::string> previews;
	ModLoader_EachListPreview(
	    _scripts,
	    [](const char* mod, const char* list, const char* preview, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod) + "|" + list + "|" + preview);
	    },
	    &previews);
	EXPECT_EQ(previews, (std::vector<std::string> {"page_user|kinds|plant"}));
}

// A mod's own module may not take the name of a mod it requires, which require reaches by that name
TEST_F(ExampleModsTest, AModuleNamedAfterARequiredModRefusesTheMod)
{
	UseExample("serapeum_library");
	std::filesystem::create_directories(_folder / "shadow" / "scripts");
	std::ofstream(_folder / "shadow" / "mod.txt", std::ios::binary)
	    << "id: shadow\nname: Shadow\napi: 1\nrequires: serapeum_library\n";
	std::ofstream(_folder / "shadow" / "data.lua", std::ios::binary) << "print('ran')\n";
	std::ofstream(_folder / "shadow" / "scripts" / "serapeum_library.lua", std::ios::binary) << "return {}\n";
	ASSERT_EQ(ModLoader_SetModEnabled(_folder.string().c_str(), "shadow", 1), static_cast<int>(ModLoaderSetResult::Kept));
	Start();
	EXPECT_NE(std::ranges::find(_game.lines,
	                            "shadow: refused: its module scripts/serapeum_library has the name of a mod it requires"),
	          _game.lines.end());
	EXPECT_EQ(std::ranges::find(_game.lines, "shadow: ran"), _game.lines.end());
}

// A content mod takes a role by declaring it, and the game finds the role's mod and its settings by the role, never by
// a mod's id
TEST_F(ExampleModsTest, AModTakesARoleByDeclaringIt)
{
	UseExample("serapeum_library");
	WriteMod("looks", {{"data.lua", "sdk.define.retexture()\n"},
	                   {"settings.lua", "local ui = require('serapeum_library.settings')\n"
	                                    "return { ui.choice({ id = 'max_texture_size', values = { '512', '1024' }, "
	                                    "default = '1024' }) }\n"}});
	WriteMod("screen", {{"data.lua", "sdk.define.display()\nprint(pcall(sdk.define.display))\n"},
	                    {"control.lua", "print(pcall(sdk.define.retexture))\n"}});
	EXPECT_EQ(Start(), 3);
	std::vector<std::string> roles;
	EXPECT_EQ(ModLoader_EachRole(
	              _scripts,
	              [](const char* modId, const char* role, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + role);
	              },
	              &roles),
	          2);
	// a role declared twice is taken once; a role is taken only in the data stage
	EXPECT_EQ(roles, (std::vector<std::string> {"looks|retexture", "screen|display"}));
	EXPECT_TRUE(_game.Logged("screen: false\tsdk.define.retexture: a role is taken only in the data stage (data.lua)"));
}

// serapeum_library.settings's preset is a choice whose values set the mod's other settings; a misspelt key fails there
TEST_F(ExampleModsTest, TheLibrarysPresetSetsTheModsOtherSettings)
{
	UseExample("serapeum_library");
	WriteMod("lush", {{"data.lua", ""},
	                  {"settings.lua", "local ui = require('serapeum_library.settings')\n"
	                                   "return { ui.preset({ id = 'preset', values = { 'low', 'lush' }, default = 'lush',\n"
	                                   "  presets = { low = { density = 50 }, lush = { density = 150 } } }),\n"
	                                   "  ui.slider({ id = 'density', min = 0, max = 200, step = 10, default = 100 }) }\n"}});
	WriteMod("typo",
	         {{"data.lua", ""},
	          {"settings.lua", "local ui = require('serapeum_library.settings')\n"
	                           "return { ui.preset({ id = 'preset', values = { 'a' }, default = 'a', preset = {} }) }\n"}});
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> given;
	ModLoader_EachPresetValue(
	    _scripts,
	    [](const char* mod, const char* /*preset*/, int64_t choice, const char* setting, int64_t value, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod) + "|" + std::to_string(choice) + "|" +
		                                                               setting + "|" + std::to_string(value));
	    },
	    &given);
	EXPECT_EQ(given, (std::vector<std::string> {"lush|0|density|50", "lush|1|density|150"}));
	EXPECT_TRUE(_game.Logged("serapeum_library.settings: setting preset has no key preset"));
}

// serapeum_library.kinds finds a mod's plants and critters from its files' names by the one rule, <Words>_<name>: a name of
// another form is left out with a line saying why
TEST_F(ExampleModsTest, TheLibrarysNatureFindsAModsPlantsAndCrittersByTheirNames)
{
	UseExample("serapeum_library");
	WriteMod("meadow_kit",
	         {{"data.lua",
	           "local kinds = require('serapeum_library.kinds')\n"
	           "kinds.listed({ group = 'meadow', kinds = { { word = 'grass', density = 4, size = { 600, 1200 },\n"
	           "  biomes = { 'meadow' } } } })\n"
	           "kinds.critters({ kinds = { { 'bee', 'bees' }, { 'bees', 'bees' } }, colours = { 'blue' },\n"
	           "  coloured = 'firefly', places = { { 'meadow', 'meadow' } }, no_kind = 'no critter', no_place = 'no place',\n"
	           "  numbers = { bees = { density = 6, size = { 3600, 4800 }, loop = 300, group = 'swarms' } },\n"
	           "  volumes = { meadow = 45 }, groups = {} })\n"},
	          {"assets/Meadow_grass_1_2P.png", ""},
	          {"assets/Swamp_grass_2_2P.png", ""},
	          {"assets/Bees_moving.gif", ""},
	          {"assets/MeadowGrass_Bees_meadow.gif", ""},
	          {"assets/Moving_Bees.gif", ""},
	          {"assets/Meadow_birds.mp3", ""}});
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> plants;
	EXPECT_EQ(
	    ModLoader_EachPlant(
	        _scripts,
	        [](const char* modId, const char* name, const char* texture, const char* /*mesh*/, const char* /*grounds*/,
	           const char* /*near*/, int64_t /*density*/, int64_t least, int64_t most, int /*flat*/, int /*tinted*/,
	           int /*shape*/, int64_t /*maxSlope*/, int /*groundColour*/, int64_t /*saturation*/, const char* /*group*/,
	           int64_t /*nearFreshWater*/, const char* /*biomes*/, int /*biomeReplace*/, int /*desertLand*/, void* context) {
		        static_cast<std::vector<std::string>*>(context)->push_back(
		            std::string(modId) + ":" + name + "|" + texture + "|" + std::to_string(least) + "-" + std::to_string(most));
	        },
	        &plants),
	    1);
	EXPECT_EQ(plants, (std::vector<std::string> {"meadow_kit:meadow_grass_1|assets/Meadow_grass_1_2P|600-1200"}));
	EXPECT_TRUE(_game.Logged("meadow_kit: assets/Swamp_grass_2_2P.png: no biome or ground is called Swamp, left out"));
	std::vector<std::string> critters;
	EXPECT_EQ(ModLoader_EachCritter(
	              _scripts,
	              [](const char* modId, const char* name, const char* animation, const char* kind, const char* /*colour*/,
	                 int64_t /*density*/, int64_t /*sizeLeast*/, int64_t /*sizeMost*/, int64_t /*loop*/, int /*when*/,
	                 const char* /*group*/, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + ":" + name + "|" +
		                                                                         animation + "|" + kind);
	              },
	              &critters),
	          2);
	// where it lives may come first: <Biome><Ground>_<Kind>_<name>
	EXPECT_EQ(critters, (std::vector<std::string> {"meadow_kit:bees_moving|assets/Bees_moving|bees",
	                                               "meadow_kit:meadowgrass_bees_meadow|assets/MeadowGrass_Bees_meadow|bees"}));
	// the old form, its critter's word anywhere in the name, is another name now
	EXPECT_TRUE(_game.Logged("meadow_kit: assets/Moving_Bees.gif: no critter, left out"));
	std::vector<std::string> ambiences;
	EXPECT_EQ(ModLoader_EachAmbience(
	              _scripts,
	              [](const char* modId, const char* name, const char* sound, const char* place, int64_t volume, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + ":" + name + "|" + sound +
		                                                                         "|" + place + "|" + std::to_string(volume));
	              },
	              &ambiences),
	          1);
	EXPECT_EQ(ambiences, (std::vector<std::string> {"meadow_kit:meadow_birds|assets/Meadow_birds|meadow|45"}));
}

// a land texture renamed with words before its name says what its ground is for the mods' reads: the retexture
// role's mod declares them through the library (serapeum_library.textures), the texture by its catalog name
TEST_F(ExampleModsTest, ARenamedLandTextureGivesItsGroundsWordsToTheGame)
{
	UseExample("serapeum_library");
	const std::string lands = "assets/textures/lands/";
	WriteMod("terrain", {{"data.lua", "sdk.define.retexture()\nrequire('serapeum_library.textures').ground_words()\n"},
	                     {lands + "EgyptianGod/EgyptianGod_Sand_1.png", ""},
	                     {lands + "EgyptianGod/DesertSand_EgyptianGod_Sand_2.png", ""},
	                     {lands + "EgyptianGod/Swampy_EgyptianGod_Rock_1.png", ""},
	                     {lands + "Land1/Snow_Land1_Snow_3.png", ""},
	                     {lands + "_all/" + std::string(40, 'a') + ".png", ""}});
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> words;
	EXPECT_EQ(ModLoader_EachGroundWords(
	              _scripts,
	              [](const char* modId, const char* texture, const char* biome, const char* ground, void* context) {
		              // the terrain mod's own, after the library's words for the game's 76 textures
		              if (std::string_view(modId) == "terrain")
		              {
			              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + texture + "|" +
			                                                                         biome + "|" + ground);
		              }
	              },
	              &words),
	          76 + 2);
	EXPECT_EQ(words, (std::vector<std::string> {"terrain|EgyptianGod_Sand_2|desert|sand", "terrain|Land1_Snow_3|snow|snow"}));
	EXPECT_TRUE(_game.Logged("terrain: assets/textures/lands/EgyptianGod/Swampy_EgyptianGod_Rock_1.png: no biome or ground is "
	                         "called Swampy, left out"));
	EXPECT_FALSE(_game.Logged("_all"));
}

// the retexture role's page from the library: the textures' switches and size, the tiling for every land and each of
// the game's lands' own; a hidden meshes' switch is off
TEST_F(ExampleModsTest, TheRetexturePageHasEachLandsTiling)
{
	UseExample("serapeum_library");
	WriteMod("terrain", {{"data.lua", "require('serapeum_library.textures').retexture()\n"},
	                     {"settings.lua", "return require('serapeum_library.textures').page({ labels = 'short', "
	                                      "meshes = false })\n"}});
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> settings;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* label, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t defaultValue, int64_t /*value*/, int /*play*/, int hidden,
	       void* context) {
		    if (std::string_view(modId) == "terrain")
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(
			        std::string(name) + "|" + label + "|" + std::to_string(defaultValue) + "|" + std::to_string(hidden));
		    }
	    },
	    &settings);
	// two sections, four settings, then the lands strip's 21 lands' own
	ASSERT_EQ(settings.size(), 2U + 4 + 21);
	EXPECT_EQ(settings.at(1), "lands|Ground textures|1|0");
	EXPECT_EQ(settings.at(2), "meshes|Mesh textures|0|1");
	EXPECT_EQ(settings.at(6), "land_tiling.land1.tiling|Tiling|0|0");
	EXPECT_EQ(settings.back(), "land_tiling.fourplayers.tiling|Tiling|0|0");
	// the strip: a row a land, labelled by its readable name, its textures the engine's
	std::vector<std::string> lands;
	ModLoader_EachListObject(
	    _scripts,
	    [](const char* modId, const char* list, const char* item, const char* /*group*/, const char* /*picture*/,
	       const char* /*switchField*/, const char* label, const char* strip, void* context) {
		    if (std::string_view(modId) == "terrain")
		    {
			    static_cast<std::vector<std::string>*>(context)->push_back(std::string(list) + "|" + item + "|" + label + "|" +
			                                                               strip);
		    }
	    },
	    &lands);
	ASSERT_EQ(lands.size(), 21U);
	EXPECT_EQ(lands.front(), "land_tiling|land1|Land1|land_textures");
	EXPECT_EQ(lands.back(), "land_tiling|fourplayers|FourPlayers|land_textures");
}

// the library's own words for the game's textures, by their keys, come first in the load order, so a later mod's for
// the same key, and a renamed texture's by its name, go over them (the game takes the last for a key, a name before a
// key)
TEST_F(ExampleModsTest, TheLibrarysDefaultWordsComeBeforeAModsOwn)
{
	UseExample("serapeum_library");
	const std::string first(40, 'a');
	const std::string second(40, 'b');
	std::ofstream(_folder / "serapeum_library" / "scripts" / "land" / "default_words.lua", std::ios::binary)
	    << "return { ['" << second << "'] = { biome = 'desert', ground = 'sand' }, ['" << first
	    << "'] = { biome = 'meadow', ground = 'grass' } }\n";
	WriteMod("terrain", {{"data.lua", "sdk.define.ground_words('" + second +
	                                      "', { biome = 'savanna', ground = 'soil' })\n"
	                                      "sdk.define.ground_words('Land1_Sand_1', { biome = 'beach' })\n"}});
	EXPECT_EQ(Start(), 2);
	std::vector<std::string> words;
	EXPECT_EQ(ModLoader_EachGroundWords(
	              _scripts,
	              [](const char* modId, const char* texture, const char* biome, const char* ground, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(modId) + "|" + std::string(texture).substr(0, 12) + "|" + biome + "|" + ground);
	              },
	              &words),
	          4);
	EXPECT_EQ(words, (std::vector<std::string> {"serapeum_library|aaaaaaaaaaaa|meadow|grass",
	                                            "serapeum_library|bbbbbbbbbbbb|desert|sand",
	                                            "terrain|bbbbbbbbbbbb|savanna|soil", "terrain|Land1_Sand_1|beach|"}));
}

// Every example mod's texts (text/*.txt) are UTF-8, as the game reads them: a file saved in another code page would
// show its accented letters wrongly in the Mods tab
TEST_F(ExampleModsTest, EveryExampleModsTextsAreUtf8)
{
	// whether the bytes are well-formed UTF-8 (no overlong forms, no surrogates, nothing past U+10FFFF)
	const auto wellFormed = [](std::string_view bytes) {
		size_t i = 0;
		while (i < bytes.size())
		{
			const auto lead = static_cast<unsigned char>(bytes[i]);
			size_t more = 0;
			uint32_t least = 0;
			uint32_t code = 0;
			if (lead < 0x80U)
			{
				++i;
				continue;
			}
			if ((lead & 0xE0U) == 0xC0U)
			{
				more = 1;
				least = 0x80U;
				code = lead & 0x1FU;
			}
			else if ((lead & 0xF0U) == 0xE0U)
			{
				more = 2;
				least = 0x800U;
				code = lead & 0x0FU;
			}
			else if ((lead & 0xF8U) == 0xF0U)
			{
				more = 3;
				least = 0x10000U;
				code = lead & 0x07U;
			}
			else
			{
				return false;
			}
			if (i + more >= bytes.size())
			{
				return false;
			}
			for (size_t k = 1; k <= more; ++k)
			{
				const auto next = static_cast<unsigned char>(bytes[i + k]);
				if ((next & 0xC0U) != 0x80U)
				{
					return false;
				}
				code = (code << 6U) | (next & 0x3FU);
			}
			if (code < least || code > 0x10FFFFU || (code >= 0xD800U && code <= 0xDFFFU))
			{
				return false;
			}
			i += more + 1;
		}
		return true;
	};
	EXPECT_TRUE(wellFormed("plain, ma\xC3\xB1"
	                       "ana, \xE2\x80\x93"));
	EXPECT_FALSE(wellFormed("espa\xF1ol"));
	EXPECT_FALSE(wellFormed("\xC3"));
	EXPECT_FALSE(wellFormed("\xC0\xAF"));
	size_t files = 0;
	for (const auto& mod : std::filesystem::directory_iterator(OPENBLACK_EXAMPLE_MODS_DIR))
	{
		const auto texts = mod.path() / "text";
		if (!std::filesystem::is_directory(texts))
		{
			continue;
		}
		for (const auto& file : std::filesystem::directory_iterator(texts))
		{
			if (file.path().extension() != ".txt")
			{
				continue;
			}
			std::ifstream in(file.path(), std::ios::binary);
			const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			EXPECT_TRUE(wellFormed(bytes)) << file.path().string();
			++files;
		}
	}
	EXPECT_GT(files, 0U);
}

// The content mods' settings each have a text in English and in Spanish, by the key the Mods tab reads
// (setting.<id>; a list's field by setting.<list>.<field>), so none shows its English label in Spanish
TEST_F(ExampleModsTest, TheContentModsSettingsHaveTheirTextsInEnglishAndSpanish)
{
	const std::vector<std::string> mods = {"grass", "plants", "critters", "animals"};
	UseExample("serapeum_library");
	for (const auto& mod : mods)
	{
		UseExample(mod);
	}
	EXPECT_EQ(Start(), static_cast<int>(mods.size()) + 1);
	struct Seen
	{
		std::string mod;
		std::string key;
	};
	std::vector<Seen> seen;
	ModLoader_EachSetting(
	    _scripts,
	    [](const char* modId, const char* name, const char* /*label*/, int /*kind*/, int64_t /*least*/, int64_t /*most*/,
	       int64_t /*step*/, const char* /*choices*/, int64_t /*defaultValue*/, int64_t /*value*/, int /*play*/, int hidden,
	       void* context) {
		    if (hidden != 0)
		    {
			    return;
		    }
		    std::string key = name;
		    if (const auto first = key.find('.'), second = key.rfind('.'); first != std::string::npos && second != first)
		    {
			    key = key.substr(0, first) + key.substr(second);
		    }
		    static_cast<std::vector<Seen>*>(context)->push_back({.mod = modId, .key = "setting." + key});
	    },
	    &seen);
	// each mod's keys, from its text files
	const auto keysOf = [](const std::filesystem::path& file) {
		std::set<std::string> keys;
		std::ifstream in(file, std::ios::binary);
		for (std::string line; std::getline(in, line);)
		{
			if (const auto equals = line.find(" = "); equals != std::string::npos && !line.starts_with("#"))
			{
				keys.insert(line.substr(0, equals));
			}
		}
		return keys;
	};
	size_t checked = 0;
	for (const auto& mod : mods)
	{
		for (const char* language : {"en", "es"})
		{
			const auto keys =
			    keysOf(std::filesystem::path(OPENBLACK_EXAMPLE_MODS_DIR) / mod / "text" / (std::string(language) + ".txt"));
			for (const auto& one : seen)
			{
				if (one.mod == mod)
				{
					EXPECT_TRUE(keys.contains(one.key)) << mod << " " << language << ": " << one.key;
					++checked;
				}
			}
		}
	}
	EXPECT_GT(checked, 0U);
}
