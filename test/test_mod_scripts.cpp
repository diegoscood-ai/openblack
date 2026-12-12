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
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "ModLoader.h"
#include "ModSdkScripts.h"
#include "TestTempFolder.h"

// The mods' scripts through the mod loader library's C functions, with real Lua and a fake game behind the host table:
// a mods folder of its own per test, with mods written into it
namespace
{
/// What the fake game was asked through the host functions
struct FakeGame
{
	std::vector<std::string> lines;
	std::vector<uint32_t> gameDraws;
	std::vector<std::string> replacements;
	std::vector<uint32_t> towns;
	/// The mod components the scripts set, by thing and component; the thing 99 is gone
	std::map<std::pair<uint32_t, uint32_t>, std::vector<int64_t>> components;

	static void Log(void* context, const char* modId, const char* line)
	{
		static_cast<FakeGame*>(context)->lines.push_back(std::string(modId) + ": " + line);
	}
	static uint32_t GameRandom(void* context, uint32_t n)
	{
		static_cast<FakeGame*>(context)->gameDraws.push_back(n);
		return n > 0 ? n - 1 : 0;
	}
	static uint32_t LocalRandom(void* /*context*/, uint32_t /*n*/) { return 0; }
	static int ReplaceMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int inPlay)
	{
		if (std::string_view(baseMesh) == "NoSuchMesh")
		{
			return 1;
		}
		static_cast<FakeGame*>(context)->replacements.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh + "|" +
		                                                        std::to_string(inPlay));
		return 0;
	}

	static void Towns(void* context, void (*each)(uint32_t thing, void* eachContext), void* eachContext)
	{
		for (const auto town : static_cast<FakeGame*>(context)->towns)
		{
			each(town, eachContext);
		}
	}
	static int GetField(void* context, uint32_t thing, uint32_t component, uint32_t field, int64_t* value)
	{
		const auto& components = static_cast<FakeGame*>(context)->components;
		const auto found = components.find({thing, component});
		if (found == components.end() || field >= found->second.size())
		{
			return 0;
		}
		*value = found->second[field];
		return 1;
	}
	static int SetField(void* context, uint32_t thing, uint32_t component, uint32_t fields, uint32_t field, int64_t value)
	{
		if (thing == 99)
		{
			return 1;
		}
		auto& values = static_cast<FakeGame*>(context)->components[{thing, component}];
		values.resize(fields, 0);
		values.at(field) = value;
		return 0;
	}
	static int RemoveComponent(void* context, uint32_t thing, uint32_t component)
	{
		static_cast<FakeGame*>(context)->components.erase({thing, component});
		return thing == 99 ? 1 : 0;
	}

	[[nodiscard]] ModSdkHost Host()
	{
		return ModSdkHost {.context = this,
		                   .log = &Log,
		                   .gameRandom = &GameRandom,
		                   .localRandom = &LocalRandom,
		                   .replaceMesh = &ReplaceMesh,
		                   .towns = &Towns,
		                   .getField = &GetField,
		                   .setField = &SetField,
		                   .removeComponent = &RemoveComponent,
		                   .makeVariant = &MakeVariant,
		                   .setSlot = &SetSlot,
		                   .setMaterial = &SetMaterial,
		                   .makeFlock = &MakeFlock,
		                   .joinFlock = &JoinFlock,
		                   .landNumber = &LandNumber,
		                   .kindOf = &KindOf,
		                   .flockOf = &FlockOf,
		                   .placeOf = &PlaceOf,
		                   .groundAt = &GroundAt,
		                   .storesOf = &StoresOf,
		                   .changeStores = &ChangeStores,
		                   .moveStores = &MoveStores,
		                   .sendThing = &SendThing,
		                   .releaseThing = &ReleaseThing,
		                   .jobOf = &JobOf,
		                   .setJob = &SetJob,
		                   .lookMesh = &LookMesh,
		                   .setOwner = &SetOwner,
		                   .ownerOf = &OwnerOf,
		                   .eachOwned = &EachOwned,
		                   .flockMembers = &FlockMembers};
	}

	/// Makes a thing of the variant `test:boar` only, its handle 40 plus how many were made
	static int MakeVariant(void* context, const char* variant, int64_t x, int64_t z, uint32_t* thing)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (std::string_view(variant) != "test:boar")
		{
			return std::string_view(variant) == "test:oak" ? k_ModSdkNotMadeYet : k_ModSdkNoVariant;
		}
		game.made.push_back(std::to_string(x) + "," + std::to_string(z));
		*thing = 40 + static_cast<uint32_t>(game.made.size());
		return k_ModSdkMade;
	}
	std::vector<std::string> made;

	/// A thing 7 of a cart only, its slot Place_1 and its object Roof_Fabric
	static int SetSlot(void* context, uint32_t thing, const char* slot, const char* choice)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (thing != 7)
		{
			return k_ModSdkNoModModel;
		}
		if (std::string_view(slot) != "Place_1")
		{
			return k_ModSdkNoSuchPart;
		}
		game.chosen.push_back(std::string("slot ") + slot + "=" + choice);
		return k_ModSdkChosen;
	}
	static int SetMaterial(void* context, uint32_t thing, const char* object, const char* material)
	{
		auto& game = *static_cast<FakeGame*>(context);
		if (thing != 7 || std::string_view(object) != "Roof_Fabric")
		{
			return k_ModSdkNoSuchPart;
		}
		if (std::string_view(material) != "Roof_Celtic")
		{
			return k_ModSdkNoSuchChoice;
		}
		game.chosen.push_back(std::string("material ") + object + "=" + material);
		return k_ModSdkChosen;
	}
	std::vector<std::string> chosen;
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
	/// Grass with a coast line and the coastal ambient type west of x 0, off the land east of x 100 000
	static int GroundAt(void* /*context*/, int64_t x, int64_t /*z*/, uint32_t* material, uint32_t* flags)
	{
		if (x > 100000)
		{
			return 0;
		}
		*material = 18;
		*flags = x < 0 ? (k_ModSdkGroundCoast | (3u << k_ModSdkAmbientShift)) : 0;
		return 1;
	}
	/// Two towns with storage pits: 7, and 8 whose pit takes at most 30 of each resource
	std::map<uint32_t, std::array<int64_t, 2>> stores {{7, {100, 50}}, {8, {0, 0}}};
	static int StoresOf(void* context, uint32_t town, uint32_t* food, uint32_t* wood)
	{
		const auto& stores = static_cast<FakeGame*>(context)->stores;
		const auto found = stores.find(town);
		if (found == stores.end())
		{
			return 0;
		}
		*food = static_cast<uint32_t>(found->second[k_ModSdkFood]);
		*wood = static_cast<uint32_t>(found->second[k_ModSdkWood]);
		return 1;
	}
	/// The things sent: 60 a villager, 61 in the hand, 62 a tree, 99 gone; by mod and thing, where to
	std::vector<std::string> sent;
	static int SendThing(void* context, const char* modId, uint32_t thing, int64_t x, int64_t z)
	{
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (thing == 62)
		{
			return k_ModSdkNotLiving;
		}
		if (thing == 61)
		{
			return k_ModSdkCannotWalk;
		}
		static_cast<FakeGame*>(context)->sent.push_back(std::string(modId) + "|" + std::to_string(thing) + "|" +
		                                                std::to_string(x) + "|" + std::to_string(z));
		return k_ModSdkSent;
	}
	static int ReleaseThing(void* context, const char* modId, uint32_t thing)
	{
		const auto& sent = static_cast<FakeGame*>(context)->sent;
		const auto prefix = std::string(modId) + "|" + std::to_string(thing) + "|";
		return std::ranges::any_of(sent, [&prefix](const std::string& line) { return line.starts_with(prefix); })
		           ? k_ModSdkSent
		           : k_ModSdkNotSent;
	}
	/// The villagers' jobs: 80 a farmer, 81 a villager of no job; 62 a tree, 99 gone
	std::map<uint32_t, uint32_t> jobs {{80, 1}, {81, 0}};
	static int JobOf(void* context, uint32_t thing, uint32_t* job)
	{
		const auto& jobs = static_cast<FakeGame*>(context)->jobs;
		const auto found = jobs.find(thing);
		if (found == jobs.end())
		{
			return 0;
		}
		*job = found->second;
		return 1;
	}
	static int SetJob(void* context, uint32_t thing, uint32_t job)
	{
		auto& jobs = static_cast<FakeGame*>(context)->jobs;
		if (thing == 99)
		{
			return k_ModSdkThingGone;
		}
		if (!jobs.contains(thing))
		{
			return k_ModSdkNotLiving;
		}
		jobs[thing] = job;
		return k_ModSdkSent;
	}
	/// The buildings' looks asked for, as mod|base|mesh|share
	std::vector<std::string> looks;
	static int LookMesh(void* context, const char* modId, const char* baseMesh, const char* modMesh, int share)
	{
		if (std::string_view(baseMesh) == "NoSuchMesh")
		{
			return 1;
		}
		static_cast<FakeGame*>(context)->looks.push_back(std::string(modId) + "|" + baseMesh + "|" + modMesh + "|" +
		                                                 std::to_string(share));
		return 0;
	}
	/// The owners the mods set, by thing; 99 gone. Flock 900 has the members 100 and 101
	std::map<uint32_t, uint32_t> owners;
	static int SetOwner(void* context, const char* /*modId*/, uint32_t thing, uint32_t owner)
	{
		auto& owners = static_cast<FakeGame*>(context)->owners;
		if (thing == 99 || owner == 99)
		{
			return k_ModSdkThingGone;
		}
		if (owner == k_ModSdkNoThing)
		{
			owners.erase(thing);
		}
		else
		{
			owners[thing] = owner;
		}
		return k_ModSdkSent;
	}
	static int OwnerOf(void* context, uint32_t thing, uint32_t* owner)
	{
		const auto& owners = static_cast<FakeGame*>(context)->owners;
		const auto found = owners.find(thing);
		if (found == owners.end())
		{
			return 0;
		}
		*owner = found->second;
		return 1;
	}
	static void EachOwned(void* context, uint32_t owner, void (*each)(uint32_t thing, void* eachContext), void* eachContext)
	{
		for (const auto& [thing, of] : static_cast<FakeGame*>(context)->owners)
		{
			if (of == owner)
			{
				each(thing, eachContext);
			}
		}
	}
	static int FlockMembers(void* /*context*/, uint32_t flock, void (*each)(uint32_t thing, void* eachContext),
	                        void* eachContext)
	{
		if (flock != 900)
		{
			return 0;
		}
		each(100, eachContext);
		each(101, eachContext);
		return 1;
	}
	static int64_t Room(uint32_t town, int64_t held) { return town == 8 ? 30 - held : 1000000; }
	static int ChangeStores(void* context, uint32_t town, int resource, int64_t amount, int64_t* changed)
	{
		auto& stores = static_cast<FakeGame*>(context)->stores;
		const auto found = stores.find(town);
		if (found == stores.end())
		{
			return 0;
		}
		auto& held = found->second.at(static_cast<size_t>(resource));
		*changed = amount > 0 ? std::min(amount, Room(town, held)) : -std::min(-amount, held);
		held += *changed;
		return 1;
	}
	static int MoveStores(void* context, uint32_t from, uint32_t to, int resource, uint32_t amount, uint32_t* moved)
	{
		auto& stores = static_cast<FakeGame*>(context)->stores;
		if (from == to || !stores.contains(from) || !stores.contains(to))
		{
			return 0;
		}
		auto& source = stores.at(from).at(static_cast<size_t>(resource));
		auto& target = stores.at(to).at(static_cast<size_t>(resource));
		const auto given = std::min({static_cast<int64_t>(amount), source, Room(to, target)});
		source -= given;
		target += given;
		*moved = static_cast<uint32_t>(given);
		return 1;
	}
	std::vector<std::string> flocks;
	std::vector<std::string> joined;
	uint32_t next {50};

	/// Whether a line was logged that holds the text
	[[nodiscard]] bool Logged(std::string_view text) const
	{
		return std::ranges::any_of(lines, [text](const std::string& line) { return line.find(text) != std::string::npos; });
	}
};

class ModScriptsTest: public ::testing::Test
{
protected:
	void SetUp() override
	{
		const auto* test = ::testing::UnitTest::GetInstance()->current_test_info();
		_folder = openblack::test::UniqueTempPath(std::string("openblack_mod_scripts_") + test->name());
		std::filesystem::remove_all(_folder);
		std::filesystem::create_directories(_folder);
		Write("version.txt", std::to_string(k_ModLoaderVersion));
		_host = _game.Host();
	}
	void TearDown() override
	{
		ModLoader_StopScripts(_scripts);
		std::filesystem::remove_all(_folder);
	}

	void Write(const std::filesystem::path& file, std::string_view text) const
	{
		std::filesystem::create_directories((_folder / file).parent_path());
		std::ofstream out(_folder / file, std::ios::binary);
		out << text;
	}

	/// A switched-on format 2 mod of that id with its main.lua
	/// A switched-on mod of that id with its mod.lua, its control.lua and, when given, its data.lua
	void WriteMod(const std::string& id, std::string_view control, int api = k_ModSdkApiLevel, std::string_view data = {})
	{
		Write(id + "/mod.lua", "return { id = '" + id + "', name = '" + id + "', api = " + std::to_string(api) + " }\n");
		Write(id + "/control.lua", control);
		if (!data.empty())
		{
			Write(id + "/data.lua", data);
		}
		_enabled += id + "\n";
		Write("enabled.txt", _enabled);
	}

	int Start()
	{
		_scripts = ModLoader_StartScripts(_folder.string().c_str(), &_host);
		return ModLoader_ScriptModCount(_scripts);
	}

	std::filesystem::path _folder;
	std::string _enabled;
	FakeGame _game;
	ModSdkHost _host {};
	ModLoaderScripts* _scripts {nullptr};
};
} // namespace

TEST_F(ModScriptsTest, AModsMainRunsOnceAndItsTurnHookEachTurn)
{
	WriteMod("counter", "local turns = 0\n"
	                    "print('loaded', sdk.id, sdk.api)\n"
	                    "sdk.on.turn(function(turn) turns = turns + 1; print('turn', turn, turns, sdk.turn()) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("counter: loaded\tcounter\t1"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 7), 1);
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 8), 1);
	EXPECT_TRUE(_game.Logged("counter: turn\t7\t1\t7"));
	EXPECT_TRUE(_game.Logged("counter: turn\t8\t2\t8"));
}

TEST_F(ModScriptsTest, NoScriptsRunWithoutAReadFolderOrASwitchedOnModWithScripts)
{
	Write("off/mod.lua", "return { id = 'off', name = 'Off', api = 1 }\n");
	Write("off/control.lua", "print('should not run')\n");
	Write("flat/mod.txt", "format: 1\nname: Flat\n");
	Write("enabled.txt", "flat\n");
	EXPECT_EQ(Start(), 0);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 0);
	std::filesystem::remove(_folder / "version.txt");
	EXPECT_EQ(ModLoader_StartScripts(_folder.string().c_str(), &_host), nullptr);
	EXPECT_EQ(ModLoader_StartScripts(_folder.string().c_str(), nullptr), nullptr);
}

TEST_F(ModScriptsTest, AModOfAnotherApiLevelIsRefused)
{
	WriteMod("later", "print('should not run')\n", k_ModSdkApiLevel + 1);
	EXPECT_EQ(Start(), 0);
	EXPECT_TRUE(_game.Logged("later: refused: its scripts are written for the SDK's API level 2"));
	EXPECT_FALSE(_game.Logged("should not run"));
}

TEST_F(ModScriptsTest, TheSandboxLeavesOutFilesTheClockTheSystemAndTheMachinesMathematics)
{
	WriteMod("sandbox",
	         "for _, name in ipairs({'io', 'os', 'debug', 'package', 'load', 'loadfile', 'dofile', 'collectgarbage'}) do\n"
	         "  print(name, _G[name] == nil)\n"
	         "end\n"
	         "print('dump', string.dump == nil)\n"
	         "for _, name in ipairs({'random', 'randomseed', 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'exp', 'log'}) do\n"
	         "  print('math.' .. name, math[name] == nil)\n"
	         "end\n"
	         "print('kept', math.sqrt(16), math.floor(2.5), math.fmod(7, 3), 7 % 3, 7 // 2)\n");
	EXPECT_EQ(Start(), 1);
	for (const auto* name :
	     {"io", "os", "debug", "package", "load", "loadfile", "dofile", "collectgarbage", "dump", "math.random",
	      "math.randomseed", "math.sin", "math.cos", "math.tan", "math.asin", "math.acos", "math.atan", "math.exp", "math.log"})
	{
		EXPECT_TRUE(_game.Logged(std::string("sandbox: ") + name + "\ttrue")) << name;
	}
	EXPECT_TRUE(_game.Logged("sandbox: kept\t4.0\t2\t1\t1\t3"));
}

TEST_F(ModScriptsTest, PairsAndNextWalkATableInItsKeysOrder)
{
	WriteMod("order", "local t = {zeta = 1, alpha = 2, [10] = 3, [2] = 4, [1.5] = 5, beta = 6}\n"
	                  "local keys = {}\n"
	                  "for key in pairs(t) do keys[#keys + 1] = tostring(key) end\n"
	                  "print(table.concat(keys, ','))\n"
	                  "local walked, key = {}, next(t)\n"
	                  "while key ~= nil do walked[#walked + 1] = tostring(key); key = next(t, key) end\n"
	                  "print(table.concat(walked, ','))\n"
	                  "print(pcall(pairs, {[{}] = 1}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("order: 1.5,2,10,alpha,beta,zeta"));
	EXPECT_EQ(
	    std::ranges::count_if(_game.lines, [](const std::string& line) { return line == "order: 1.5,2,10,alpha,beta,zeta"; }),
	    2);
	EXPECT_TRUE(_game.Logged("order: false\t"));
	EXPECT_TRUE(_game.Logged("key of type table"));
}

TEST_F(ModScriptsTest, NoAddressShowsAndNoFinalizerOrWeakTableIsMade)
{
	WriteMod("addresses", "print(tostring({}), tostring(print), {})\n"
	                      "print(tostring(setmetatable({}, {__name = 'Named'})))\n"
	                      "print(pcall(string.format, '%p', {}))\n"
	                      "print(string.format('%d %s', 3, 'x'))\n"
	                      "print(pcall(setmetatable, {}, {__gc = function() end}))\n"
	                      "print(pcall(setmetatable, {}, {__mode = 'k'}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("addresses: table\tfunction\ttable"));
	EXPECT_TRUE(_game.Logged("addresses: Named"));
	EXPECT_TRUE(_game.Logged("would show an address"));
	EXPECT_TRUE(_game.Logged("addresses: 3 x"));
	EXPECT_TRUE(_game.Logged("__gc is left out of the sandbox"));
	EXPECT_TRUE(_game.Logged("__mode is left out of the sandbox"));
}

TEST_F(ModScriptsTest, AScriptUsingThePowerOperatorIsRefusedWithItsLine)
{
	WriteMod("power", "local a = 2\nlocal b = a ^ 2\nprint('should not run')\n");
	EXPECT_EQ(Start(), 0);
	EXPECT_TRUE(_game.Logged("power: refused: control.lua:2 uses the ^ operator"));
	EXPECT_FALSE(_game.Logged("should not run"));
}

TEST_F(ModScriptsTest, AModRequiresOnlyItsOwnModulesWhileItLoads)
{
	WriteMod("modules", "local util = require('econ.util')\n"
	                    "print('util', util.twice(21), require('econ.util') == util)\n"
	                    "print(pcall(require, '../outside'))\n"
	                    "print(pcall(require, 'missing'))\n"
	                    "sdk.on.turn(function() print(pcall(require, 'late')) end)\n");
	Write("modules/scripts/econ/util.lua", "return { twice = function(n) return n * 2 end }\n");
	Write("modules/scripts/late.lua", "return 1\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("modules: util\t42\ttrue"));
	EXPECT_TRUE(_game.Logged("is not a module's name"));
	EXPECT_TRUE(_game.Logged("modules:scripts/missing.lua cannot be read"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("a module is first required in the data or the control stage (late)"));
}

TEST_F(ModScriptsTest, TheGamesRandomNumbersAreDrawnOnlyInTheTurn)
{
	WriteMod("dice", "print(pcall(sdk.random.game, 6))\n"
	                 "print('local', sdk.random.local_stream(6))\n"
	                 "sdk.on.turn(function() print('drawn', sdk.random.game(6), sdk.random.game(0)) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("drawn only in the turn"));
	EXPECT_TRUE(_game.Logged("dice: local\t0"));
	EXPECT_TRUE(_game.gameDraws.empty());
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("dice: drawn\t5\t0"));
	EXPECT_EQ(_game.gameDraws, (std::vector<uint32_t> {6, 0}));
}

TEST_F(ModScriptsTest, AHookThatRunsOutOfInstructionsIsStoppedAndTheOthersGoOn)
{
	WriteMod("busy", "sdk.on.turn(function() while true do end end)\n"
	                 "sdk.on.turn(function(turn) print('still', turn) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 2);
	EXPECT_TRUE(_game.Logged("the instruction budget of one call is spent"));
	EXPECT_TRUE(_game.Logged("busy: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("busy: still\t1"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 2), 1);
	EXPECT_TRUE(_game.Logged("busy: still\t2"));
}

TEST_F(ModScriptsTest, AModPastItsMemoryCapIsRefusedAndAHookPastItFails)
{
	// string.rep's own cap is below the memory cap: the memory runs out over a hundred strings of a million bytes
	WriteMod("greedy", "local s = string.rep('x', 1000000) local t = {} for i = 1, 100 do t[i] = s .. i end\n");
	WriteMod("later_greedy", "sdk.on.turn(function()\n"
	                         "  local s = string.rep('x', 1000000) local t = {} for i = 1, 100 do t[i] = s .. i end\n"
	                         "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("greedy: error: not enough memory"));
	EXPECT_TRUE(_game.Logged("greedy: refused"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("later_greedy: error: not enough memory"));
	EXPECT_TRUE(_game.Logged("later_greedy: its turn hook 1 is stopped"));
}

TEST_F(ModScriptsTest, AModsErrorInMainRefusesItAndTheOtherModsLoad)
{
	WriteMod("broken", "error('on purpose')\n");
	WriteMod("fine", "print('fine')\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("broken: error: broken:control.lua:1: on purpose"));
	EXPECT_TRUE(_game.Logged("fine: fine"));
}

TEST_F(ModScriptsTest, AMeshIsReplacedByItsBaseIdInTheDataStage)
{
	WriteMod("looks",
	         "print(pcall(sdk.define.replace_mesh, 'TreeOak', 'meshes/late'))\n"
	         "sdk.on.turn(function() print(pcall(sdk.define.replace_mesh, 'TreeOak', 'meshes/oak')) end)\n",
	         k_ModSdkApiLevel,
	         "sdk.define.replace_mesh('BuildingCeltic1', 'meshes/BuildingCeltic1')\n"
	         "sdk.define.replace_mesh('base:TreeOak', 'meshes/oak', true)\n"
	         "print(pcall(sdk.define.replace_mesh, 'NoSuchMesh', 'meshes/x'))\n"
	         "print(pcall(sdk.define.replace_mesh, 'TreeOak', 'textures/oak'))\n"
	         "print(pcall(sdk.on.turn, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.replacements, (std::vector<std::string> {"looks|BuildingCeltic1|looks:meshes/BuildingCeltic1|0",
	                                                         "looks|TreeOak|looks:meshes/oak|1"}));
	EXPECT_TRUE(_game.Logged("the original has no mesh named NoSuchMesh"));
	EXPECT_TRUE(_game.Logged("is not one of the mod's meshes"));
	EXPECT_TRUE(_game.Logged("hooks are registered only in the control stage (control.lua)"));
	EXPECT_TRUE(_game.Logged("definitions are made only in the data stage (data.lua)"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.replacements.size(), 2u);
}

TEST_F(ModScriptsTest, AModKeepsComponentsOfWholeNumbersOnThingsInTheTurn)
{
	_game.towns = {11, 12};
	WriteMod("houses",
	         "print(pcall(sdk.state.get, 11, 'house', 'level'))\n"
	         "sdk.on.turn(function(turn)\n"
	         "  for _, town in ipairs(sdk.world.towns()) do sdk.state.set(town, 'house', 'meals', turn) end\n"
	         "  sdk.state.set(12, 'house', 'level', true)\n"
	         "  print('read', sdk.state.get(11, 'house', 'meals'), sdk.state.get(11, 'house', 'level'),\n"
	         "        sdk.state.get(12, 'house', 'level'), sdk.state.get(13, 'house', 'level'))\n"
	         "  print('gone', sdk.state.set(99, 'house', 'level', 1), sdk.state.remove(12, 'house'),\n"
	         "        sdk.state.get(12, 'house', 'meals'))\n"
	         "  print(pcall(sdk.state.get, 11, 'barn', 'level'))\n"
	         "  print(pcall(sdk.state.get, 11, 'house', 'roof'))\n"
	         "end)\n",
	         k_ModSdkApiLevel,
	         "sdk.define.component('house', {'level', 'meals'})\n"
	         "print(pcall(sdk.define.component, 'house', {'again'}))\n"
	         "print(pcall(sdk.define.component, 'Bad', {'x'}))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("house is declared twice"));
	EXPECT_TRUE(_game.Logged("\"Bad\" is not a name"));
	EXPECT_TRUE(_game.Logged("things are read and changed only in the turn"));
	std::vector<std::string> declared;
	EXPECT_EQ(ModLoader_EachComponent(
	              _scripts,
	              [](uint32_t index, const char* id, const char* fields, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::to_string(index) + "|" + id + "|" +
		                                                                         fields);
	              },
	              &declared),
	          1);
	EXPECT_EQ(declared, (std::vector<std::string> {"0|houses:house|level meals"}));
	ModLoader_RunTurn(_scripts, 5);
	EXPECT_TRUE(_game.Logged("houses: read\t5\t0\t1\tnil"));
	EXPECT_TRUE(_game.Logged("houses: gone\tfalse\ttrue\tnil"));
	EXPECT_TRUE(_game.Logged("the mod declared no component barn"));
	EXPECT_TRUE(_game.Logged("house has no field roof"));
	EXPECT_EQ(_game.components.at({11, 0}), (std::vector<int64_t> {0, 5}));
	EXPECT_FALSE(_game.components.contains({12, 0}));
}

TEST_F(ModScriptsTest, AModsRecordIsSavedInKeyOrderAndPutBackOnALoad)
{
	WriteMod("clock", "sdk.state.record.day = 3\n"
	                  "sdk.state.record.name = 'Eden'\n"
	                  "sdk.state.record.on = true\n"
	                  "sdk.state.record.half = 0.5\n"
	                  "sdk.state.record[7] = 'not a name'\n"
	                  "local record = sdk.state.record\n"
	                  "sdk.on.turn(function() print('record', record.day, record.name, record.on, record.half) end)\n");
	EXPECT_EQ(Start(), 1);
	std::vector<std::string> saved;
	const auto keep = [](const char* modId, const char* key, int kind, int64_t number, const char* text, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + key + "|" + std::to_string(kind) +
		                                                           "|" + std::to_string(number) + "|" + text);
	};
	EXPECT_EQ(ModLoader_SaveRecords(_scripts, keep, &saved), 3);
	EXPECT_EQ(saved, (std::vector<std::string> {"clock|day|0|3|", "clock|name|2|0|Eden", "clock|on|1|1|"}));
	EXPECT_TRUE(_game.Logged("its record's half is a number, not a whole number"));
	EXPECT_TRUE(_game.Logged("its record has a key that is not a name"));
	ModLoader_ClearRecords(_scripts);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "clock", "day", k_ModSdkInteger, 40, ""), 0);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "clock", "name", k_ModSdkText, 0, "Land 2"), 0);
	EXPECT_EQ(ModLoader_LoadRecord(_scripts, "nobody", "day", k_ModSdkInteger, 1, ""), 1);
	ModLoader_RunTurn(_scripts, 1);
	// the record the mod kept a reference to is the one put back
	EXPECT_TRUE(_game.Logged("clock: record\t40\tLand 2\tnil\tnil"));
	std::vector<std::string> mods;
	EXPECT_EQ(ModLoader_EachScriptMod(
	              _scripts,
	              [](const char* modId, const char* version, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(std::string(modId) + "|" + version);
	              },
	              &mods),
	          1);
	EXPECT_EQ(mods, (std::vector<std::string> {"clock|"}));
}

TEST_F(ModScriptsTest, AModLuaManifestIsATableWithNoGlobals)
{
	Write("good/mod.lua", "return { id = 'good', name = 'Good', version = '1.0.0', api = 1, requires = {'base_mod'},\n"
	                      "         changes_play = false, colour = 'blue' }\n");
	Write("named_wrong/mod.lua", "return { id = 'other', name = 'Other' }\n");
	Write("no_table/mod.lua", "return 3\n");
	Write("uses_globals/mod.lua", "return { id = os.time(), name = 'x' }\n");
	Write("bad_type/mod.lua", "return { id = 'bad_type', name = 'Bad', api = 'one' }\n");
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod->id) + "|" + mod->name + "|" + mod->version +
		                                                           "|" + std::to_string(mod->format) + "|" + mod->problems);
	};
	std::vector<std::string> mods;
	EXPECT_EQ(ModLoader_ListMods(_folder.string().c_str(), keep, &mods), 1);
	EXPECT_EQ(mods, (std::vector<std::string> {"good|Good|1.0.0|2|mod.lua: unknown key colour, ignored\n"}));
}

TEST_F(ModScriptsTest, EveryModsDataStageRunsBeforeAnyControlStage)
{
	WriteMod("alpha", "print('alpha control')\n", k_ModSdkApiLevel, "print('alpha data')\n");
	WriteMod("beta", "print('beta control')\n", k_ModSdkApiLevel, "print('beta data')\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_EQ(_game.lines, (std::vector<std::string> {"alpha: alpha data", "beta: beta data", "alpha: alpha control",
	                                                  "beta: beta control"}));
}

TEST_F(ModScriptsTest, AnNthTurnHookRunsOnTheTurnsItsNumberDivides)
{
	WriteMod("clock", "sdk.on.nth_turn(3, function(turn) print('every third', turn) end)\n"
	                  "print(pcall(sdk.on.nth_turn, 0, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("a whole number of turns from 1 is needed"));
	for (uint32_t turn = 1; turn <= 7; ++turn)
	{
		ModLoader_RunTurn(_scripts, turn);
	}
	EXPECT_TRUE(_game.Logged("clock: every third\t3"));
	EXPECT_TRUE(_game.Logged("clock: every third\t6"));
	EXPECT_FALSE(_game.Logged("clock: every third\t4"));
}

TEST_F(ModScriptsTest, APcallCannotCatchTheBudgetsErrorToRunOn)
{
	WriteMod("stubborn", "sdk.on.turn(function() while true do pcall(function() end) end end)\n"
	                     "sdk.on.turn(function() local co = coroutine.create(function() while true do end end)\n"
	                     "  while true do coroutine.resume(co) end end)\n"
	                     "sdk.on.turn(function(turn) print('still', turn) end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 3);
	EXPECT_TRUE(_game.Logged("stubborn: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("stubborn: its turn hook 2 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("stubborn: still\t1"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 2), 1);
	EXPECT_TRUE(_game.Logged("stubborn: still\t2"));
}

TEST_F(ModScriptsTest, StringFormatShowsNoAddressForATable)
{
	WriteMod("format", "print(string.format('%s|%s|%s', {}, print, coroutine.create(print)))\n"
	                   "print(string.format('%s', setmetatable({}, {__tostring = function() return 'mine' end})))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("format: table|function|thread"));
	EXPECT_TRUE(_game.Logged("format: mine"));
}

TEST_F(ModScriptsTest, TheLibrarysUncountedFunctionsHaveTheirLimits)
{
	WriteMod("big", "print(pcall(string.rep, 'x', 5 * 1024 * 1024))\n"
	                "print(#string.rep('ab', 10, ','))\n"
	                "local long = string.rep('a', 70000)\n"
	                "print(pcall(string.find, long, 'a'))\n"
	                "print(pcall(string.match, 'abc', string.rep('.', 200)))\n"
	                "print(string.gsub('hello', 'l', 'L'))\n"
	                "local many = {} for i = 1, 100001 do many[i] = i end\n"
	                "print(pcall(table.sort, many))\n"
	                "local few = {3, 1, 2} table.sort(few) print(table.concat(few, ','))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("string.rep: the result would be longer than"));
	EXPECT_TRUE(_game.Logged("big: 29"));
	EXPECT_TRUE(_game.Logged("string patterns take a text of at most 65536 bytes"));
	EXPECT_TRUE(_game.Logged("string patterns are at most 128 bytes long"));
	EXPECT_TRUE(_game.Logged("big: heLLo\t2"));
	EXPECT_TRUE(_game.Logged("table.sort sorts at most 100000 items"));
	EXPECT_TRUE(_game.Logged("big: 1,2,3"));
}

TEST_F(ModScriptsTest, AModDeclaresItsSettingsInTheDataStageAndReadsThem)
{
	WriteMod("grass",
	         "print('read', sdk.settings.get('distance'), sdk.settings.get('herds'), sdk.settings.get('density'))\n"
	         "print(pcall(setting('late'), { type = 'toggle', default = true }))\n"
	         "sdk.on.turn(function() print('now', sdk.settings.get('distance'), sdk.settings.get('density')) end)\n",
	         k_ModSdkApiLevel,
	         "setting 'distance' { type = 'slider', min = 50, max = 400, step = 10, default = 200, label = 'Distance' }\n"
	         "setting 'herds' { type = 'toggle', default = true, kind = 'play' }\n"
	         "setting 'density' { type = 'choice', values = { 'low', 'normal', 'high' }, default = 'normal', hidden = true }\n"
	         "print(pcall(setting('odd'), { type = 'slider', min = 0, max = 10, step = 3, default = 5 }))\n"
	         "print(pcall(setting('typo'), { type = 'toggle', defualt = true }))\n"
	         "print(pcall(setting, 'distance'))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("grass: read\t200\ttrue\tnormal"));
	EXPECT_TRUE(_game.Logged("setting odd: its default is not one of its values"));
	EXPECT_TRUE(_game.Logged("setting typo: unknown key defualt"));
	EXPECT_TRUE(_game.Logged("setting: distance is declared twice"));
	std::vector<std::string> settings;
	EXPECT_EQ(
	    ModLoader_EachSetting(
	        _scripts,
	        [](const char* modId, const char* name, const char* label, int kind, int64_t least, int64_t most, int64_t step,
	           const char* choices, int64_t defaultValue, int64_t value, int play, int hidden, void* context) {
		        static_cast<std::vector<std::string>*>(context)->push_back(
		            std::string(modId) + "|" + name + "|" + label + "|" + std::to_string(kind) + "|" + std::to_string(least) +
		            "|" + std::to_string(most) + "|" + std::to_string(step) + "|" + choices + "|" +
		            std::to_string(defaultValue) + "|" + std::to_string(value) + "|" + std::to_string(play) + "|" +
		            std::to_string(hidden));
	        },
	        &settings),
	    3);
	EXPECT_EQ(settings, (std::vector<std::string> {"grass|distance|Distance|1|50|400|10||200|200|0|0",
	                                               "grass|herds|herds|0|0|1|1||1|1|1|0",
	                                               "grass|density|density|2|0|2|1|low\nnormal\nhigh|1|1|0|1"}));
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "distance", 310), 0);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "distance", 315), 2);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "density", 2), 0);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "grass", "missing", 1), 1);
	EXPECT_EQ(ModLoader_SetSetting(_scripts, "nobody", "distance", 100), 1);
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("grass: now\t310\thigh"));
	EXPECT_TRUE(_game.Logged("settings are declared only in the data stage (data.lua)"));
}

TEST_F(ModScriptsTest, AModsDataStageEditsTheOriginalsRowsAndMakesVariantsWithDataCopy)
{
	WriteMod("herds",
	         "print(pcall(function() data.animal['base:Pig'].hunger = 3 end))\n"
	         "print('seen', data.animal['base:Pig'].max_flock_size)\n",
	         k_ModSdkApiLevel,
	         "data.animal['base:Pig'].max_flock_size = 6\n"
	         "data.tree['base:Oak_Tree'].max_size = 1400\n"
	         "data.abode['base:Celtic_Hut'].start_food = true\n"
	         "data.animal['herds:boar'] = data.copy('base:Pig', { max_flock_size = 4, hunger = 2 })\n"
	         "data.tree['herds:sapling'] = data.copy('base:Oak_Tree')\n"
	         "print(pcall(function() data.animal['boar'] = data.copy('base:Pig') end))\n"
	         "print(pcall(function() data.animal['herds:calf'] = { base = 'base:Cow' } end))\n"
	         "print(pcall(data.copy, 'Pig'))\n"
	         "print(pcall(data.copy, 'base:Pig', { flock = 1.5 }))\n"
	         "print(pcall(function() data.animal['base:Pig'].hunger = 'lots' end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("a new entry is named herds:<name>"));
	EXPECT_TRUE(_game.Logged("data.animal[\"herds:calf\"]: a new entry is made with data.copy"));
	EXPECT_TRUE(_game.Logged("data.copy: \"Pig\" is not a base id (base:<name>)"));
	EXPECT_TRUE(_game.Logged("data.copy: a value is a whole number or a boolean"));
	EXPECT_TRUE(_game.Logged("a value is a whole number or a boolean"));
	EXPECT_TRUE(_game.Logged("the data table is changed only in the data stage (data.lua)"));
	EXPECT_TRUE(_game.Logged("herds: seen\t6"));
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
	          7);
	EXPECT_EQ(data, (std::vector<std::string> {
	                    "herds|animal|base:Pig||max_flock_size|6", "herds|tree|base:Oak_Tree||max_size|1400",
	                    "herds|abode|base:Celtic_Hut||start_food|1", "herds|animal|herds:boar|base:Pig||0",
	                    "herds|animal|herds:boar|base:Pig|hunger|2", "herds|animal|herds:boar|base:Pig|max_flock_size|4",
	                    "herds|tree|herds:sapling|base:Oak_Tree||0"}));
}

TEST_F(ModScriptsTest, AThingOfAVariantIsMadeInTheTurnThroughTheGame)
{
	WriteMod("test", "print(pcall(sdk.world.make, 'test:boar', 1000, 2000))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('made', sdk.world.make('test:boar', 1500, -250))\n"
	                 "  print(sdk.world.make('test:oak', 0, 0))\n"
	                 "  print(sdk.world.make('test:calf', 0, 0))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.make: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.made, (std::vector<std::string> {"1500,-250"}));
	EXPECT_TRUE(_game.Logged("test: made\t41"));
	EXPECT_TRUE(_game.Logged("test:oak's things are not made for a mod yet (only animals)"));
	EXPECT_TRUE(_game.Logged("no mod made a variant test:calf"));
}

TEST_F(ModScriptsTest, ADataFieldTakesAShortText)
{
	WriteMod("look", "", k_ModSdkApiLevel,
	         "data.animal['look:boar'] = data.copy('base:Pig', { mesh = 'meshes/boar', name = 'Boar' })\n"
	         "print(pcall(data.copy, 'base:Pig', { name = string.rep('x', 129) }))\n"
	         "print(pcall(data.copy, 'base:Pig', { hunger = 'lots' }))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("or a text of up to 128 bytes"));
	// a field of a number takes no text
	EXPECT_TRUE(std::ranges::any_of(_game.lines, [](const std::string& line) {
		return line.ends_with("data.copy: a value is a whole number or a boolean (a fraction is in thousandths)");
	}));
	std::vector<std::string> data;
	ModLoader_EachData(
	    _scripts,
	    [](const char* /*modId*/, const char* /*table*/, const char* /*row*/, const char* /*base*/, const char* field,
	       int64_t /*value*/, const char* text, void* context) {
		    static_cast<std::vector<std::string>*>(context)->push_back(std::string(field) + "=" +
		                                                               (text != nullptr ? text : "-"));
	    },
	    &data);
	EXPECT_EQ(data, (std::vector<std::string> {"=-", "mesh=meshes/boar", "name=Boar"}));
}

TEST_F(ModScriptsTest, AModAnswersTheGamesEventsOfThingsMadeAndGoneAndOfADayBegun)
{
	WriteMod("watch",
	         "sdk.on.made('animal', function(thing, kind, why) print('made', thing, kind, why) end)\n"
	         "sdk.on.gone('tree', function(thing, kind) print('gone', thing, kind) end)\n"
	         "sdk.on.day(function(day) print('day', day, sdk.random.game(10)) end)\n"
	         "sdk.on.made('villager', function() error('no') end)\n"
	         "print(pcall(sdk.on.made, 'rock', function() end))\n",
	         k_ModSdkApiLevel, "print(pcall(sdk.on.day, function() end))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.on.day: hooks are registered only in the control stage (control.lua)"));
	EXPECT_TRUE(_game.Logged("sdk.on.made: rock is not a kind of thing"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "animal"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "tree"), 0);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventGone, "tree"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventDay, ""), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "animal", 17, 0, "land"), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventGone, "animal", 17, 0, "play"), 0);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventGone, "tree", 9, 0, "play"), 1);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventDay, "", 0, 3, "play"), 1);
	EXPECT_TRUE(_game.Logged("watch: made\t17\tanimal\tland"));
	EXPECT_TRUE(_game.Logged("watch: gone\t9\ttree"));
	// a day's handler runs in the turn: it draws from the game's stream
	EXPECT_TRUE(_game.Logged("watch: day\t3\t"));
	// a handler that fails is stopped, and no longer answers
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "villager", 4, 0, "play"), 1);
	EXPECT_TRUE(_game.Logged("watch: its made handler 4 is stopped for the rest of the game"));
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventMade, "villager", 5, 0, "play"), 0);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventMade, "villager"), 0);
}

TEST_F(ModScriptsTest, AThingsChoicesOfItsModularModelAreMadeInTheTurnThroughTheGame)
{
	WriteMod("cart", "print(pcall(sdk.model.set_slot, 7, 'Place_1', 'Chest_A_P1'))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('slot', sdk.model.set_slot(7, 'Place_1', 'Chest_A_P1'))\n"
	                 "  print('none', sdk.model.set_slot(7, 'Place_1'))\n"
	                 "  print(sdk.model.set_slot(8, 'Place_1', 'x'))\n"
	                 "  print(sdk.model.set_slot(7, 'Place_9', 'x'))\n"
	                 "  print('material', sdk.model.set_material(7, 'Roof_Fabric', 'Roof_Celtic'))\n"
	                 "  print(sdk.model.set_material(7, 'Roof_Fabric', 'Gold'))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.chosen,
	          (std::vector<std::string> {"slot Place_1=Chest_A_P1", "slot Place_1=", "material Roof_Fabric=Roof_Celtic"}));
	EXPECT_TRUE(_game.Logged("cart: slot\ttrue"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: the thing is not drawn with a mod's model"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_slot: its model has no slot Place_9"));
	EXPECT_TRUE(_game.Logged("sdk.model.set_material: Roof_Fabric does not take Gold"));
}

TEST_F(ModScriptsTest, AModMakesFlocksAndAnimalsJoinFlocksInTheTurnThroughTheGame)
{
	WriteMod("herds", "print(pcall(sdk.world.make_flock, 'herds:boar', 1, 2, 3))\n"
	                  "print('land', sdk.world.land())\n"
	                  "sdk.on.turn(function()\n"
	                  "  local made = sdk.world.make_flock('herds:boar', 1000, 2000, 3)\n"
	                  "  print('made', #made, made[1], made[3])\n"
	                  "  print(pcall(sdk.world.make_flock, 'herds:boar', 0, 0, 17))\n"
	                  "  print('kind', sdk.world.kind_of(100), sdk.world.kind_of(7))\n"
	                  "  print('flock', sdk.world.flock_of(101), sdk.world.flock_of(7))\n"
	                  "  print('place', sdk.world.place_of(100))\n"
	                  "  print('join', sdk.world.join_flock(made[1], 100))\n"
	                  "  print(sdk.world.join_flock(made[2], 7))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.make_flock: things are read and changed only in the turn"));
	EXPECT_TRUE(_game.Logged("herds: land\t1"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.flocks, (std::vector<std::string> {"herds:boar|1000|2000|3"}));
	EXPECT_TRUE(_game.Logged("herds: made\t3\t50\t52"));
	EXPECT_TRUE(_game.Logged("from 1 to 16 things"));
	EXPECT_TRUE(_game.Logged("herds: kind\tbase:Cow\tnil"));
	EXPECT_TRUE(_game.Logged("herds: flock\t901\tnil"));
	EXPECT_TRUE(_game.Logged("herds: place\t100000\t5000"));
	EXPECT_TRUE(_game.Logged("herds: join\ttrue"));
	EXPECT_TRUE(_game.Logged("sdk.world.join_flock: the other animal is in no flock"));
	EXPECT_EQ(_game.joined, (std::vector<std::string> {"50>100"}));
}

TEST_F(ModScriptsTest, AModReadsTheGroundAtAPointInTheTurn)
{
	WriteMod("ground", "print(pcall(sdk.world.ground, 0, 0))\n"
	                   "sdk.on.turn(function()\n"
	                   "  local name, cell = sdk.world.ground(-5000, 0)\n"
	                   "  print('ground', name, cell.water, cell.coast, cell.ambient)\n"
	                   "  print('off', sdk.world.ground(200000, 0))\n"
	                   "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("sdk.world.ground: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("ground: ground\tgrass\tfalse\ttrue\tcoastal"));
	EXPECT_TRUE(_game.Logged("ground: off\tnil"));
}

TEST_F(ModScriptsTest, AModDefinesPlantKindsInTheDataStage)
{
	WriteMod(
	    "flora",
	    "print(pcall(sdk.define.plant, 'late', { texture = 'textures/late', ground = { 'grass' }, density = 1, size = { "
	    "1, 2 } }))\n",
	    k_ModSdkApiLevel,
	    "sdk.define.plant('grass_1', { texture = 'textures/grass_1', ground = { 'grass', 'wet_grass' }, density = 40,\n"
	    "                              size = { 300, 900 } })\n"
	    "sdk.define.plant('fern', { mesh = 'meshes/Forest_Fern1', ground = { 'ferns' }, near = { 'water', 'coast' },\n"
	    "                           density = 3, size = { 400, 800 } })\n"
	    "print(pcall(sdk.define.plant, 'both', { texture = 'textures/a', mesh = 'meshes/b', ground = { 'grass' }, density "
	    "= 1, size = { 1, 2 } }))\n"
	    "print(pcall(sdk.define.plant, 'bare', { texture = 'textures/a', density = 1, size = { 1, 2 } }))\n"
	    "print(pcall(sdk.define.plant, 'thick', { texture = 'textures/a', ground = { 'grass' }, density = 500, size = { "
	    "1, 2 } }))\n"
	    "print(pcall(sdk.define.plant, 'upside', { texture = 'textures/a', ground = { 'grass' }, density = 1, size = { 9, "
	    "2 } }))\n"
	    "print(pcall(sdk.define.plant, 'typo', { texture = 'textures/a', grond = { 'grass' }, density = 1, size = { 1, 2 "
	    "} }))\n"
	    "print(pcall(sdk.define.plant, 'grass_1', { texture = 'textures/a', ground = { 'grass' }, density = 1, size = { "
	    "1, 2 } }))\n"
	    "sdk.define.plant('shell', { texture = 'textures/shell', ground = { 'sand' }, density = 2, size = { 100, 200 },\n"
	    "                            lay = 'ground' })\n"
	    "print(pcall(sdk.define.plant, 'sideways', { texture = 'textures/a', ground = { 'sand' }, density = 1, size = { 1, "
	    "2 }, lay = 'sideways' }))\n"
	    "print(pcall(sdk.define.plant, 'flatmesh', { mesh = 'meshes/a', ground = { 'sand' }, density = 1, size = { 1, 2 }, "
	    "lay = 'ground' }))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(
	    _game.Logged("sdk.define.plant(sideways): lay is \"upright\" or \"ground\", and only a sprite lies on the ground"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(flatmesh): lay is \"upright\" or \"ground\""));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(late): definitions are made only in the data stage (data.lua)"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(both): a plant has a texture (textures/<name>) or a mesh (meshes/<name>)"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(bare): a plant grows on some ground"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(thick): a density is a whole number of plants a cell, from 1 to 200"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(upside): a size is { from, to }"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(typo): unknown key grond"));
	EXPECT_TRUE(_game.Logged("sdk.define.plant(grass_1): a plant is named once"));
	std::vector<std::string> plants;
	EXPECT_EQ(ModLoader_EachPlant(
	              _scripts,
	              [](const char* modId, const char* name, const char* texture, const char* mesh, const char* grounds,
	                 const char* near, int64_t density, int64_t least, int64_t most, int flat, void* context) {
		              static_cast<std::vector<std::string>*>(context)->push_back(
		                  std::string(modId) + "|" + name + "|" + texture + "|" + mesh + "|" + grounds + "|" + near + "|" +
		                  std::to_string(density) + "|" + std::to_string(least) + "|" + std::to_string(most) + "|" +
		                  std::to_string(flat));
	              },
	              &plants),
	          3);
	EXPECT_EQ(plants, (std::vector<std::string> {"flora|grass_1|textures/grass_1||grass\nwet_grass||40|300|900|0",
	                                             "flora|fern||meshes/Forest_Fern1|ferns|water\ncoast|3|400|800|0",
	                                             "flora|shell|textures/shell||sand||2|100|200|1"}));
}

TEST_F(ModScriptsTest, AModCallsTheTableAModItRequiresExportsInThatModsState)
{
	WriteMod("lib", "", k_ModSdkApiLevel,
	         "local count = 0\n"
	         "sdk.export({\n"
	         "  name = 'lib',\n"
	         "  limits = { 1, 2, size = 3.5 },\n"
	         "  add = function(a, b) count = count + 1 return a + b, count end,\n"
	         "  turn = function() return sdk.turn(), sdk.id end,\n"
	         "  echo = function(t) t.seen = true return t end,\n"
	         "})\n");
	WriteMod("user", "local lib = sdk.mods.get('lib')\n"
	                 "print('add', lib.add(2, 3))\n"
	                 "print('add', lib.add(1, 1))\n"
	                 "print('name', lib.name, lib.limits.size, math.type(lib.limits[1]))\n"
	                 "local mine = { 1, x = { y = 'z' } }\n"
	                 "local back = lib.echo(mine)\n"
	                 "print('copied', mine.seen, back.seen, back.x.y, back == mine)\n"
	                 "sdk.on.turn(function() print('turn', lib.turn()) end)\n");
	Write("user/mod.lua", "return { id = 'user', name = 'user', api = 1, requires = { 'lib' } }\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("user: add\t5\t1"));
	EXPECT_TRUE(_game.Logged("user: add\t2\t2"));
	EXPECT_TRUE(_game.Logged("user: name\tlib\t3.5\tinteger"));
	EXPECT_TRUE(_game.Logged("user: copied\tnil\ttrue\tz\tfalse"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 7), 1);
	EXPECT_TRUE(_game.Logged("user: turn\t7\tlib"));
}

TEST_F(ModScriptsTest, OnlyPlainDataCrossesBetweenModsAndAnExportIsReadOnly)
{
	WriteMod("lib", "print(pcall(sdk.export, {}))\n", k_ModSdkApiLevel,
	         "sdk.export({\n"
	         "  name = 'lib',\n"
	         "  echo = function(t) return t end,\n"
	         "  give_function = function() return print end,\n"
	         "  fail = function() error('on purpose') end,\n"
	         "})\n");
	WriteMod("user", "local lib = sdk.mods.get('lib')\n"
	                 "print('function', pcall(lib.echo, print))\n"
	                 "local loop = {} loop.self = loop\n"
	                 "print('loop', pcall(lib.echo, loop))\n"
	                 "local shared = { 1 }\n"
	                 "print('shared', lib.echo({ a = shared, b = shared }).b[1])\n"
	                 "print('given', pcall(lib.give_function))\n"
	                 "print('fail', pcall(lib.fail))\n"
	                 "print('write', pcall(function() lib.name = 'x' end))\n"
	                 "print('export', pcall(sdk.export, {}))\n");
	Write("user/mod.lua", "return { id = 'user', name = 'user', api = 1, requires = { 'lib' } }\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("lib: false\tsdk.export: a mod exports one table, once"));
	EXPECT_TRUE(_game.Logged(
	    "user: function\tfalse\tbetween mods only numbers, strings, booleans and tables of those cross, not a function"));
	EXPECT_TRUE(_game.Logged("user: loop\tfalse\tbetween mods a table that holds itself does not cross"));
	EXPECT_TRUE(_game.Logged("user: shared\t1"));
	EXPECT_TRUE(_game.Logged("lib: error: between mods only numbers, strings, booleans and tables of those cross"));
	EXPECT_TRUE(_game.Logged("user: given\tfalse\tbetween mods: lib's give_function failed"));
	EXPECT_TRUE(_game.Logged("lib: error: lib:data.lua:5: on purpose"));
	EXPECT_TRUE(_game.Logged("user: fail\tfalse\tbetween mods: lib's fail failed"));
	// raised at the writing code's own place, which the modder sees
	EXPECT_TRUE(_game.Logged("user: write\tfalse\tuser:control.lua:9: between mods: another mod's export is read only"));
	EXPECT_TRUE(_game.Logged("user: export\ttrue"));
}

TEST_F(ModScriptsTest, AModGetsNoTableOfAModItDoesNotRequireOrThatExportsNothing)
{
	WriteMod("lib", "", k_ModSdkApiLevel, "sdk.export({ name = 'lib' })\n");
	Write("lib/mod.lua", "return { id = 'lib', name = 'lib', version = '1.2.0', api = 1 }\n");
	WriteMod("other", "", k_ModSdkApiLevel, "sdk.export({ name = 'other' })\n");
	WriteMod("quiet", "", k_ModSdkApiLevel, "print('quiet')\n");
	WriteMod("user", "print('lib', sdk.mods.get('lib').name)\n"
	                 "print('other', sdk.mods.get('other'))\n"
	                 "print('quiet', sdk.mods.get('quiet'))\n");
	Write("user/mod.lua", "return { id = 'user', name = 'user', api = 1, requires = { 'lib >= 1.0', 'quiet' } }\n");
	EXPECT_EQ(Start(), 4);
	EXPECT_TRUE(_game.Logged("user: lib\tlib"));
	EXPECT_TRUE(_game.Logged("user: sdk.mods.get: other is not one of the mods it requires: nil"));
	EXPECT_TRUE(_game.Logged("user: other\tnil"));
	EXPECT_TRUE(_game.Logged("user: sdk.mods.get: quiet exports nothing: nil"));
}

TEST_F(ModScriptsTest, ACallIntoAnotherModDrawsOnTheCallersBudget)
{
	WriteMod("lib", "", k_ModSdkApiLevel,
	         "sdk.export({\n"
	         "  spin = function() while true do end end,\n"
	         "  work = function(n) local s = 0 for i = 1, n do s = s + i end return s end,\n"
	         "})\n");
	WriteMod("user", "local lib = sdk.mods.get('lib')\n"
	                 "sdk.on.turn(function() print(pcall(lib.spin)) print('never') end)\n"
	                 "sdk.on.turn(function() for i = 1, 1000 do lib.work(100000) end print('never') end)\n"
	                 "sdk.on.turn(function(turn) print('still', turn, lib.work(10)) end)\n");
	Write("user/mod.lua", "return { id = 'user', name = 'user', api = 1, requires = { 'lib' } }\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 3);
	EXPECT_TRUE(_game.Logged("lib: error: the instruction budget of one call is spent"));
	EXPECT_TRUE(_game.Logged("user: its turn hook 1 is stopped for the rest of the game"));
	EXPECT_TRUE(_game.Logged("user: its turn hook 2 is stopped for the rest of the game"));
	EXPECT_FALSE(_game.Logged("never"));
	EXPECT_TRUE(_game.Logged("user: still\t1\t55"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 2), 1);
	EXPECT_TRUE(_game.Logged("user: still\t2\t55"));
}

TEST_F(ModScriptsTest, ModsLoadAfterTheModsTheyRequireAndTheRefusedOnesAreLoggedAndListed)
{
	// by folder name the user would come first: it loads after the mod it requires
	WriteMod("a_user", "print('a_user control')\n", k_ModSdkApiLevel, "print('a_user data', sdk.mods.get('z_lib').name)\n");
	Write("a_user/mod.lua", "return { id = 'a_user', name = 'a_user', api = 1, requires = { 'z_lib' } }\n");
	WriteMod("z_lib", "print('z_lib control')\n", k_ModSdkApiLevel, "sdk.export({ name = 'lib' })\n");
	WriteMod("grass", "print('grass runs')\n");
	Write("grass/mod.lua", "return { id = 'grass', name = 'grass', version = '0.9', api = 1 }\n");
	WriteMod("plants", "print('should not run')\n");
	Write("plants/mod.lua", "return { id = 'plants', name = 'plants', api = 1, requires = { 'grass >= 1.0' } }\n");
	WriteMod("flowers", "print('should not run')\n");
	Write("flowers/mod.lua", "return { id = 'flowers', name = 'flowers', api = 1, requires = { 'plants' } }\n");
	WriteMod("lonely", "print('should not run')\n");
	Write("lonely/mod.lua", "return { id = 'lonely', name = 'lonely', api = 1, requires = { 'missing' } }\n");
	WriteMod("ring_a", "print('should not run')\n");
	Write("ring_a/mod.lua", "return { id = 'ring_a', name = 'ring_a', api = 1, requires = { 'ring_b' } }\n");
	WriteMod("ring_b", "print('should not run')\n");
	Write("ring_b/mod.lua", "return { id = 'ring_b', name = 'ring_b', api = 1, load_after = { 'ring_a' } }\n");
	WriteMod("broken", "", k_ModSdkApiLevel, "error('on purpose')\n");
	WriteMod("needs_broken", "print('should not run')\n");
	Write("needs_broken/mod.lua", "return { id = 'needs_broken', name = 'needs_broken', api = 1, requires = { 'broken' } }\n");
	EXPECT_EQ(Start(), 3);
	EXPECT_FALSE(_game.Logged("should not run"));
	EXPECT_TRUE(_game.Logged("grass: grass runs"));
	EXPECT_TRUE(_game.Logged("a_user: a_user data\tlib"));
	const auto at = [this](std::string_view line) { return std::ranges::find(_game.lines, line) - _game.lines.begin(); };
	EXPECT_LT(at("z_lib: z_lib control"), at("a_user: a_user control"));
	EXPECT_TRUE(_game.Logged("plants: refused: it requires grass >= 1.0, and grass is 0.9"));
	EXPECT_TRUE(_game.Logged("flowers: refused: it requires plants, which is refused"));
	EXPECT_TRUE(_game.Logged("lonely: refused: it requires missing, which is not switched on"));
	EXPECT_TRUE(_game.Logged("ring_a: refused: it is in a cycle of requires and load order: ring_a, ring_b"));
	EXPECT_TRUE(_game.Logged("ring_b: refused: it is in a cycle of requires and load order: ring_a, ring_b"));
	EXPECT_TRUE(_game.Logged("broken: refused"));
	EXPECT_TRUE(_game.Logged("needs_broken: refused: it requires broken, which is refused"));
	// the Mods tab shows why, and the refused mods' folders are not looked in
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		if (mod->refused[0] != '\0')
		{
			static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod->id) + "|" + mod->refused);
		}
	};
	std::vector<std::string> refused;
	ModLoader_ListMods(_folder.string().c_str(), keep, &refused);
	EXPECT_EQ(refused, (std::vector<std::string> {"flowers|it requires plants, which is refused",
	                                              "lonely|it requires missing, which is not switched on",
	                                              "plants|it requires grass >= 1.0, and grass is 0.9",
	                                              "ring_a|it is in a cycle of requires and load order: ring_a, ring_b",
	                                              "ring_b|it is in a cycle of requires and load order: ring_a, ring_b"}));
	std::vector<std::string> folders;
	ModLoader_EnabledModFolders(
	    _folder.string().c_str(),
	    [](const char* folder, void* context) { static_cast<std::vector<std::string>*>(context)->emplace_back(folder); },
	    &folders);
	EXPECT_EQ(folders, (std::vector<std::string> {"broken/override", "grass/override", "needs_broken/override",
	                                              "z_lib/override", "a_user/override"}));
}

TEST_F(ModScriptsTest, AModReadsChangesAndMovesTheTownsStoresInTheTurn)
{
	WriteMod("trade",
	         "print('control', pcall(sdk.world.stores, 7))\n"
	         "sdk.on.turn(function()\n"
	         "  local s = sdk.world.stores(7)\n"
	         "  print('stores', s.food, s.wood, sdk.world.stores(9))\n"
	         "  print('take', sdk.world.change_stores(7, 'food', -150), sdk.world.stores(7).food)\n"
	         "  print('give', sdk.world.change_stores(7, 'food', 40), sdk.world.change_stores(9, 'food', 1))\n"
	         "  print('move', sdk.world.move_stores(7, 8, 'wood', 45), sdk.world.stores(7).wood, sdk.world.stores(8).wood)\n"
	         "  print('same', sdk.world.move_stores(7, 7, 'food', 1))\n"
	         "  print('kind', pcall(sdk.world.change_stores, 7, 'stone', 1))\n"
	         "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("trade: control\tfalse\tsdk.world.stores: things are read and changed only in the turn"));
	EXPECT_EQ(ModLoader_RunTurn(_scripts, 1), 1);
	EXPECT_TRUE(_game.Logged("trade: stores\t100\t50\tnil"));
	EXPECT_TRUE(_game.Logged("trade: take\t-100\t0"));
	EXPECT_TRUE(_game.Logged("trade: give\t40\tnil"));
	// the second town's pit takes at most 30: what it does not take stays in the first
	EXPECT_TRUE(_game.Logged("trade: move\t30\t20\t30"));
	EXPECT_TRUE(_game.Logged("trade: same\tnil"));
	EXPECT_TRUE(_game.Logged("trade: kind\tfalse\tsdk.world.change_stores: a resource is \"food\" or \"wood\", not \"stone\""));
}

TEST_F(ModScriptsTest, AModSendsALivingByTheGamesWalkAndHearsOfItsArrivalOrItsLoss)
{
	WriteMod("trader", "print('control', pcall(sdk.world.send, 60, 1000, 2000))\n"
	                   "sdk.on.arrived(function(thing, turn) print('arrived', thing, turn, sdk.world.release(thing)) end)\n"
	                   "sdk.on.lost(function(thing, turn, why) print('lost', thing, turn, why) end)\n"
	                   "sdk.on.turn(function()\n"
	                   "  print('send', sdk.world.send(60, 1000, 2000))\n"
	                   "  print('gone', sdk.world.send(99, 0, 0))\n"
	                   "  print('tree', sdk.world.send(62, 0, 0))\n"
	                   "  print('held', sdk.world.send(61, 0, 0))\n"
	                   "  print('not mine', sdk.world.release(70))\n"
	                   "end)\n");
	WriteMod("other", "sdk.on.arrived(function(thing) print('other heard', thing) end)\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("trader: control\tfalse\tsdk.world.send: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_EQ(_game.sent, (std::vector<std::string> {"trader|60|1000|2000"}));
	EXPECT_TRUE(_game.Logged("trader: send\ttrue"));
	EXPECT_TRUE(_game.Logged("trader: gone\tnil\tsdk.world.send: the thing is gone"));
	EXPECT_TRUE(_game.Logged("trader: tree\tnil\tsdk.world.send: only a villager or an animal walks"));
	EXPECT_TRUE(_game.Logged("trader: held\tnil\tsdk.world.send: it cannot walk now (held, flying, drowning or off the land)"));
	EXPECT_TRUE(_game.Logged("trader: not mine\tnil\tsdk.world.release: this mod did not send it, or it flies"));
	// the game's arrival and loss go to the sending mod only, with the thing and the turn
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventArrived, "trader"), 1);
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventLost, "other"), 0);
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventArrived, "trader", 60, 42, "play"), 1);
	EXPECT_TRUE(_game.Logged("trader: arrived\t60\t42\ttrue"));
	EXPECT_FALSE(_game.Logged("other heard"));
	// a loss says why: the thing went, or the game broke its walk
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLost, "trader", 63, 50, "gone"), 1);
	EXPECT_TRUE(_game.Logged("trader: lost\t63\t50\tgone"));
	EXPECT_EQ(ModLoader_RunEvent(_scripts, k_ModSdkEventLost, "trader", 64, 51, "interrupted"), 1);
	EXPECT_TRUE(_game.Logged("trader: lost\t64\t51\tinterrupted"));
}

TEST_F(ModScriptsTest, AClientModThatCouldChangePlayIsRefusedAndTheRolesAreListed)
{
	WriteMod("plants", "print('plants run')\n");
	Write("plants/mod.lua", "return { id = 'plants', name = 'plants', api = 1, changes_play = false, online = 'client' }\n");
	WriteMod("cheat", "print('should not run')\n");
	Write("cheat/mod.lua", "return { id = 'cheat', name = 'cheat', api = 1, online = 'client' }\n");
	// a client data mod that overrides the meshes: refused, as a mesh can stop things being made
	Write("pack/mod.txt", "format: 1\nname: Pack\nonline: client\n");
	Write("pack/Data/AllMeshes.g3d", "meshes");
	_enabled += "pack\n";
	Write("enabled.txt", _enabled);
	Write("typo/mod.lua", "return { id = 'typo', name = 'typo', api = 1, online = 'always' }\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("plants: plants run"));
	EXPECT_TRUE(_game.Logged("cheat: refused: it says online client, but it changes play (changes_play is not false)"));
	EXPECT_TRUE(_game.Logged("pack: refused: it says online client, but it overrides Data/AllMeshes.g3d, which can change "
	                         "play (only pictures and sounds can be client)"));
	const auto keep = [](const ModLoaderModInfo* mod, void* context) {
		static_cast<std::vector<std::string>*>(context)->push_back(std::string(mod->id) + "|" + std::to_string(mod->online));
	};
	std::vector<std::string> mods;
	ModLoader_ListMods(_folder.string().c_str(), keep, &mods);
	// the manifest that names no role of the three is not read
	EXPECT_EQ(mods, (std::vector<std::string> {"cheat|1", "pack|1", "plants|1"}));
}

TEST_F(ModScriptsTest, AModReadsAndGivesAVillagersJobInTheTurn)
{
	WriteMod("jobs", "print('control', pcall(sdk.world.job_of, 80))\n"
	                 "sdk.on.turn(function()\n"
	                 "  print('jobs', sdk.world.job_of(80), sdk.world.job_of(81), sdk.world.job_of(62))\n"
	                 "  print('give', sdk.world.set_job(81, 'trader'), sdk.world.job_of(81))\n"
	                 "  print('none', sdk.world.set_job(80, 'none'), sdk.world.job_of(80))\n"
	                 "  print('tree', sdk.world.set_job(62, 'farmer'))\n"
	                 "  print('gone', sdk.world.set_job(99, 'farmer'))\n"
	                 "  print('passing', pcall(sdk.world.set_job, 81, 'worship'))\n"
	                 "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("jobs: control\tfalse\tsdk.world.job_of: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("jobs: jobs\tfarmer\tnone\tnil"));
	EXPECT_TRUE(_game.Logged("jobs: give\ttrue\ttrader"));
	EXPECT_TRUE(_game.Logged("jobs: none\ttrue\tnone"));
	EXPECT_TRUE(_game.Logged("jobs: tree\tnil\tsdk.world.set_job: only a villager has a job"));
	EXPECT_TRUE(_game.Logged("jobs: gone\tnil\tsdk.world.set_job: the thing is gone"));
	EXPECT_TRUE(_game.Logged("jobs: passing\tfalse\tsdk.world.set_job: worship is not a job a mod gives"));
}

TEST_F(ModScriptsTest, AShareOfAMeshsBuildingsIsGivenAModsLookInTheDataStage)
{
	WriteMod("looks", "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'meshes/late', 50))\n", k_ModSdkApiLevel,
	         "sdk.define.building_look('BuildingCeltic1', 'meshes/BuildingCeltic1', 50)\n"
	         "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'meshes/all', 100))\n"
	         "print(pcall(sdk.define.building_look, 'NoSuchMesh', 'meshes/x', 10))\n"
	         "print(pcall(sdk.define.building_look, 'BuildingCeltic1', 'textures/x', 10))\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_EQ(_game.looks, (std::vector<std::string> {"looks|BuildingCeltic1|looks:meshes/BuildingCeltic1|50"}));
	EXPECT_TRUE(_game.Logged("a share is a whole number of percent from 1 to 99"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: the original has no mesh named NoSuchMesh"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: \"textures/x\" is not one of the mod's meshes"));
	EXPECT_TRUE(_game.Logged("sdk.define.building_look: definitions are made only in the data stage (data.lua)"));
}

TEST_F(ModScriptsTest, AModGivesThingsOwnersAndReadsAFlocksMembersInTheTurn)
{
	WriteMod("herds", "print('control', pcall(sdk.world.set_owner, 100, 7))\n"
	                  "sdk.on.turn(function()\n"
	                  "  print('own', sdk.world.set_owner(101, 7), sdk.world.set_owner(100, 7), sdk.world.owner_of(100))\n"
	                  "  local owned = sdk.world.owned_by(7)\n"
	                  "  print('owned', #owned, owned[1], owned[2])\n"
	                  "  print('off', sdk.world.set_owner(100, nil), sdk.world.owner_of(100), #sdk.world.owned_by(7))\n"
	                  "  print('gone', sdk.world.set_owner(99, 7))\n"
	                  "  local members = sdk.world.flock_members(900)\n"
	                  "  print('flock', #members, members[1], members[2], sdk.world.flock_members(901))\n"
	                  "end)\n");
	EXPECT_EQ(Start(), 1);
	EXPECT_TRUE(_game.Logged("herds: control\tfalse\tsdk.world.set_owner: things are read and changed only in the turn"));
	ModLoader_RunTurn(_scripts, 1);
	EXPECT_TRUE(_game.Logged("herds: own\ttrue\ttrue\t7"));
	EXPECT_TRUE(_game.Logged("herds: owned\t2\t100\t101"));
	EXPECT_TRUE(_game.Logged("herds: off\ttrue\tnil\t1"));
	EXPECT_TRUE(_game.Logged("herds: gone\tnil\tsdk.world.set_owner: the thing or its owner is gone"));
	EXPECT_TRUE(_game.Logged("herds: flock\t2\t100\t101\tnil"));
}

TEST_F(ModScriptsTest, AModChoosesAVillagersNextTaskAtTheGamesDecisionTheFirstChoiceWinning)
{
	WriteMod("a_planner", "print('late', pcall(sdk.on.decide, 'animal', function() end))\n"
	                      "sdk.on.decide('villager', function(villager)\n"
	                      "  if villager == 1 then return { job = 'trader' } end\n"
	                      "  if villager == 2 then return { go = { 1500, -2500 } } end\n"
	                      "  if villager == 3 then return { job = 'dancer' } end\n"
	                      "  if villager == 4 then error('on purpose') end\n"
	                      "  return nil\n"
	                      "end)\n");
	WriteMod("b_second", "sdk.on.decide('villager', function(villager) return { job = 'farmer' } end)\n");
	EXPECT_EQ(Start(), 2);
	EXPECT_TRUE(_game.Logged("a_planner: late\tfalse\tsdk.on.decide: animal is not a kind that decides (villager)"));
	EXPECT_EQ(ModLoader_WantsEvent(_scripts, k_ModSdkEventDecide, "villager"), 1);
	ModSdkChoice choice {};
	// the first mod's choice wins
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 1, &choice), 1);
	EXPECT_EQ(choice.kind, k_ModSdkChoiceJob);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "trader");
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 2, &choice), 1);
	EXPECT_EQ(choice.kind, k_ModSdkChoiceGo);
	EXPECT_EQ(choice.x, 1500);
	EXPECT_EQ(choice.z, -2500);
	// no choice from the first: the second's
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 9, &choice), 1);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "farmer");
	// what is no choice is said and passed over
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 3, &choice), 1);
	EXPECT_TRUE(_game.Logged("a_planner: sdk.on.decide: a choice is nil, { job = <a job> } or { go = { x, z } }"));
	// a failing hook is stopped for the rest of the game, the next mod still asked
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 4, &choice), 1);
	EXPECT_TRUE(_game.Logged("a_planner: its decide handler 1 is stopped for the rest of the game"));
	ASSERT_EQ(ModLoader_Decide(_scripts, "villager", 1, &choice), 1);
	EXPECT_STREQ(k_ModSdkJobs.at(choice.job), "farmer");
}
